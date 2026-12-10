#include <assert.h>
#include <stddef.h>
#include <stdint.h>

#include "resource_lease.h"

#define TEST_DISPLAY_OWNER 1U
#define TEST_CAMERA_OWNER 2U

static void assert_resources_free(
    const maia_camera_resource_lease_table_t *table, uint32_t resource_mask) {
    for (unsigned index = 0U; index < MAIA_CAMERA_RESOURCE_COUNT; ++index) {
        if ((resource_mask & (1U << index)) != 0U) {
            assert(table->owner_id[index] == 0U);
            assert(table->lease_mask[index] == 0U);
            assert(table->generation[index] == 0U);
            assert(table->lifetime[index] ==
                   MAIA_CAMERA_RESOURCE_LEASE_LIFETIME_NONE);
            assert(!table->quarantined[index]);
        }
    }
}

static void assert_resources_owned(
    const maia_camera_resource_lease_table_t *table,
    const maia_camera_resource_lease_t *lease) {
    for (unsigned index = 0U; index < MAIA_CAMERA_RESOURCE_COUNT; ++index) {
        if ((lease->resource_mask & (1U << index)) != 0U) {
            assert(table->owner_id[index] == lease->owner_id);
            assert(table->lease_mask[index] == lease->resource_mask);
            assert(table->generation[index] == lease->generation);
            assert(table->lifetime[index] == lease->lifetime);
        }
    }
}

static void assert_lease_active(
    const maia_camera_resource_lease_table_t *table,
    const maia_camera_resource_lease_t *lease, uint32_t owner_id,
    uint32_t resource_mask, maia_camera_resource_lease_lifetime_t lifetime) {
    assert(lease->owner_id == owner_id);
    assert(lease->resource_mask == resource_mask);
    assert(lease->generation != 0U);
    assert(lease->lifetime == lifetime);
    assert_resources_owned(table, lease);
}

static void assert_resources_quarantined(
    const maia_camera_resource_lease_table_t *table, uint32_t resource_mask) {
    for (unsigned index = 0U; index < MAIA_CAMERA_RESOURCE_COUNT; ++index) {
        if ((resource_mask & (1U << index)) != 0U) {
            assert(table->owner_id[index] != 0U);
            assert(table->quarantined[index]);
        }
    }
}

