#include <assert.h>
#include <stdint.h>

#include "buffer_range_lease.h"

#define TEST_LCD_OWNER 1U
#define TEST_CAMERA_OWNER 2U
#define TEST_SLOT_COUNT 3U

static void init_table(maia_camera_buffer_range_table_t *table,
                       maia_camera_buffer_range_slot_t *slots,
                       size_t slot_count) {
    for (size_t index = 0U; index < slot_count; ++index) {
        slots[index] = (maia_camera_buffer_range_slot_t){0};
    }
    *table = (maia_camera_buffer_range_table_t){
        .slots = slots,
        .slot_count = slot_count,
        .next_generation = 0U,
    };
}

static void test_half_open_ranges_and_overlap_rejection(void) {
    maia_camera_buffer_range_table_t table;
    maia_camera_buffer_range_slot_t slots[TEST_SLOT_COUNT];
    maia_camera_buffer_range_lease_t lcd_front = {0};
    maia_camera_buffer_range_lease_t lcd_back = {0};
    maia_camera_buffer_range_lease_t camera = {0};
    init_table(&table, slots, TEST_SLOT_COUNT);

    assert(maia_camera_buffer_range_lease_acquire(
               &table, TEST_LCD_OWNER, 0x1000U, 0x100U, &lcd_front) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_OK);
    assert(maia_camera_buffer_range_lease_acquire(
               &table, TEST_LCD_OWNER, 0x1100U, 0x80U, &lcd_back) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_OK);

    uint64_t generation_before_conflict = table.next_generation;
    assert(maia_camera_buffer_range_lease_acquire(
               &table, TEST_CAMERA_OWNER, 0x10F0U, 0x20U, &camera) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_BUSY);
    assert(maia_camera_buffer_range_lease_acquire(
               &table, TEST_CAMERA_OWNER, 0x1020U, 0x10U, &camera) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_BUSY);
    assert(table.next_generation == generation_before_conflict);
    assert(camera.owner_id == 0U && camera.generation == 0U);
    assert(slots[0].owner_id == TEST_LCD_OWNER &&
           slots[1].owner_id == TEST_LCD_OWNER);

    assert(maia_camera_buffer_range_lease_acquire(
               &table, TEST_CAMERA_OWNER, 0x1180U, 0x40U, &camera) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_OK);
    assert(maia_camera_buffer_range_lease_release(&table, &camera) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_OK);
    assert(maia_camera_buffer_range_lease_release(&table, &lcd_back) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_OK);
    assert(maia_camera_buffer_range_lease_release(&table, &lcd_front) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_OK);
}

static void test_quarantine_stale_token_and_reuse(void) {
    maia_camera_buffer_range_table_t table;
    maia_camera_buffer_range_slot_t slots[TEST_SLOT_COUNT];
    maia_camera_buffer_range_lease_t held = {0};
    maia_camera_buffer_range_lease_t stale;
    maia_camera_buffer_range_lease_t tampered;
    maia_camera_buffer_range_lease_t contender = {0};
    init_table(&table, slots, TEST_SLOT_COUNT);

    assert(maia_camera_buffer_range_lease_acquire(
               &table, TEST_LCD_OWNER, 0x2000U, 0x100U, &held) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_OK);
    stale = held;
    tampered = held;
    tampered.bytes = 0x80U;
    assert(maia_camera_buffer_range_lease_release(&table, &tampered) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_STALE);
    assert(slots[held.slot_index].owner_id == TEST_LCD_OWNER);
    assert(maia_camera_buffer_range_lease_quarantine(&table, &held) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_OK);
    assert(maia_camera_buffer_range_lease_release(&table, &held) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_QUARANTINED);
    assert(maia_camera_buffer_range_lease_acquire(
               &table, TEST_CAMERA_OWNER, 0x2080U, 0x20U, &contender) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_QUARANTINED);
    assert(slots[held.slot_index].owner_id == TEST_LCD_OWNER &&
           slots[held.slot_index].quarantined);

    assert(maia_camera_buffer_range_lease_acquire(
               &table, TEST_CAMERA_OWNER, 0x3000U, 0x80U, &contender) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_OK);
    assert(maia_camera_buffer_range_lease_release(&table, &contender) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_OK);

    init_table(&table, slots, TEST_SLOT_COUNT);
    held = (maia_camera_buffer_range_lease_t){0};
    assert(maia_camera_buffer_range_lease_acquire(
               &table, TEST_LCD_OWNER, 0x4000U, 0x100U, &held) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_OK);
    stale = held;
    assert(maia_camera_buffer_range_lease_release(&table, &held) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_OK);
    assert(maia_camera_buffer_range_lease_acquire(
               &table, TEST_CAMERA_OWNER, 0x4000U, 0x100U, &held) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_OK);
    assert(maia_camera_buffer_range_lease_release(&table, &stale) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_STALE);
    assert(slots[held.slot_index].owner_id == TEST_CAMERA_OWNER);
}

