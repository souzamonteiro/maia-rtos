#ifndef MAIA_CAMERA_RESOURCE_LEASE_INTERNAL_H
#define MAIA_CAMERA_RESOURCE_LEASE_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

enum {
    MAIA_CAMERA_RESOURCE_VO3 = 1U << 0U,
    MAIA_CAMERA_RESOURCE_MIPI_FABRIC = 1U << 1U,
    MAIA_CAMERA_RESOURCE_ISP = 1U << 2U,
    MAIA_CAMERA_RESOURCE_GDMA_POOL = 1U << 3U,
    MAIA_CAMERA_RESOURCE_IRQ_ROUTE = 1U << 4U,
    MAIA_CAMERA_RESOURCE_FRAMEBUFFER = 1U << 5U,
    MAIA_CAMERA_RESOURCE_COUNT = 6U
};

#define MAIA_CAMERA_RESOURCE_MASK_ALL \
    ((1U << MAIA_CAMERA_RESOURCE_COUNT) - 1U)
#define MAIA_CAMERA_CAPTURE_RESOURCE_MASK \
    (MAIA_CAMERA_RESOURCE_VO3 | MAIA_CAMERA_RESOURCE_MIPI_FABRIC | \
     MAIA_CAMERA_RESOURCE_ISP | MAIA_CAMERA_RESOURCE_GDMA_POOL | \
     MAIA_CAMERA_RESOURCE_IRQ_ROUTE | MAIA_CAMERA_RESOURCE_FRAMEBUFFER)

typedef enum {
    MAIA_CAMERA_RESOURCE_LEASE_LIFETIME_NONE = 0,
    MAIA_CAMERA_RESOURCE_LEASE_LIFETIME_OPERATION = 1,
    MAIA_CAMERA_RESOURCE_LEASE_LIFETIME_PERSISTENT = 2
} maia_camera_resource_lease_lifetime_t;

typedef enum {
    MAIA_CAMERA_RESOURCE_LEASE_OK = 0,
    MAIA_CAMERA_RESOURCE_LEASE_INVALID = -1,
    MAIA_CAMERA_RESOURCE_LEASE_BUSY = -2,
    MAIA_CAMERA_RESOURCE_LEASE_STALE = -3,
    MAIA_CAMERA_RESOURCE_LEASE_EXHAUSTED = -4,
    MAIA_CAMERA_RESOURCE_LEASE_QUARANTINED = -5,
    MAIA_CAMERA_RESOURCE_LEASE_TEARDOWN_REQUIRED = -6,
    MAIA_CAMERA_RESOURCE_LEASE_TEARDOWN_UNVERIFIED = -7
} maia_camera_resource_lease_result_t;

typedef struct {
    uint32_t owner_id[MAIA_CAMERA_RESOURCE_COUNT];
    uint32_t lease_mask[MAIA_CAMERA_RESOURCE_COUNT];
    uint64_t generation[MAIA_CAMERA_RESOURCE_COUNT];
    maia_camera_resource_lease_lifetime_t lifetime[MAIA_CAMERA_RESOURCE_COUNT];
    bool quarantined[MAIA_CAMERA_RESOURCE_COUNT];
    uint64_t next_generation;
} maia_camera_resource_lease_table_t;

typedef struct {
    uint32_t owner_id;
    uint32_t resource_mask;
    uint64_t generation;
    maia_camera_resource_lease_lifetime_t lifetime;
} maia_camera_resource_lease_t;

/*
 * Private host-test model only. Zero-initialize the table and serialize all
 * calls in task context. Every resource is exclusive. Operation leases release
 * after their checked operation; persistent leases require an explicit
 * caller-supplied verified-teardown assertion. The model cannot verify hardware
 * teardown and performs no synchronization, MMIO, power control, DMA/IRQ
 * allocation, or firmware work.
 */
maia_camera_resource_lease_result_t maia_camera_resource_lease_acquire(
    maia_camera_resource_lease_table_t *table, uint32_t owner_id,
    uint32_t resource_mask, maia_camera_resource_lease_t *lease);
maia_camera_resource_lease_result_t maia_camera_resource_lease_acquire_persistent(
    maia_camera_resource_lease_table_t *table, uint32_t owner_id,
    uint32_t resource_mask, maia_camera_resource_lease_t *lease);
maia_camera_resource_lease_result_t maia_camera_resource_lease_release(
    maia_camera_resource_lease_table_t *table,
    maia_camera_resource_lease_t *lease);
maia_camera_resource_lease_result_t
maia_camera_resource_lease_release_after_verified_teardown(
    maia_camera_resource_lease_table_t *table,
    maia_camera_resource_lease_t *lease, bool teardown_verified);
maia_camera_resource_lease_result_t maia_camera_resource_lease_quarantine(
    maia_camera_resource_lease_table_t *table,
    const maia_camera_resource_lease_t *lease);

#endif
