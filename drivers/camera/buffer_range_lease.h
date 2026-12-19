#ifndef MAIA_CAMERA_BUFFER_RANGE_LEASE_INTERNAL_H
#define MAIA_CAMERA_BUFFER_RANGE_LEASE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    MAIA_CAMERA_BUFFER_RANGE_LEASE_OK = 0,
    MAIA_CAMERA_BUFFER_RANGE_LEASE_INVALID = -1,
    MAIA_CAMERA_BUFFER_RANGE_LEASE_BUSY = -2,
    MAIA_CAMERA_BUFFER_RANGE_LEASE_NO_CAPACITY = -3,
    MAIA_CAMERA_BUFFER_RANGE_LEASE_STALE = -4,
    MAIA_CAMERA_BUFFER_RANGE_LEASE_EXHAUSTED = -5,
    MAIA_CAMERA_BUFFER_RANGE_LEASE_QUARANTINED = -6
} maia_camera_buffer_range_lease_result_t;

typedef struct {
    uintptr_t begin;
    size_t bytes;
    uint32_t owner_id;
    uint64_t generation;
    bool quarantined;
} maia_camera_buffer_range_slot_t;

typedef struct {
    maia_camera_buffer_range_slot_t *slots;
    size_t slot_count;
    uint64_t next_generation;
} maia_camera_buffer_range_table_t;

typedef struct {
    uintptr_t begin;
    size_t bytes;
    size_t slot_index;
    uint32_t owner_id;
    uint64_t generation;
} maia_camera_buffer_range_lease_t;

/*
 * Private host-test policy model. Initialize the table, slots and output lease
 * to zero and serialize every call. Ranges are half-open
 * [begin, begin + bytes); this helper neither allocates nor validates memory,
 * DMA/cache suitability, or hardware ownership.
 */
maia_camera_buffer_range_lease_result_t
maia_camera_buffer_range_lease_acquire(
    maia_camera_buffer_range_table_t *table, uint32_t owner_id,
    uintptr_t begin, size_t bytes,
    maia_camera_buffer_range_lease_t *lease);
maia_camera_buffer_range_lease_result_t
maia_camera_buffer_range_lease_release(
    maia_camera_buffer_range_table_t *table,
    maia_camera_buffer_range_lease_t *lease);
maia_camera_buffer_range_lease_result_t
maia_camera_buffer_range_lease_quarantine(
    maia_camera_buffer_range_table_t *table,
    const maia_camera_buffer_range_lease_t *lease);

#endif
