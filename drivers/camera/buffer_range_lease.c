#include "buffer_range_lease.h"

static int range_end(uintptr_t begin, size_t bytes, uintptr_t *end) {
    uintptr_t span = (uintptr_t)bytes;
    if (bytes == 0U || (size_t)span != bytes || span > UINTPTR_MAX - begin) {
        return 0;
    }
    *end = begin + span;
    return 1;
}

static int overlaps(uintptr_t first_begin, uintptr_t first_end,
                    uintptr_t second_begin, uintptr_t second_end) {
    return first_begin < second_end && second_begin < first_end;
}

static int slot_is_empty(const maia_camera_buffer_range_slot_t *slot) {
    return slot->begin == 0U && slot->bytes == 0U && slot->owner_id == 0U &&
           slot->generation == 0U && !slot->quarantined;
}

static int lease_is_empty(const maia_camera_buffer_range_lease_t *lease) {
    return lease->begin == 0U && lease->bytes == 0U &&
           lease->slot_index == 0U && lease->owner_id == 0U &&
           lease->generation == 0U;
}

static maia_camera_buffer_range_lease_result_t validate_lease(
    const maia_camera_buffer_range_table_t *table,
    const maia_camera_buffer_range_lease_t *lease,
    const maia_camera_buffer_range_slot_t **slot_out) {
    uintptr_t end;
    if (table == 0 || table->slots == 0 || table->slot_count == 0U ||
        lease == 0 || lease->owner_id == 0U || lease->generation == 0U ||
        !range_end(lease->begin, lease->bytes, &end)) {
        return MAIA_CAMERA_BUFFER_RANGE_LEASE_INVALID;
    }
    if (lease->slot_index >= table->slot_count) {
        return MAIA_CAMERA_BUFFER_RANGE_LEASE_STALE;
    }

    const maia_camera_buffer_range_slot_t *slot =
        &table->slots[lease->slot_index];
    if (slot_is_empty(slot) || slot->owner_id == 0U ||
        slot->begin != lease->begin || slot->bytes != lease->bytes ||
        slot->owner_id != lease->owner_id ||
        slot->generation != lease->generation) {
        return MAIA_CAMERA_BUFFER_RANGE_LEASE_STALE;
    }
    if (slot->generation > table->next_generation ||
        !range_end(slot->begin, slot->bytes, &end)) {
        return MAIA_CAMERA_BUFFER_RANGE_LEASE_INVALID;
    }
    *slot_out = slot;
    return MAIA_CAMERA_BUFFER_RANGE_LEASE_OK;
}

maia_camera_buffer_range_lease_result_t
maia_camera_buffer_range_lease_acquire(
    maia_camera_buffer_range_table_t *table, uint32_t owner_id,
    uintptr_t begin, size_t bytes,
    maia_camera_buffer_range_lease_t *lease) {
    uintptr_t end;
    if (table == 0 || table->slots == 0 || table->slot_count == 0U ||
        owner_id == 0U || lease == 0 || !lease_is_empty(lease) ||
        !range_end(begin, bytes, &end)) {
        return MAIA_CAMERA_BUFFER_RANGE_LEASE_INVALID;
    }

    size_t free_slot = table->slot_count;
    int busy = 0;
    int quarantined = 0;
    for (size_t index = 0U; index < table->slot_count; ++index) {
        const maia_camera_buffer_range_slot_t *slot = &table->slots[index];
        if (slot_is_empty(slot)) {
            if (free_slot == table->slot_count) {
                free_slot = index;
            }
            continue;
        }
        if (slot->owner_id == 0U || slot->generation == 0U ||
            slot->generation > table->next_generation) {
            return MAIA_CAMERA_BUFFER_RANGE_LEASE_INVALID;
        }

        uintptr_t slot_end;
        if (!range_end(slot->begin, slot->bytes, &slot_end)) {
            return MAIA_CAMERA_BUFFER_RANGE_LEASE_INVALID;
        }
        if (overlaps(begin, end, slot->begin, slot_end)) {
            busy = 1;
            quarantined |= slot->quarantined;
        }
    }

    if (quarantined) {
        return MAIA_CAMERA_BUFFER_RANGE_LEASE_QUARANTINED;
    }
    if (busy) {
        return MAIA_CAMERA_BUFFER_RANGE_LEASE_BUSY;
    }
    if (free_slot == table->slot_count) {
        return MAIA_CAMERA_BUFFER_RANGE_LEASE_NO_CAPACITY;
    }
    if (table->next_generation == UINT64_MAX) {
        return MAIA_CAMERA_BUFFER_RANGE_LEASE_EXHAUSTED;
    }

    uint64_t generation = table->next_generation + 1U;
    table->slots[free_slot] = (maia_camera_buffer_range_slot_t){
        .begin = begin,
        .bytes = bytes,
        .owner_id = owner_id,
        .generation = generation,
        .quarantined = false,
    };
    table->next_generation = generation;
    *lease = (maia_camera_buffer_range_lease_t){
        .begin = begin,
        .bytes = bytes,
        .slot_index = free_slot,
        .owner_id = owner_id,
        .generation = generation,
    };
    return MAIA_CAMERA_BUFFER_RANGE_LEASE_OK;
}

maia_camera_buffer_range_lease_result_t
maia_camera_buffer_range_lease_release(
    maia_camera_buffer_range_table_t *table,
    maia_camera_buffer_range_lease_t *lease) {
    const maia_camera_buffer_range_slot_t *slot;
    maia_camera_buffer_range_lease_result_t result =
        validate_lease(table, lease, &slot);
    if (result != MAIA_CAMERA_BUFFER_RANGE_LEASE_OK) {
        return result;
    }
    if (slot->quarantined) {
        return MAIA_CAMERA_BUFFER_RANGE_LEASE_QUARANTINED;
    }

    table->slots[lease->slot_index] =
        (maia_camera_buffer_range_slot_t){0};
    *lease = (maia_camera_buffer_range_lease_t){0};
    return MAIA_CAMERA_BUFFER_RANGE_LEASE_OK;
}

maia_camera_buffer_range_lease_result_t
maia_camera_buffer_range_lease_quarantine(
    maia_camera_buffer_range_table_t *table,
    const maia_camera_buffer_range_lease_t *lease) {
    const maia_camera_buffer_range_slot_t *slot;
    maia_camera_buffer_range_lease_result_t result =
        validate_lease(table, lease, &slot);
    if (result != MAIA_CAMERA_BUFFER_RANGE_LEASE_OK) {
        return result;
    }
    table->slots[lease->slot_index].quarantined = true;
    return MAIA_CAMERA_BUFFER_RANGE_LEASE_OK;
}
