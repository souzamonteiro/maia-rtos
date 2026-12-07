#include <assert.h>
#include <stdint.h>
#include <maia/arch/irq.h>
#include <maia/soc/esp32p4_regs.h>
#include <maia/soc/esp32p4_sdio_irq.h>

void maia_sdio_irq_test_reset(void);
uint32_t maia_sdio_irq_test_read(uintptr_t address);
void maia_sdio_irq_test_write(uintptr_t address, uint32_t value);

static uint32_t maps[128];
static uint32_t controls[64];
static unsigned callback_count;

uintptr_t maia_arch_irq_save(void) { return 0U; }
void maia_arch_irq_restore(uintptr_t previous) { (void)previous; }

uint32_t maia_sdio_irq_test_read(uintptr_t address) {
    if (address >= MAIA_ESP32P4_INTERRUPT_CORE0_BASE &&
        address < MAIA_ESP32P4_INTERRUPT_CORE0_BASE + sizeof(maps)) {
        return maps[(address - MAIA_ESP32P4_INTERRUPT_CORE0_BASE) / 4U];
    }
    if (address >= MAIA_ESP32P4_CLIC_CTRL_BASE &&
        address < MAIA_ESP32P4_CLIC_CTRL_BASE + sizeof(controls)) {
        return controls[(address - MAIA_ESP32P4_CLIC_CTRL_BASE) / 4U];
    }
    assert(0);
    return 0U;
}

void maia_sdio_irq_test_write(uintptr_t address, uint32_t value) {
    if (address >= MAIA_ESP32P4_INTERRUPT_CORE0_BASE &&
        address < MAIA_ESP32P4_INTERRUPT_CORE0_BASE + sizeof(maps)) {
        maps[(address - MAIA_ESP32P4_INTERRUPT_CORE0_BASE) / 4U] = value;
        return;
    }
    if (address >= MAIA_ESP32P4_CLIC_CTRL_BASE &&
        address < MAIA_ESP32P4_CLIC_CTRL_BASE + sizeof(controls)) {
        controls[(address - MAIA_ESP32P4_CLIC_CTRL_BASE) / 4U] = value;
        return;
    }
    assert(0);
}

static void irq_callback(void *arg) {
    assert(arg == &callback_count);
    ++callback_count;
}

static void reset(void) {
    maia_sdio_irq_test_reset();
    for (unsigned i = 0U; i < 128U; ++i) maps[i] = 0U;
    for (unsigned i = 0U; i < 64U; ++i) controls[i] = UINT32_C(0x00C00000);
    maps[MAIA_ESP32P4_INTR_SRC_SDIO_HOST] = 31U;
    callback_count = 0U;
}

int main(void) {
    reset();
    maia_esp32p4_sdio_irq_snapshot_t snapshot = {0};
    assert(!maia_esp32p4_sdio_irq_read_snapshot(&snapshot));
    assert(maia_esp32p4_sdio_irq_claim(irq_callback, &callback_count));
    assert((maps[MAIA_ESP32P4_INTR_SRC_SDIO_HOST] & 0x3FU) == 18U);
    assert((controls[18] & (1U << 8U)) != 0U);
    assert(maia_esp32p4_sdio_irq_read_snapshot(&snapshot));
    assert(snapshot.line == 18U);
    assert(snapshot.source_map == maps[MAIA_ESP32P4_INTR_SRC_SDIO_HOST]);
    assert(snapshot.control == controls[18]);
    assert(!maia_esp32p4_sdio_irq_dispatch(17U));
    assert(maia_esp32p4_sdio_irq_dispatch(18U));
    assert(callback_count == 1U);
    assert((controls[18] & (1U << 8U)) == 0U);
    assert(maia_esp32p4_sdio_irq_rearm());
    assert((controls[18] & (1U << 8U)) != 0U);

    reset();
    maps[24] = 18U;
    assert(maia_esp32p4_sdio_irq_claim(irq_callback, &callback_count));
    assert((maps[MAIA_ESP32P4_INTR_SRC_SDIO_HOST] & 0x3FU) == 19U);

    reset();
    assert(maia_esp32p4_sdio_irq_claim(irq_callback, &callback_count));
    assert(maia_esp32p4_sdio_irq_read_snapshot(&snapshot));
    maps[MAIA_ESP32P4_INTR_SRC_SDIO_HOST] ^= 1U;
    assert(!maia_esp32p4_sdio_irq_rearm());
    assert(maia_esp32p4_sdio_irq_read_snapshot(&snapshot));
    assert(snapshot.source_map == maps[MAIA_ESP32P4_INTR_SRC_SDIO_HOST]);

    reset();
    assert(maia_esp32p4_sdio_irq_claim(irq_callback, &callback_count));
    assert(maia_esp32p4_sdio_irq_read_snapshot(&snapshot));
    controls[snapshot.line] ^= UINT32_C(0x00010000);
    assert(!maia_esp32p4_sdio_irq_rearm());
    assert(maia_esp32p4_sdio_irq_read_snapshot(&snapshot));
    assert(snapshot.control == controls[snapshot.line]);
    return 0;
}
