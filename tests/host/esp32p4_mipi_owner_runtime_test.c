#include <assert.h>
#include <stdint.h>

#include <maia/arch/irq.h>

#include "mipi_owner_runtime_internal.h"

static uint32_t lock_acquires;
static uint32_t lock_releases;

uintptr_t maia_arch_irq_save(void) {
    ++lock_acquires;
    return 0x8U;
}

void maia_arch_irq_restore(uintptr_t previous) {
    assert(previous == 0x8U);
    ++lock_releases;
}

uint32_t maia_arch_core_id(void) {
    return 0U;
}

int main(void) {
    assert(maia_esp32p4_mipi_owner_reserve(MAIA_ESP32P4_MIPI_OWNER_NONE) ==
           MAIA_ESP32P4_MIPI_OWNER_INVALID);
    assert(maia_esp32p4_mipi_owner_settle(MAIA_ESP32P4_MIPI_OWNER_NONE) ==
           MAIA_ESP32P4_MIPI_OWNER_INVALID);
    assert(lock_acquires == 0U && lock_releases == 0U);

    assert(maia_esp32p4_mipi_owner_reserve(MAIA_ESP32P4_MIPI_OWNER_DISPLAY) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(maia_esp32p4_mipi_owner_reserve(MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_BUSY);
    assert(maia_esp32p4_mipi_owner_begin_effect(MAIA_ESP32P4_MIPI_OWNER_DISPLAY) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(maia_esp32p4_mipi_owner_reserve(MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_BUSY);
    assert(maia_esp32p4_mipi_owner_settle(MAIA_ESP32P4_MIPI_OWNER_DISPLAY) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(maia_esp32p4_mipi_owner_reserve(MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(maia_esp32p4_mipi_owner_cancel(MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(maia_esp32p4_mipi_owner_cancel(MAIA_ESP32P4_MIPI_OWNER_DISPLAY) ==
           MAIA_ESP32P4_MIPI_OWNER_STATE);
    assert(maia_esp32p4_mipi_owner_quarantine(MAIA_ESP32P4_MIPI_OWNER_DISPLAY) ==
           MAIA_ESP32P4_MIPI_OWNER_OK);
    assert(maia_esp32p4_mipi_owner_reserve(MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_BUSY);
    assert(maia_esp32p4_mipi_owner_quarantine(MAIA_ESP32P4_MIPI_OWNER_CAMERA) ==
           MAIA_ESP32P4_MIPI_OWNER_BUSY);
    assert(lock_acquires == 11U);
    assert(lock_releases == lock_acquires);
    return 0;
}
