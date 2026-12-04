#include <maia/kernel.h>
#include <maia/scheduler_internal.h>
#include <maia/arch/riscv_stack.h>
#include <maia/arch/irq.h>
#include <stdio.h>

static uint8_t stacks[2][1024] __attribute__((aligned(16)));
static maia_task_id_t waiter;
static maia_task_id_t signaler;
static uintptr_t waiter_sp;
static uintptr_t signaler_sp;
static void (*signal_action)(void);
static unsigned wait_calls;
static unsigned failure;

static void task(void *arg) { (void)arg; }

maia_status_t maia_arch_wait_notification_trap(uint32_t timeout_ticks) {
    ++wait_calls;
    maia_status_t status = maia_sched_wait_notification_isr(timeout_ticks);
    if (status != MAIA_OK) {
        ++failure;
        return status;
    }

    uintptr_t next_sp = maia_sched_select_next_sp(waiter_sp);
    if (next_sp != signaler_sp || maia_task_current_id() != signaler) {
        ++failure;
        return MAIA_ERR_BUSY;
    }

    if (signal_action != NULL) {
        signal_action();
    } else if (timeout_ticks != MAIA_TASK_WAIT_FOREVER) {
        for (uint32_t i = 0U; i < timeout_ticks; ++i) {
            (void)maia_sched_tick_isr();
        }
    } else {
        ++failure;
        return MAIA_ERR_PERM;
    }

    uintptr_t resumed_sp = maia_sched_select_next_sp(signaler_sp);
    if (resumed_sp != waiter_sp || maia_task_current_id() != waiter) {
        ++failure;
        return MAIA_ERR_BUSY;
    }
    return (maia_status_t)(int32_t)((uint32_t *)resumed_sp)[6];
}

static int setup(void) {
    signal_action = NULL;
    wait_calls = 0U;
    failure = 0U;
    if (maia_sched_init() != MAIA_OK ||
        maia_task_create("waiter", task, NULL, 3U, stacks[0], sizeof stacks[0], &waiter) != MAIA_OK ||
        maia_task_create("signaler", task, NULL, 2U, stacks[1], sizeof stacks[1], &signaler) != MAIA_OK) {
        return 0;
    }
    waiter_sp = maia_sched_select_next_sp(0U);
    signaler_sp = maia_stack_top((uintptr_t)stacks[1], sizeof stacks[1]) -
                  MAIA_RISCV_CONTEXT_BYTES;
    return waiter_sp != 0U && maia_task_current_id() == waiter;
}

static maia_sem_t *active_sem;
static maia_mutex_t *active_mutex;
static maia_queue_t *active_queue;
static uint32_t queue_input;
static uint32_t queue_output;
static unsigned spurious_count;

static void post_sem(void) { (void)maia_sem_post(active_sem); }
static void unlock_mutex(void) { (void)maia_mutex_unlock(active_mutex, signaler); }
static void send_queue_item(void) { (void)maia_queue_send(active_queue, &queue_input); }
static void receive_queue_item(void) { (void)maia_queue_recv(active_queue, &queue_output); }
static void spurious_then_post(void) {
    if (spurious_count++ == 0U) (void)maia_task_notify(waiter);
    else (void)maia_sem_post(active_sem);
}

#define CHECK(condition) do { \
    if (!(condition)) { \
        printf("FAIL line %d\n", __LINE__); \
        return 1; \
    } \
} while (0)

