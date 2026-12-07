#ifndef MAIA_KERNEL_H
#define MAIA_KERNEL_H

/*
 * MaiaRTOS Core Kernel Public API (M1..M5)
 *
 * Clean-room bare-metal RTOS kernel interface.
 * Strictly zero FreeRTOS, ESP-IDF, Arduino, or MaiaWASMVM dependencies.
 * Compatible with C11 and C++98 (-Wall -Wextra -Wpedantic -Werror).
 */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ==========================================================================
 * Status Codes
 * ========================================================================== */

typedef enum maia_status {
    MAIA_OK          =  0,
    MAIA_ERR_INVALID = -1,
    MAIA_ERR_NOMEM   = -2,
    MAIA_ERR_TIMEOUT = -3,
    MAIA_ERR_BUSY    = -4,
    MAIA_ERR_FULL    = -5,
    MAIA_ERR_EMPTY   = -6,
    MAIA_ERR_PERM    = -7
} maia_status_t;

/* ==========================================================================
 * Trap, IRQ & Time API (M1)
 * ========================================================================== */

typedef struct maia_trap_stats {
    uint32_t total_traps;
    uint32_t timer_irqs;
    uint32_t external_irqs;
    uint32_t sync_exceptions;
    uint32_t ecall_count;
    uint32_t last_mcause;
    uint32_t last_mepc;
    uint32_t last_mtval;
} maia_trap_stats_t;

/* maia_tick_get preserves IRQ state and, on ESP32-P4 SMP, reads the shared tick
 * counter under the global kernel lock. maia_time_us reads the SoC timebase
 * without that lock; simultaneous snapshots are not serialized. Other ports
 * define their own guarantees. Neither API implies precision or WCET bounds.
 */
uint64_t maia_tick_get(void);
uint64_t maia_time_us(void);
void     maia_trap_get_stats(maia_trap_stats_t *out_stats);
void     maia_trap_record_event(uint32_t mcause, uint32_t mepc, uint32_t mtval);

/* ==========================================================================
 * Deterministic Region Memory Allocator (M4)
 * ========================================================================== */

typedef struct maia_mem_stats {
    size_t   total_bytes;
    size_t   used_bytes;
    size_t   free_bytes;
    size_t   peak_used_bytes;
    uint32_t alloc_count;
    uint32_t free_count;
} maia_mem_stats_t;

/* Boot/quiescent context only; resets all registered regions. Pools must be
 * writable, non-overlapping and remain alive for the allocator's lifetime.
 * Alloc/free/stats are not internally serialized; callers must serialize them.
 */
maia_status_t maia_mem_init(void *pool_base, size_t pool_bytes);
/* Add a distinct writable region after init, only after its memory is usable.
 * The caller owns initialization/mapping and must add it before concurrent use.
 * Up to four regions are supported; overlap is INVALID and a full table is NOMEM.
 */
maia_status_t maia_mem_add_region(void *pool_base, size_t pool_bytes);
void         *maia_mem_alloc(size_t size);
void         *maia_mem_alloc_aligned(size_t size, size_t alignment);
maia_status_t maia_mem_free(void *ptr);
maia_status_t maia_mem_get_alloc_size(const void *ptr, size_t *out_size);
maia_status_t maia_mem_get_stats(maia_mem_stats_t *out_stats);

/* ==========================================================================
 * Synchronization Primitives (M5)
 * ========================================================================== */

typedef struct maia_mutex {
    uint32_t locked;
    int32_t  owner_task_id;
    uint32_t lock_count;
    uint32_t waiters;
} maia_mutex_t;

typedef struct maia_sem {
    uint32_t count;
    uint32_t max_count;
    uint32_t waiters;
} maia_sem_t;

typedef struct maia_queue {
    uint8_t *buffer;
    size_t   item_size;
    size_t   capacity;
    size_t   head;
    size_t   tail;
    size_t   count;
    uint32_t send_waiters;
    uint32_t recv_waiters;
} maia_queue_t;

/* Blocking calls require task context and use task notifications as wake events.
 * The ESP32-P4 SMP backend serializes task-context object state across cores;
 * this is not portable to other ports. Cross-core ISR contention is unqualified.
 * timeout_ticks is in scheduler ticks; MAIA_TASK_WAIT_FOREVER has no deadline.
 * Serialize these calls with direct waits on the same task's notification.
 * Mutex locking does not provide priority inheritance.
 */
maia_status_t maia_mutex_init(maia_mutex_t *mtx);
maia_status_t maia_mutex_trylock(maia_mutex_t *mtx, int32_t task_id);
maia_status_t maia_mutex_lock(maia_mutex_t *mtx, uint32_t timeout_ticks);
maia_status_t maia_mutex_unlock(maia_mutex_t *mtx, int32_t task_id);