static void test_atomic_exclusive_acquisition(void) {
    maia_camera_resource_lease_table_t table = {0};
    maia_camera_resource_lease_t display_persistent_lease = {0};
    maia_camera_resource_lease_t display_framebuffer_lease = {0};
    maia_camera_resource_lease_t display_irq_lease = {0};
    maia_camera_resource_lease_t camera_lease = {0};
    const uint32_t display_persistent_resources =
        MAIA_CAMERA_RESOURCE_VO3 | MAIA_CAMERA_RESOURCE_MIPI_FABRIC |
        MAIA_CAMERA_RESOURCE_GDMA_POOL;

    assert(maia_camera_resource_lease_acquire_persistent(
               &table, TEST_DISPLAY_OWNER, display_persistent_resources,
               &display_persistent_lease) == MAIA_CAMERA_RESOURCE_LEASE_OK);
    assert_lease_active(&table, &display_persistent_lease, TEST_DISPLAY_OWNER,
                        display_persistent_resources,
                        MAIA_CAMERA_RESOURCE_LEASE_LIFETIME_PERSISTENT);
    assert(maia_camera_resource_lease_acquire(
               &table, TEST_DISPLAY_OWNER, MAIA_CAMERA_RESOURCE_FRAMEBUFFER,
               &display_framebuffer_lease) == MAIA_CAMERA_RESOURCE_LEASE_OK);
    assert_lease_active(&table, &display_framebuffer_lease,
                        TEST_DISPLAY_OWNER, MAIA_CAMERA_RESOURCE_FRAMEBUFFER,
                        MAIA_CAMERA_RESOURCE_LEASE_LIFETIME_OPERATION);
    assert(maia_camera_resource_lease_acquire(
               &table, TEST_DISPLAY_OWNER, MAIA_CAMERA_RESOURCE_IRQ_ROUTE,
               &display_irq_lease) == MAIA_CAMERA_RESOURCE_LEASE_OK);
    assert_lease_active(&table, &display_irq_lease, TEST_DISPLAY_OWNER,
                        MAIA_CAMERA_RESOURCE_IRQ_ROUTE,
                        MAIA_CAMERA_RESOURCE_LEASE_LIFETIME_OPERATION);

    uint64_t generation_before_busy = table.next_generation;
    assert(maia_camera_resource_lease_acquire(
               &table, TEST_CAMERA_OWNER, MAIA_CAMERA_CAPTURE_RESOURCE_MASK,
               &camera_lease) == MAIA_CAMERA_RESOURCE_LEASE_BUSY);
    assert(camera_lease.owner_id == 0U);
    assert(camera_lease.resource_mask == 0U);
    assert(camera_lease.generation == 0U);
    assert(camera_lease.lifetime == MAIA_CAMERA_RESOURCE_LEASE_LIFETIME_NONE);
    assert(table.next_generation == generation_before_busy);
    assert_lease_active(&table, &display_persistent_lease, TEST_DISPLAY_OWNER,
                        display_persistent_resources,
                        MAIA_CAMERA_RESOURCE_LEASE_LIFETIME_PERSISTENT);
    assert_lease_active(&table, &display_framebuffer_lease,
                        TEST_DISPLAY_OWNER, MAIA_CAMERA_RESOURCE_FRAMEBUFFER,
                        MAIA_CAMERA_RESOURCE_LEASE_LIFETIME_OPERATION);
    assert_lease_active(&table, &display_irq_lease, TEST_DISPLAY_OWNER,
                        MAIA_CAMERA_RESOURCE_IRQ_ROUTE,
                        MAIA_CAMERA_RESOURCE_LEASE_LIFETIME_OPERATION);
    assert_resources_free(&table, MAIA_CAMERA_RESOURCE_ISP);

    /* A clean LCD refresh stop releases each operation-scoped claim. */
    assert(maia_camera_resource_lease_release(
               &table, &display_framebuffer_lease) ==
           MAIA_CAMERA_RESOURCE_LEASE_OK);
    assert(maia_camera_resource_lease_release(&table, &display_irq_lease) ==
           MAIA_CAMERA_RESOURCE_LEASE_OK);
    assert_resources_free(&table, MAIA_CAMERA_RESOURCE_FRAMEBUFFER |
                                       MAIA_CAMERA_RESOURCE_IRQ_ROUTE);
    assert_lease_active(&table, &display_persistent_lease, TEST_DISPLAY_OWNER,
                        display_persistent_resources,
                        MAIA_CAMERA_RESOURCE_LEASE_LIFETIME_PERSISTENT);

    generation_before_busy = table.next_generation;
    assert(maia_camera_resource_lease_acquire(
               &table, TEST_CAMERA_OWNER, MAIA_CAMERA_CAPTURE_RESOURCE_MASK,
               &camera_lease) == MAIA_CAMERA_RESOURCE_LEASE_BUSY);
    assert(camera_lease.owner_id == 0U);
    assert(camera_lease.resource_mask == 0U);
    assert(camera_lease.generation == 0U);
    assert(camera_lease.lifetime == MAIA_CAMERA_RESOURCE_LEASE_LIFETIME_NONE);
    assert(table.next_generation == generation_before_busy);
    assert_lease_active(&table, &display_persistent_lease, TEST_DISPLAY_OWNER,
                        display_persistent_resources,
                        MAIA_CAMERA_RESOURCE_LEASE_LIFETIME_PERSISTENT);
    assert_resources_free(&table, MAIA_CAMERA_RESOURCE_ISP |
                                       MAIA_CAMERA_RESOURCE_IRQ_ROUTE |
                                       MAIA_CAMERA_RESOURCE_FRAMEBUFFER);

    assert(maia_camera_resource_lease_release(
               &table, &display_persistent_lease) ==
           MAIA_CAMERA_RESOURCE_LEASE_TEARDOWN_REQUIRED);
    assert_lease_active(&table, &display_persistent_lease, TEST_DISPLAY_OWNER,
                        display_persistent_resources,
                        MAIA_CAMERA_RESOURCE_LEASE_LIFETIME_PERSISTENT);
    assert(maia_camera_resource_lease_release_after_verified_teardown(
               &table, &display_persistent_lease, false) ==
           MAIA_CAMERA_RESOURCE_LEASE_TEARDOWN_UNVERIFIED);
    assert_lease_active(&table, &display_persistent_lease, TEST_DISPLAY_OWNER,
                        display_persistent_resources,
                        MAIA_CAMERA_RESOURCE_LEASE_LIFETIME_PERSISTENT);

    /* The flag is synthetic input; no hardware teardown is performed. */
    assert(maia_camera_resource_lease_release_after_verified_teardown(
               &table, &display_persistent_lease, true) ==
           MAIA_CAMERA_RESOURCE_LEASE_OK);
    assert_resources_free(&table, MAIA_CAMERA_RESOURCE_MASK_ALL);

    assert(maia_camera_resource_lease_acquire(
               &table, TEST_CAMERA_OWNER, MAIA_CAMERA_CAPTURE_RESOURCE_MASK,
               &camera_lease) == MAIA_CAMERA_RESOURCE_LEASE_OK);
    assert_resources_owned(&table, &camera_lease);
    assert(maia_camera_resource_lease_release_after_verified_teardown(
               &table, &camera_lease, true) ==
           MAIA_CAMERA_RESOURCE_LEASE_INVALID);
    assert_lease_active(&table, &camera_lease, TEST_CAMERA_OWNER,
                        MAIA_CAMERA_CAPTURE_RESOURCE_MASK,
                        MAIA_CAMERA_RESOURCE_LEASE_LIFETIME_OPERATION);
    assert(maia_camera_resource_lease_release(&table, &camera_lease) ==
           MAIA_CAMERA_RESOURCE_LEASE_OK);
    assert_resources_free(&table, MAIA_CAMERA_CAPTURE_RESOURCE_MASK);
}

