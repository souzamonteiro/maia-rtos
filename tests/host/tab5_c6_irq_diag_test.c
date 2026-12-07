#include <assert.h>
#include <stdint.h>

#include "c6_irq_diag.h"

int main(void) {
    volatile uint32_t counter = 0U;
    maia_tab5_c6_irq_diag_increment(&counter);
    assert(maia_tab5_c6_irq_diag_read(&counter) == 1U);

    counter = MAIA_TAB5_C6_IRQ_DIAG_COUNTER_MAX - 1U;
    maia_tab5_c6_irq_diag_increment(&counter);
    assert(maia_tab5_c6_irq_diag_read(&counter) ==
           MAIA_TAB5_C6_IRQ_DIAG_COUNTER_MAX);
    maia_tab5_c6_irq_diag_increment(&counter);
    assert(maia_tab5_c6_irq_diag_read(&counter) ==
           MAIA_TAB5_C6_IRQ_DIAG_COUNTER_MAX);
    return 0;
}