maia_status_t maia_sem_init(maia_sem_t *sem, uint32_t initial_count, uint32_t max_count);
maia_status_t maia_sem_trywait(maia_sem_t *sem);
maia_status_t maia_sem_wait(maia_sem_t *sem, uint32_t timeout_ticks);
maia_status_t maia_sem_post(maia_sem_t *sem);
uint32_t      maia_sem_getvalue(const maia_sem_t *sem);

/* Nonblocking copying FIFO, boot/thread/ISR use on single-core paths. On
 * ESP32-P4 SMP, task-context API operations are cross-core serialized by the
 * shared kernel lock; cross-core ISR contention is unqualified. Other ports may
 * provide only local IRQ exclusion. This does not make direct field/storage
 * access safe or provide a blocking wait, ownership transfer or DMA barrier.
 * At most 256 payload bytes are copied per critical section; no latency bound
 * is claimed. Use descriptors for larger payloads and manage their lifetime.
 * Init/reinit requires a quiescent object, not concurrent users. Caller supplies
 * capacity*item_size accessible bytes (non-overlapping with q), and keeps both
 * alive; fields/storage must only be accessed through the API while in use.
 * Source/destination is accessible for item_size bytes, does not alias q/storage,
 * and must remain stable/exclusive for the call. No heap allocation occurs.
 * Init INVALID: null, zero dimensions, oversized item or size/address overflow;
 * failure leaves q untouched. send/recv: INVALID for null arguments/buffer,
 * FULL/EMPTY without modifying queue/payload respectively; otherwise OK.
 * count(NULL) returns zero. Mutex/semaphore contracts are separate.
 */
#define MAIA_QUEUE_MAX_ITEM_BYTES 256U
maia_status_t maia_queue_init(maia_queue_t *q, void *storage, size_t item_size, size_t capacity);
maia_status_t maia_queue_send(maia_queue_t *q, const void *item);
maia_status_t maia_queue_send_wait(maia_queue_t *q, const void *item, uint32_t timeout_ticks);
maia_status_t maia_queue_recv(maia_queue_t *q, void *out_item);
maia_status_t maia_queue_recv_wait(maia_queue_t *q, void *out_item, uint32_t timeout_ticks);
size_t        maia_queue_count(const maia_queue_t *q);

/* ==========================================================================
 * Task & Preemptive/Cooperative Scheduler API (M2)
 * ========================================================================== */

#define MAIA_MAX_TASKS      16U
#define MAIA_TASK_NAME_MAX  16U
#define MAIA_PRIO_IDLE      0U
#define MAIA_PRIO_LOW       1U
#define MAIA_PRIO_NORMAL    2U
#define MAIA_PRIO_HIGH      3U
#define MAIA_PRIO_REALTIME  7U
#define MAIA_SCHED_MAX_CORES 2U
#define MAIA_CORE_MASK_ALL  ((uint8_t)((1U << MAIA_SCHED_MAX_CORES) - 1U))

typedef int32_t maia_task_id_t;
typedef void (*maia_task_entry_fn)(void *arg);

typedef enum maia_task_state {
    MAIA_TASK_UNUSED   = 0,
    MAIA_TASK_READY    = 1,
    MAIA_TASK_RUNNING  = 2,
    MAIA_TASK_SLEEPING = 3,
    MAIA_TASK_BLOCKED  = 4,
    MAIA_TASK_EXITED   = 5
} maia_task_state_t;

typedef struct maia_task_info {
    maia_task_id_t    id;
    char              name[MAIA_TASK_NAME_MAX];
    uint8_t           priority;
    maia_task_state_t state;
    size_t            stack_size;
    uint32_t          run_ticks;
    uint32_t          switches;
    uint64_t          wake_tick;
    uint8_t           affinity; /* Bit n: may run on core n. */
    int8_t            core;     /* Core currently running it, -1 if none. */
} maia_task_info_t;

/* Boot-only reset; returns BUSY once scheduling has started. */
maia_status_t  maia_sched_init(void);
/* Internal idle has its own static stack, consumes no public task slot and is
 * selected only when no application task is READY. current_id is -1 in idle.
 * Stats snapshot is single-core ISR-safe; null output returns INVALID.
 */
