#ifndef MAIA_TAB5_SDIO_IRQ_CONTROL_H
#define MAIA_TAB5_SDIO_IRQ_CONTROL_H

#include <stdint.h>

#define MAIA_TAB5_SDIO_CTRL_GLOBAL_IRQ (UINT32_C(1) << 4)
#define MAIA_TAB5_SDIO_MASK_SLOT1_IRQ (UINT32_C(1) << 17)
#define MAIA_TAB5_SDIO_MASK_BITS UINT32_C(0x0003FFFF)

typedef struct maia_tab5_sdio_irq_control {
    uint32_t host_ctrl;
    uint32_t host_intmask;
    uint8_t owns_global_enable;
} maia_tab5_sdio_irq_control_t;

static inline maia_tab5_sdio_irq_control_t maia_tab5_sdio_irq_control_update(
    maia_tab5_sdio_irq_control_t current, int enabled) {
    if (enabled) {
        if ((current.host_ctrl & MAIA_TAB5_SDIO_CTRL_GLOBAL_IRQ) == 0U)
            current.owns_global_enable = 1U;
        current.host_intmask |= MAIA_TAB5_SDIO_MASK_SLOT1_IRQ;
        current.host_ctrl |= MAIA_TAB5_SDIO_CTRL_GLOBAL_IRQ;
    } else {
        current.host_intmask &= ~MAIA_TAB5_SDIO_MASK_SLOT1_IRQ;
        if (current.owns_global_enable != 0U &&
            (current.host_intmask & MAIA_TAB5_SDIO_MASK_BITS) == 0U) {
            current.host_ctrl &= ~MAIA_TAB5_SDIO_CTRL_GLOBAL_IRQ;
            current.owns_global_enable = 0U;
        }
    }
    return current;
}

#endif