int main(void) {
    maia_sem_t sem;
    CHECK(maia_sched_init() == MAIA_OK);
    CHECK(maia_sem_init(&sem, 0U, 1U) == MAIA_OK);
    CHECK(maia_sem_wait(&sem, 1U) == MAIA_ERR_PERM);

    CHECK(setup());
    CHECK(maia_sem_init(&sem, 1U, 1U) == MAIA_OK);
    uintptr_t irq = maia_arch_irq_save();
    CHECK(maia_sem_wait(&sem, 5U) == MAIA_ERR_PERM && sem.count == 1U);
    maia_arch_irq_restore(irq);
    CHECK(maia_sem_wait(&sem, 5U) == MAIA_OK && wait_calls == 0U);
    CHECK(maia_sem_init(&sem, 0U, 1U) == MAIA_OK);
    CHECK(maia_sem_wait(&sem, 0U) == MAIA_ERR_EMPTY && wait_calls == 0U);
    active_sem = &sem;
    signal_action = post_sem;
    CHECK(maia_sem_wait(&sem, 5U) == MAIA_OK && wait_calls == 1U && sem.count == 0U);

    CHECK(setup());
    CHECK(maia_sem_init(&sem, 0U, 1U) == MAIA_OK);
    active_sem = &sem;
    spurious_count = 0U;
    signal_action = spurious_then_post;
    CHECK(maia_sem_wait(&sem, 5U) == MAIA_OK && wait_calls == 2U && spurious_count == 2U);

    CHECK(setup());
    maia_mutex_t mutex;
    CHECK(maia_mutex_init(&mutex) == MAIA_OK);
    CHECK(maia_mutex_trylock(&mutex, signaler) == MAIA_OK);
    CHECK(maia_mutex_lock(&mutex, 0U) == MAIA_ERR_BUSY && wait_calls == 0U);
    active_mutex = &mutex;
    signal_action = unlock_mutex;
    CHECK(maia_mutex_lock(&mutex, 5U) == MAIA_OK && mutex.owner_task_id == waiter);
    CHECK(maia_mutex_unlock(&mutex, waiter) == MAIA_OK);

    CHECK(setup());
    maia_queue_t queue;
    uint32_t storage[1];
    queue_input = 0x12345678U;
    CHECK(maia_queue_init(&queue, storage, sizeof storage[0], 1U) == MAIA_OK);
    CHECK(maia_queue_recv_wait(&queue, &queue_output, 0U) == MAIA_ERR_EMPTY);
    active_queue = &queue;
    signal_action = send_queue_item;
    CHECK(maia_queue_recv_wait(&queue, &queue_output, 5U) == MAIA_OK);
    CHECK(queue_output == queue_input && maia_queue_count(&queue) == 0U);

    CHECK(setup());
    uint32_t first = 1U;
    uint32_t second = 2U;
    CHECK(maia_queue_init(&queue, storage, sizeof storage[0], 1U) == MAIA_OK);
    CHECK(maia_queue_send(&queue, &first) == MAIA_OK);
    CHECK(maia_queue_send_wait(&queue, &second, 0U) == MAIA_ERR_FULL);
    active_queue = &queue;
    signal_action = receive_queue_item;
    CHECK(maia_queue_send_wait(&queue, &second, 5U) == MAIA_OK);
    CHECK(maia_queue_recv(&queue, &queue_output) == MAIA_OK && queue_output == second);

    CHECK(setup());
    CHECK(maia_sem_init(&sem, 0U, 1U) == MAIA_OK);
    CHECK(maia_sem_wait(&sem, 2U) == MAIA_ERR_TIMEOUT);
    CHECK(wait_calls == 1U && sem.waiters == 0U && failure == 0U);

    CHECK(setup());
    CHECK(maia_mutex_init(&mutex) == MAIA_OK);
    CHECK(maia_mutex_trylock(&mutex, signaler) == MAIA_OK);
    CHECK(maia_mutex_lock(&mutex, 2U) == MAIA_ERR_TIMEOUT);
    CHECK(mutex.owner_task_id == signaler && mutex.waiters == 0U && wait_calls == 1U);

    CHECK(setup());
    CHECK(maia_queue_init(&queue, storage, sizeof storage[0], 1U) == MAIA_OK);
    CHECK(maia_queue_recv_wait(&queue, &queue_output, 2U) == MAIA_ERR_TIMEOUT);
    CHECK(queue.recv_waiters == 0U && wait_calls == 1U);

    CHECK(setup());
    CHECK(maia_queue_init(&queue, storage, sizeof storage[0], 1U) == MAIA_OK);
    CHECK(maia_queue_send(&queue, &first) == MAIA_OK);
    CHECK(maia_queue_send_wait(&queue, &second, 2U) == MAIA_ERR_TIMEOUT);
    CHECK(queue.send_waiters == 0U && queue.count == 1U && wait_calls == 1U);

    puts("PASS: blocking mutex/semaphore/queue waits, deadlines and spurious notifications");
    return 0;
}
