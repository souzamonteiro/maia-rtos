#include "resource_lease.h"

static int valid_resource_mask(uint32_t resource_mask) {
    return resource_mask != 0U &&
           (resource_mask & ~MAIA_CAMERA_RESOURCE_MASK_ALL) == 0U;
}

static int lease_is_empty(const maia_camera_resource_lease_t *lease) {
    return lease->owner_id == 0U && lease->resource_mask == 0U &&
           lease->generation == 0U;
}

static uint32_t resource_bit(unsigned index) {
    return 1U << index;
}

maia_camera_resource_lease_result_t maia_camera_resource_lease_acquire(
    maia_camera_resource_lease_table_t *table, uint32_t owner_id,
    uint32_t resource_mask, maia_camera_resource_lease_t *lease) {
    int busy = 0;
    int quarantined = 0;

    if (table == 0 || lease == 0 || owner_id == 0U ||
        !valid_resource_mask(resource_mask) || !lease_is_empty(lease)) {
        return MAIA_CAMERA_RESOURCE_LEASE_INVALID;
    }

    for (unsigned index = 0U; index < MAIA_CAMERA_RESOURCE_COUNT; ++index) {
        if ((resource_mask & resource_bit(index)) == 0U) {
            continue;
        }

        if (table->owner_id[index] == 0U) {
            if (table->lease_mask[index] != 0U ||
                table->generation[index] != 0U ||
                table->quarantined[index]) {
                return MAIA_CAMERA_RESOURCE_LEASE_INVALID;
            }
        } else {
            if (!valid_resource_mask(table->lease_mask[index]) ||
                (table->lease_mask[index] & resource_bit(index)) == 0U ||
                table->generation[index] == 0U) {
                return MAIA_CAMERA_RESOURCE_LEASE_INVALID;
            }
            if (table->quarantined[index]) {
                quarantined = 1;
            }
            busy = 1;
        }
    }

    if (quarantined) {
        return MAIA_CAMERA_RESOURCE_LEASE_QUARANTINED;
    }
    if (busy) {
        return MAIA_CAMERA_RESOURCE_LEASE_BUSY;
    }
    if (table->next_generation == UINT64_MAX) {
        return MAIA_CAMERA_RESOURCE_LEASE_EXHAUSTED;
    }

    uint64_t generation = table->next_generation + 1U;
    for (unsigned index = 0U; index < MAIA_CAMERA_RESOURCE_COUNT; ++index) {
        if ((resource_mask & resource_bit(index)) != 0U) {
            table->owner_id[index] = owner_id;
            table->lease_mask[index] = resource_mask;
            table->generation[index] = generation;
        }
    }
    table->next_generation = generation;
    *lease = (maia_camera_resource_lease_t){
        .owner_id = owner_id,
        .resource_mask = resource_mask,
        .generation = generation,
    };
    return MAIA_CAMERA_RESOURCE_LEASE_OK;
}

maia_camera_resource_lease_result_t maia_camera_resource_lease_release(
    maia_camera_resource_lease_table_t *table,
    maia_camera_resource_lease_t *lease) {
    if (table == 0 || lease == 0 || lease->owner_id == 0U ||
        !valid_resource_mask(lease->resource_mask) ||
        lease->generation == 0U) {
        return MAIA_CAMERA_RESOURCE_LEASE_INVALID;
    }

    for (unsigned index = 0U; index < MAIA_CAMERA_RESOURCE_COUNT; ++index) {
        if ((lease->resource_mask & resource_bit(index)) == 0U) {
            continue;
        }
        if (table->owner_id[index] != lease->owner_id ||
            table->lease_mask[index] != lease->resource_mask ||
            table->generation[index] != lease->generation) {
            return MAIA_CAMERA_RESOURCE_LEASE_STALE;
        }
    }

    for (unsigned index = 0U; index < MAIA_CAMERA_RESOURCE_COUNT; ++index) {
        if ((lease->resource_mask & resource_bit(index)) != 0U &&
            table->quarantined[index]) {
            return MAIA_CAMERA_RESOURCE_LEASE_QUARANTINED;
        }
    }

    for (unsigned index = 0U; index < MAIA_CAMERA_RESOURCE_COUNT; ++index) {
        if ((lease->resource_mask & resource_bit(index)) != 0U) {
            table->owner_id[index] = 0U;
            table->lease_mask[index] = 0U;
            table->generation[index] = 0U;
            table->quarantined[index] = false;
        }
    }
    *lease = (maia_camera_resource_lease_t){0};
    return MAIA_CAMERA_RESOURCE_LEASE_OK;
}

maia_camera_resource_lease_result_t maia_camera_resource_lease_quarantine(
    maia_camera_resource_lease_table_t *table,
    const maia_camera_resource_lease_t *lease) {
    if (table == 0 || lease == 0 || lease->owner_id == 0U ||
        !valid_resource_mask(lease->resource_mask) ||
        lease->generation == 0U) {
        return MAIA_CAMERA_RESOURCE_LEASE_INVALID;
    }

    for (unsigned index = 0U; index < MAIA_CAMERA_RESOURCE_COUNT; ++index) {
        if ((lease->resource_mask & resource_bit(index)) == 0U) {
            continue;
        }
        if (table->owner_id[index] != lease->owner_id ||
            table->lease_mask[index] != lease->resource_mask ||
            table->generation[index] != lease->generation) {
            return MAIA_CAMERA_RESOURCE_LEASE_STALE;
        }
    }

    for (unsigned index = 0U; index < MAIA_CAMERA_RESOURCE_COUNT; ++index) {
        if ((lease->resource_mask & resource_bit(index)) != 0U) {
            table->quarantined[index] = true;
        }
    }
    return MAIA_CAMERA_RESOURCE_LEASE_OK;
}