static void test_reentrancy_stale_and_partial_release(void) {
    maia_camera_resource_lease_table_t table = {0};
    maia_camera_resource_lease_t active = {0};
    maia_camera_resource_lease_t stale;
    maia_camera_resource_lease_t tampered;

    assert(maia_camera_resource_lease_acquire(
               &table, TEST_CAMERA_OWNER, MAIA_CAMERA_CAPTURE_RESOURCE_MASK,
               &active) == MAIA_CAMERA_RESOURCE_LEASE_OK);
    stale = active;

    maia_camera_resource_lease_t duplicate = {0};
    assert(maia_camera_resource_lease_acquire(
               &table, TEST_CAMERA_OWNER, MAIA_CAMERA_RESOURCE_ISP,
               &duplicate) == MAIA_CAMERA_RESOURCE_LEASE_BUSY);
    assert_resources_owned(&table, &active);

    tampered = active;
    tampered.resource_mask = MAIA_CAMERA_RESOURCE_VO3;
    assert(maia_camera_resource_lease_release(&table, &tampered) ==
           MAIA_CAMERA_RESOURCE_LEASE_STALE);
    tampered = active;
    tampered.lifetime = MAIA_CAMERA_RESOURCE_LEASE_LIFETIME_PERSISTENT;
    assert(maia_camera_resource_lease_release(&table, &tampered) ==
           MAIA_CAMERA_RESOURCE_LEASE_STALE);
    assert_resources_owned(&table, &active);

    assert(maia_camera_resource_lease_release(&table, &active) ==
           MAIA_CAMERA_RESOURCE_LEASE_OK);
    assert(maia_camera_resource_lease_acquire(
               &table, TEST_CAMERA_OWNER, MAIA_CAMERA_CAPTURE_RESOURCE_MASK,
               &active) == MAIA_CAMERA_RESOURCE_LEASE_OK);
    assert(active.generation != stale.generation);

    assert(maia_camera_resource_lease_release(&table, &stale) ==
           MAIA_CAMERA_RESOURCE_LEASE_STALE);
    assert_resources_owned(&table, &active);
    assert(maia_camera_resource_lease_release(&table, &active) ==
           MAIA_CAMERA_RESOURCE_LEASE_OK);
    assert_resources_free(&table, MAIA_CAMERA_CAPTURE_RESOURCE_MASK);
}

