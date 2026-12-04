#ifndef MAIA_SCHEDULER_INTERNAL_H
#define MAIA_SCHEDULER_INTERNAL_H
#include <maia/kernel.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Private port entry points. Native dispatch calls with interrupts disabled.
 * Host models call these instead of executing RISC-V traps.
 */
maia_status_t maia_sched_delay_current_isr(uint32_t ticks);
maia_status_t maia_sched_exit_current_isr(void);
maia_status_t maia_sched_wait_notification_isr(uint32_t timeout_ticks);
maia_status_t maia_arch_wait_notification_trap(uint32_t timeout_ticks);
/* Idle port hook: called with interrupts enabled; may return spuriously. */
void maia_arch_idle_wait(void);
void maia_arch_delay_trap(uint32_t ticks);
__attribute__((noreturn)) void maia_arch_exit_trap(void);
#if defined(__riscv)
extern const unsigned char maia_arch_delay_ecall[];
extern const unsigned char maia_arch_wait_notification_ecall[];
extern const unsigned char maia_arch_exit_ecall[];
#endif
/* SMP port hook (weak no-op): ask `core` to reschedule; kernel lock held. */
void maia_arch_sched_kick(uint32_t core);
/* Wakeup bridge used by synchronization primitives; called outside their lock. */
void maia_sync_task_wake(maia_task_id_t id);
#ifdef MAIA_SCHED_TEST
void maia_sched_test_set_tick(uint64_t tick);
#if !defined(__riscv)
void maia_sched_test_set_core(uint32_t core); /* Host model of mhartid. */
#endif
#endif
#ifdef __cplusplus
}
#endif
#endif
