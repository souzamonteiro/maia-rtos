#include <assert.h>
#include <stdint.h>

#include "sdio_irq_control.h"

int main(void) {
    maia_tab5_sdio_irq_control_t state = {
        .host_ctrl = UINT32_C(1) << 5,
        .host_intmask = UINT32_C(1) << 2,
        .owns_global_enable = 0U
    };

    state = maia_tab5_sdio_irq_control_update(state, 1);
    assert((state.host_ctrl & (UINT32_C(1) << 5)) != 0U);
    assert((state.host_ctrl & MAIA_TAB5_SDIO_CTRL_GLOBAL_IRQ) != 0U);
    assert((state.host_intmask & (UINT32_C(1) << 2)) != 0U);
    assert((state.host_intmask & MAIA_TAB5_SDIO_MASK_SLOT1_IRQ) != 0U);
    assert(state.owns_global_enable == 1U);

    state = maia_tab5_sdio_irq_control_update(state, 0);
    assert((state.host_intmask & MAIA_TAB5_SDIO_MASK_SLOT1_IRQ) == 0U);
    assert((state.host_intmask & (UINT32_C(1) << 2)) != 0U);
    assert((state.host_ctrl & MAIA_TAB5_SDIO_CTRL_GLOBAL_IRQ) != 0U);
    assert(state.owns_global_enable == 1U);

    state.host_intmask = 0U;
    state = maia_tab5_sdio_irq_control_update(state, 0);
    assert((state.host_ctrl & MAIA_TAB5_SDIO_CTRL_GLOBAL_IRQ) == 0U);
    assert(state.owns_global_enable == 0U);

    maia_tab5_sdio_irq_control_t preenabled = {
        .host_ctrl = MAIA_TAB5_SDIO_CTRL_GLOBAL_IRQ,
        .host_intmask = 0U,
        .owns_global_enable = 0U
    };
    preenabled = maia_tab5_sdio_irq_control_update(preenabled, 1);
    preenabled = maia_tab5_sdio_irq_control_update(preenabled, 0);
    assert((preenabled.host_ctrl & MAIA_TAB5_SDIO_CTRL_GLOBAL_IRQ) != 0U);
    assert(preenabled.owns_global_enable == 0U);
    return 0;
}