typedef struct maia_idle_stats {
    uint64_t ticks;
    uint32_t entries;
} maia_idle_stats_t;
maia_status_t maia_sched_get_idle_stats(maia_idle_stats_t *out_stats);
/* Thread/boot context only; not ISR-safe. Caller owns stack_mem for task lifetime.
 * Returns INVALID for null entry/stack, a stack smaller than the architecture
 * minimum (304 integer, 448 RV32F), or pointer+length overflow; NOMEM when full.
 * Once started, callers must have IRQs enabled; otherwise returns PERM.
 * Active-task overlap and private idle/port stack reservations return INVALID.
 * A guard prefix and alignment space are reserved within the supplied buffer.
 * Readiness is published only after frame/TCB construction, under local exclusion.
 * Minimum size is not a workload stack bound; allow for actual C/interrupt depth.
 */
maia_status_t  maia_task_create(const char *name,
                                maia_task_entry_fn entry,
                                void *arg,
                                uint8_t priority,
                                void *stack_mem,
                                size_t stack_size,
                                maia_task_id_t *out_id);
/* Thread context only, interrupts enabled. Invalid-context yields are fatal.
 * delay_ticks uses scheduler ticks; zero is a yield, nonzero blocks this task.
 * Native delay/exit state transitions commit in the trap after saving context.
 * Deadlines use unsigned modular ticks; uint32 durations are below half-range.
 */
void           maia_task_yield(void);
void           maia_task_delay_ticks(uint32_t ticks);
/* Clean up the current task's runtime state and terminate it. Never returns. */
void           maia_task_exit_current(void) __attribute__((noreturn));
/* Sticky, coalescing notification per task; no payload/count/heap. The
 * ESP32-P4 SMP backend serializes task-context notification/state updates across
 * cores and kicks a remote owning core; task-to-task wakeups are hardware-tested.
 * Cross-core ISR contention is unqualified. Other ports define their own SMP
 * behavior.
 * notify: boot/thread/ISR-safe on single-core paths, preserves IRQ state. OK for
 * a live task, INVALID for negative/out-of-range/UNUSED/EXITED id. ID slots are
 * reusable: caller must retain a live task identity; no generation handle or
 * cancellation is provided.
 * A notification wakes a notification-BLOCKED task to READY; it does not abort
 * sleep/other waits. Otherwise one pending notification is retained (coalesced).
 * A second notify after wake is pending for the next wait. No implicit yield;
 * reschedule occurs at the next trap/IRQ scheduling point.
 * wait: thread-only, IRQs enabled, PERM otherwise. Returns OK after consuming a
 * notification, EMPTY for timeout=0 with none pending, TIMEOUT on finite expiry.
 * FOREVER never expires. Check/consume/block commit after context save via ECALL;
 * timeout/notify serialize, first completion wins. A late notification remains
 * pending for the next wait. No polling/repeated delay is used inside wait.
 * Notification does not replace a data queue: producer publishes data before
 * notify; consumer drains/rechecks its predicate after waking (events coalesce).
 */
#define MAIA_TASK_WAIT_FOREVER UINT32_MAX
maia_status_t maia_task_notify(maia_task_id_t id);
maia_status_t maia_task_wait_notification(uint32_t timeout_ticks);
maia_task_id_t maia_task_current_id(void);
/* Occupied slots including EXITED; reusing an EXITED slot does not grow count. */
uint32_t       maia_task_count(void);
uint32_t       maia_sched_switch_count(void);
maia_status_t  maia_task_get_info(uint32_t index, maia_task_info_t *out_info);

/* Called by timer ISR (or host test harness) on each system tick */
int            maia_sched_tick_isr(void);

/* Port-only selection: validates guards/frame bounds before restore/publication.
 * Returns zero on corruption/invalid SP; native dispatch must halt on that result.
 */
uintptr_t      maia_sched_select_next_sp(uintptr_t current_sp);

/* Starts scheduling the highest-priority ready task */
void           maia_sched_start(void);
/* SMP: a secondary core (IRQs off, its trap port ready) joins scheduling once
 * core 0 has started; returns only on core 0 or if it has nothing to run. */
void           maia_sched_start_secondary(void);
/* Nonzero once maia_sched_start() dispatched the first task. Any context;
 * lock-free acquire load. Core 0 counts as online from maia_sched_init(). */
int            maia_sched_started(void);
/* Bitmask of cores executing the scheduler. */
uint32_t       maia_sched_online_cores(void);
/* Cores a task may run on (bit n = core n). Boot-created tasks default to
 * core 0; runtime-created tasks inherit their creator's mask. A running task
 * moves at its next scheduling point. INVALID for a bad id or mask. */
maia_status_t  maia_task_set_affinity(maia_task_id_t id, uint8_t core_mask);

#ifdef __cplusplus
}
#endif

#endif /* MAIA_KERNEL_H */