static void test_invalid_ranges_and_table_capacity(void) {
    maia_camera_buffer_range_table_t table;
    maia_camera_buffer_range_slot_t slots[2];
    maia_camera_buffer_range_lease_t first = {0};
    maia_camera_buffer_range_lease_t second = {0};
    maia_camera_buffer_range_lease_t third = {0};
    init_table(&table, slots, 2U);

    assert(maia_camera_buffer_range_lease_acquire(
               &table, TEST_LCD_OWNER, 0x1000U, 0U, &first) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_INVALID);
    assert(maia_camera_buffer_range_lease_acquire(
               &table, TEST_LCD_OWNER, UINTPTR_MAX - 3U, 4U, &first) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_INVALID);
    assert(maia_camera_buffer_range_lease_acquire(
               &table, 0U, 0x1000U, 0x10U, &first) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_INVALID);
    third.owner_id = TEST_CAMERA_OWNER;
    assert(maia_camera_buffer_range_lease_acquire(
               &table, TEST_LCD_OWNER, 0x1000U, 0x10U, &third) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_INVALID);
    assert(table.next_generation == 0U && slots[0].owner_id == 0U);
    third = (maia_camera_buffer_range_lease_t){0};

    assert(maia_camera_buffer_range_lease_acquire(
               &table, TEST_LCD_OWNER, 0x1000U, 0x10U, &first) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_OK);
    assert(maia_camera_buffer_range_lease_acquire(
               &table, TEST_CAMERA_OWNER, 0x2000U, 0x10U, &second) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_OK);
    uint64_t generation_before_full = table.next_generation;
    assert(maia_camera_buffer_range_lease_acquire(
               &table, TEST_CAMERA_OWNER, 0x3000U, 0x10U, &third) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_NO_CAPACITY);
    assert(table.next_generation == generation_before_full);
    assert(third.owner_id == 0U && third.generation == 0U);

    assert(maia_camera_buffer_range_lease_release(&table, &second) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_OK);
    assert(maia_camera_buffer_range_lease_release(&table, &first) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_OK);
}

static void test_generation_exhaustion(void) {
    maia_camera_buffer_range_table_t table;
    maia_camera_buffer_range_slot_t slots[TEST_SLOT_COUNT];
    maia_camera_buffer_range_lease_t lease = {0};
    maia_camera_buffer_range_lease_t next = {0};
    init_table(&table, slots, TEST_SLOT_COUNT);
    table.next_generation = UINT64_MAX - 1U;

    assert(maia_camera_buffer_range_lease_acquire(
               &table, TEST_LCD_OWNER, 0x5000U, 0x20U, &lease) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_OK);
    assert(lease.generation == UINT64_MAX);
    assert(maia_camera_buffer_range_lease_release(&table, &lease) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_OK);
    assert(maia_camera_buffer_range_lease_acquire(
               &table, TEST_CAMERA_OWNER, 0x6000U, 0x20U, &next) ==
           MAIA_CAMERA_BUFFER_RANGE_LEASE_EXHAUSTED);
    assert(next.owner_id == 0U && next.generation == 0U);
}

int main(void) {
    test_half_open_ranges_and_overlap_rejection();
    test_quarantine_stale_token_and_reuse();
    test_invalid_ranges_and_table_capacity();
    test_generation_exhaustion();
    return 0;
}
