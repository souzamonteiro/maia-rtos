/* Core-0 SDIO host interrupt routing for the Tab5 C6 link. */
#include <maia/arch/irq.h>
#include <maia/soc/esp32p4_regs.h>
#include <maia/soc/esp32p4_sdio_irq.h>

#include <stddef.h>

#define IRQ_FIRST 18U
#define IRQ_LIMIT 48U
#define CTRL_IE (1U << 8)
#define CTRL_IP (1U << 0)
#define CTRL_CONFIG_MASK UINT32_C(0xFFC70100)
#define CTRL_CONFIG_VALUE UINT32_C(0x3FC00100)

enum route_state { ROUTE_FREE, ROUTE_OWNED, ROUTE_FAULTED };

static enum route_state g_state;
static uint32_t g_line;
static uint32_t g_saved_map;
static uint32_t g_saved_ctrl;
static uint32_t g_owned_map;
static uint32_t g_owned_ctrl;
static maia_esp32p4_sdio_irq_fn g_callback;
static void *g_callback_arg;

#ifdef MAIA_TAB5_SDIO_IRQ_TEST
uint32_t maia_sdio_irq_test_read(uintptr_t address);
void maia_sdio_irq_test_write(uintptr_t address, uint32_t value);
#define irq_read(address) maia_sdio_irq_test_read(address)
#define irq_write(address, value) maia_sdio_irq_test_write((address), (value))
#else
#define irq_read(address) MAIA_MMIO32(address)
#define irq_write(address, value) (MAIA_MMIO32(address) = (value))
#endif

static uintptr_t route_address(void) {
    return MAIA_ESP32P4_INTR_CORE0_MAP_REG(MAIA_ESP32P4_INTR_SRC_SDIO_HOST);
}

static int routes_free(uint32_t line) {
    for (uint32_t source = 0U; source < 128U; ++source) {
        if (source != MAIA_ESP32P4_INTR_SRC_SDIO_HOST &&
            (irq_read(MAIA_ESP32P4_INTR_CORE0_MAP_REG(source)) & 0x3FU) == line) {
            return 0;
        }
    }
    return 1;
}

int maia_esp32p4_sdio_irq_claim(maia_esp32p4_sdio_irq_fn callback, void *arg) {
    if (callback == NULL || g_state != ROUTE_FREE) return 0;

    uintptr_t irq = maia_arch_irq_save();
    if (g_state != ROUTE_FREE) {
        maia_arch_irq_restore(irq);
        return 0;
    }

    g_saved_map = irq_read(route_address());
    int found = 0;
    for (uint32_t line = IRQ_FIRST; line < IRQ_LIMIT; ++line) {
        uint32_t control = irq_read(MAIA_ESP32P4_CLIC_INT_CTRL_REG(line));
        if ((control & (CTRL_IE | CTRL_IP)) == 0U && routes_free(line)) {
            g_line = line;
            g_saved_ctrl = control;
            found = 1;
            break;
        }
    }
    if (!found) {
        maia_arch_irq_restore(irq);
        return 0;
    }

    g_callback = callback;
    g_callback_arg = arg;
    g_owned_map = (g_saved_map & ~UINT32_C(0x3F)) | g_line;
    g_owned_ctrl = (g_saved_ctrl & ~CTRL_CONFIG_MASK) | CTRL_CONFIG_VALUE;
    g_state = ROUTE_FAULTED;
    irq_write(route_address(), g_owned_map);
    if (irq_read(route_address()) != g_owned_map ||
        irq_read(MAIA_ESP32P4_CLIC_INT_CTRL_REG(g_line)) != g_saved_ctrl ||
        !routes_free(g_line)) {
        maia_arch_irq_restore(irq);
        return 0;
    }

    irq_write(MAIA_ESP32P4_CLIC_INT_CTRL_REG(g_line), g_owned_ctrl);
    if (irq_read(route_address()) != g_owned_map ||
        (irq_read(MAIA_ESP32P4_CLIC_INT_CTRL_REG(g_line)) & ~CTRL_IP) !=
            (g_owned_ctrl & ~CTRL_IP)) {
        maia_arch_irq_restore(irq);
        return 0;
    }
    g_state = ROUTE_OWNED;
    maia_arch_irq_restore(irq);
    return 1;
}

int maia_esp32p4_sdio_irq_rearm(void) {
    uint32_t control_mask = ~(CTRL_IE | CTRL_IP);
    if (g_state != ROUTE_OWNED ||
        irq_read(route_address()) != g_owned_map ||
        (irq_read(MAIA_ESP32P4_CLIC_INT_CTRL_REG(g_line)) & control_mask) !=
            (g_owned_ctrl & control_mask)) {
        return 0;
    }
    irq_write(MAIA_ESP32P4_CLIC_INT_CTRL_REG(g_line), g_owned_ctrl);
    return (irq_read(MAIA_ESP32P4_CLIC_INT_CTRL_REG(g_line)) & CTRL_IE) != 0U;
}

int maia_esp32p4_sdio_irq_read_snapshot(
    maia_esp32p4_sdio_irq_snapshot_t *snapshot) {
    if (snapshot == NULL) return 0;
    uintptr_t irq = maia_arch_irq_save();
    if (g_state != ROUTE_OWNED) {
        snapshot->line = 0U;
        snapshot->source_map = 0U;
        snapshot->control = 0U;
        maia_arch_irq_restore(irq);
        return 0;
    }
    snapshot->line = g_line;
    snapshot->source_map = irq_read(route_address());
    snapshot->control = irq_read(MAIA_ESP32P4_CLIC_INT_CTRL_REG(g_line));
    maia_arch_irq_restore(irq);
    return 1;
}

int maia_esp32p4_sdio_irq_dispatch(uint32_t clic_id) {
    if (g_state != ROUTE_OWNED || clic_id != g_line || g_callback == NULL) return 0;
    uintptr_t control = MAIA_ESP32P4_CLIC_INT_CTRL_REG(g_line);
    irq_write(control, irq_read(control) & ~CTRL_IE);
    g_callback(g_callback_arg);
    return 1;
}

#ifdef MAIA_TAB5_SDIO_IRQ_TEST
void maia_sdio_irq_test_reset(void) {
    g_state = ROUTE_FREE;
    g_line = 0U;
    g_saved_map = g_saved_ctrl = g_owned_map = g_owned_ctrl = 0U;
    g_callback = NULL;
    g_callback_arg = NULL;
}
#endif
