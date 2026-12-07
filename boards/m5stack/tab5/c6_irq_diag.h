#ifndef MAIA_TAB5_C6_IRQ_DIAG_H
#define MAIA_TAB5_C6_IRQ_DIAG_H

#include <stdint.h>

#define MAIA_TAB5_C6_IRQ_DIAG_COUNTER_MAX UINT32_C(65535)

/* Each counter has one writer; relaxed loads/stores avoid an RMW loop in IRQ context. */
static inline void maia_tab5_c6_irq_diag_increment(volatile uint32_t *counter) {
    uint32_t value = __atomic_load_n(counter, __ATOMIC_RELAXED);
    if (value < MAIA_TAB5_C6_IRQ_DIAG_COUNTER_MAX)
        __atomic_store_n(counter, value + 1U, __ATOMIC_RELAXED);
}

static inline uint32_t maia_tab5_c6_irq_diag_read(const volatile uint32_t *counter) {
    return __atomic_load_n(counter, __ATOMIC_RELAXED);
}

#endif