static void test_invalid_requests_and_generation_exhaustion(void) {
    maia_camera_resource_lease_table_t table = {0};
    maia_camera_resource_lease_t lease = {0};

    assert(maia_camera_resource_lease_acquire(
               NULL, TEST_CAMERA_OWNER, MAIA_CAMERA_RESOURCE_VO3, &lease) ==
           MAIA_CAMERA_RESOURCE_LEASE_INVALID);
    assert(maia_camera_resource_lease_acquire(
               &table, 0U, MAIA_CAMERA_RESOURCE_VO3, &lease) ==
           MAIA_CAMERA_RESOURCE_LEASE_INVALID);
    assert(maia_camera_resource_lease_acquire(
               &table, TEST_CAMERA_OWNER, 0U, &lease) ==
           MAIA_CAMERA_RESOURCE_LEASE_INVALID);
    assert(maia_camera_resource_lease_acquire(
               &table, TEST_CAMERA_OWNER,
               MAIA_CAMERA_RESOURCE_MASK_ALL + 1U, &lease) ==
           MAIA_CAMERA_RESOURCE_LEASE_INVALID);
    assert(maia_camera_resource_lease_release(NULL, &lease) ==
           MAIA_CAMERA_RESOURCE_LEASE_INVALID);

    table.next_generation = UINT64_MAX - 1U;
    assert(maia_camera_resource_lease_acquire(
               &table, TEST_CAMERA_OWNER, MAIA_CAMERA_RESOURCE_VO3, &lease) ==
           MAIA_CAMERA_RESOURCE_LEASE_OK);
    assert(lease.generation == UINT64_MAX);
    assert(maia_camera_resource_lease_release(&table, &lease) ==
           MAIA_CAMERA_RESOURCE_LEASE_OK);
    assert(maia_camera_resource_lease_acquire(
               &table, TEST_CAMERA_OWNER, MAIA_CAMERA_RESOURCE_VO3, &lease) ==
           MAIA_CAMERA_RESOURCE_LEASE_EXHAUSTED);
    assert_resources_free(&table, MAIA_CAMERA_RESOURCE_MASK_ALL);
    assert(lease.owner_id == 0U);
    assert(lease.resource_mask == 0U);
    assert(lease.generation == 0U);
}

static void test_quarantine_is_sticky(void) {
    maia_camera_resource_lease_table_t table = {0};
    maia_camera_resource_lease_t held = {0};
    maia_camera_resource_lease_t contender = {0};
    const uint32_t resources =
        MAIA_CAMERA_RESOURCE_MIPI_FABRIC |
        MAIA_CAMERA_RESOURCE_GDMA_POOL;
    uint64_t generation = 0U;

    assert(maia_camera_resource_lease_acquire(
               &table, TEST_CAMERA_OWNER, resources, &held) ==
           MAIA_CAMERA_RESOURCE_LEASE_OK);
    generation = table.next_generation;
    assert(maia_camera_resource_lease_quarantine(&table, &held) ==
           MAIA_CAMERA_RESOURCE_LEASE_OK);
    assert_resources_owned(&table, &held);
    assert_resources_quarantined(&table, resources);

    assert(maia_camera_resource_lease_acquire(
               &table, TEST_DISPLAY_OWNER, MAIA_CAMERA_RESOURCE_MIPI_FABRIC,
               &contender) == MAIA_CAMERA_RESOURCE_LEASE_QUARANTINED);
    assert(maia_camera_resource_lease_release(&table, &held) ==
           MAIA_CAMERA_RESOURCE_LEASE_QUARANTINED);
    assert(held.owner_id == TEST_CAMERA_OWNER);
    assert(held.resource_mask == resources);
    assert_resources_owned(&table, &held);
    assert_resources_quarantined(&table, resources);
    assert(table.next_generation == generation);

    assert(maia_camera_resource_lease_acquire(
               &table, TEST_DISPLAY_OWNER, MAIA_CAMERA_RESOURCE_IRQ_ROUTE,
               &contender) == MAIA_CAMERA_RESOURCE_LEASE_OK);
    assert(maia_camera_resource_lease_release(&table, &contender) ==
           MAIA_CAMERA_RESOURCE_LEASE_OK);
    assert_resources_free(&table, MAIA_CAMERA_RESOURCE_IRQ_ROUTE);
}

int main(void) {
    test_atomic_exclusive_acquisition();
    test_reentrancy_stale_and_partial_release();
    test_invalid_requests_and_generation_exhaustion();
    test_quarantine_is_sticky();
    return 0;
}
