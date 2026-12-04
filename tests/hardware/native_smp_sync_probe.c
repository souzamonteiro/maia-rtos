#include <maia/console.h>
#include <maia/kernel.h>
#include <maia/soc/esp32p4_core1.h>
#include <maia/soc/esp32p4_smp.h>

#define SMP_SYNC_ROUNDS 64U
#define SMP_SYNC_CLOCK_SAMPLES 4096U
#define SMP_SYNC_WAIT_TICKS 250U
#define SMP_SYNC_HOLD_TICKS 100U

typedef struct {
    uint32_t sequence;
    uint32_t check;
} smp_sync_message_t;

static maia_queue_t g_to_core1;
static maia_queue_t g_to_core0;
static maia_mutex_t g_mutex;
static maia_sem_t g_sem;
static _Alignas(16) uint8_t g_to_core1_storage[sizeof(smp_sync_message_t)];
static _Alignas(16) uint8_t g_to_core0_storage[sizeof(smp_sync_message_t)];
static _Alignas(16) uint8_t g_core0_stack[4096U];
static _Alignas(16) uint8_t g_core1_stack[4096U];
static maia_task_id_t g_core0_task = -1;
static maia_task_id_t g_core1_task = -1;
static uint32_t g_errors;
static uint32_t g_clock_ready;
static uint32_t g_clock_reads;
static uint32_t g_tick_reads;
static uint32_t g_send_blocks;
static uint32_t g_recv_blocks;
static uint32_t g_sem_blocks;
static uint32_t g_mutex_blocks;
static uint32_t g_core1_done;

extern void maia_soc_systimer_init(uint32_t hz);

void maia_display_putc(char c) {
    (void)c;
}

void maia_display_refresh_dma_if_needed(void) {
}

static void check(int condition) {
    if (!condition) __atomic_add_fetch(&g_errors, 1U, __ATOMIC_RELAXED);
}

static smp_sync_message_t make_message(uint32_t sequence) {
    smp_sync_message_t message = { sequence, sequence ^ UINT32_C(0xa55ac33c) };
    return message;
}

static void check_message(const smp_sync_message_t *message, uint32_t sequence) {
    check(message->sequence == sequence);
    check(message->check == (sequence ^ UINT32_C(0xa55ac33c)));
}

static int wait_task_state(maia_task_id_t id, maia_task_state_t expected,
                           uint32_t timeout_ticks) {
    for (uint32_t elapsed = 0U; elapsed < timeout_ticks; ++elapsed) {
        maia_task_info_t info;
        if (maia_task_get_info((uint32_t)id, &info) != MAIA_OK) return 0;
        if (info.state == expected) return 1;
        maia_task_delay_ticks(1U);
    }
    return 0;
}

static void run_clock_reads(uint32_t expected_core) {
    maia_task_info_t info;
    maia_task_id_t current = maia_task_current_id();
    if (current < 0 ||
        maia_task_get_info((uint32_t)current, &info) != MAIA_OK) {
        check(0);
        return;
    }
    check(info.core == (int8_t)expected_core);

    __atomic_add_fetch(&g_clock_ready, 1U, __ATOMIC_RELEASE);
    for (uint32_t tick = 0U;
         tick < SMP_SYNC_WAIT_TICKS &&
         __atomic_load_n(&g_clock_ready, __ATOMIC_ACQUIRE) != 2U;
         ++tick) {
        maia_task_delay_ticks(1U);
    }
    check(__atomic_load_n(&g_clock_ready, __ATOMIC_ACQUIRE) == 2U);

    uint64_t previous = maia_time_us();
    uint64_t previous_tick = maia_tick_get();
    for (uint32_t sample = 0U; sample < SMP_SYNC_CLOCK_SAMPLES; ++sample) {
        uint64_t now = maia_time_us();
        uint64_t tick = maia_tick_get();
        check(now >= previous);
        check(tick >= previous_tick);
        previous = now;
        previous_tick = tick;
        __atomic_add_fetch(&g_clock_reads, 1U, __ATOMIC_RELAXED);
        __atomic_add_fetch(&g_tick_reads, 1U, __ATOMIC_RELAXED);
    }
}

static void core1_worker(void *arg) {
    (void)arg;
    run_clock_reads(1U);

    smp_sync_message_t ready = make_message(UINT32_MAX);
    check(maia_queue_send_wait(&g_to_core0, &ready, SMP_SYNC_WAIT_TICKS) == MAIA_OK);

    /* Hold the consumer so the first producer must block on the full queue. */
    maia_task_delay_ticks(SMP_SYNC_HOLD_TICKS);

    maia_task_info_t sender_info;
    if (maia_task_get_info((uint32_t)g_core0_task, &sender_info) != MAIA_OK)
        check(0);
    else if (sender_info.state == MAIA_TASK_BLOCKED)
        __atomic_add_fetch(&g_send_blocks, 1U, __ATOMIC_RELAXED);
    else
        check(0);
    smp_sync_message_t message;
    check(maia_queue_recv_wait(&g_to_core1, &message, SMP_SYNC_WAIT_TICKS) == MAIA_OK);
    check_message(&message, 0U);
    check(maia_queue_recv_wait(&g_to_core1, &message, SMP_SYNC_WAIT_TICKS) == MAIA_OK);
    check_message(&message, 1U);

    smp_sync_message_t reply = make_message(1U);
    check(maia_queue_send_wait(&g_to_core0, &reply, SMP_SYNC_WAIT_TICKS) == MAIA_OK);

    for (uint32_t sequence = 2U; sequence < SMP_SYNC_ROUNDS; ++sequence) {
        check(maia_queue_recv_wait(&g_to_core1, &message, SMP_SYNC_WAIT_TICKS) == MAIA_OK);
        check_message(&message, sequence);
        reply = make_message(sequence);
        check(maia_queue_send_wait(&g_to_core0, &reply, SMP_SYNC_WAIT_TICKS) == MAIA_OK);
    }

    check(maia_sem_wait(&g_sem, SMP_SYNC_WAIT_TICKS) == MAIA_OK);
    reply = make_message(UINT32_MAX - 1U);
    check(maia_queue_send_wait(&g_to_core0, &reply, SMP_SYNC_WAIT_TICKS) == MAIA_OK);

    check(maia_queue_recv_wait(&g_to_core1, &message, SMP_SYNC_WAIT_TICKS) == MAIA_OK);
    check_message(&message, UINT32_MAX - 2U);
    maia_status_t lock_status = maia_mutex_lock(&g_mutex, SMP_SYNC_WAIT_TICKS);
    check(lock_status == MAIA_OK);
    if (lock_status == MAIA_OK) check(maia_mutex_unlock(&g_mutex, maia_task_current_id()) == MAIA_OK);
    reply = make_message(UINT32_MAX - 3U);
    check(maia_queue_send_wait(&g_to_core0, &reply, SMP_SYNC_WAIT_TICKS) == MAIA_OK);

    __atomic_store_n(&g_core1_done, 1U, __ATOMIC_RELEASE);
}

static void print_u32(uint32_t value) {
    char digits[10];
    uint32_t count = 0U;
    do {
        digits[count++] = (char)('0' + value % 10U);
        value /= 10U;
    } while (value != 0U);
    while (count != 0U) maia_console_putc(digits[--count]);
}

static void fail(const char *stage, int32_t result) {
    maia_console_puts("MAIA_NATIVE_SMP_SYNC_FAIL stage=");
    maia_console_puts(stage);
    maia_console_puts(" result=");
    print_u32((uint32_t)(-result));
    maia_console_puts("\n");
    for (;;) __asm__ volatile("wfi");
}

static void core0_sender(void *arg) {
    (void)arg;
    run_clock_reads(0U);

    smp_sync_message_t message;
    if (maia_queue_recv_wait(&g_to_core0, &message, SMP_SYNC_WAIT_TICKS) != MAIA_OK)
        check(0);
    else
        check_message(&message, UINT32_MAX);

    check(wait_task_state(g_core1_task, MAIA_TASK_SLEEPING, SMP_SYNC_WAIT_TICKS));
    message = make_message(0U);
    check(maia_queue_send_wait(&g_to_core1, &message, SMP_SYNC_WAIT_TICKS) == MAIA_OK);
    message = make_message(1U);
    check(maia_queue_send_wait(&g_to_core1, &message, SMP_SYNC_WAIT_TICKS) == MAIA_OK);

    if (maia_queue_recv_wait(&g_to_core0, &message, SMP_SYNC_WAIT_TICKS) != MAIA_OK) {
        check(0);
    } else {
        check_message(&message, 1U);
    }

    for (uint32_t sequence = 2U; sequence < SMP_SYNC_ROUNDS; ++sequence) {
        if (wait_task_state(g_core1_task, MAIA_TASK_BLOCKED, SMP_SYNC_WAIT_TICKS))
            __atomic_add_fetch(&g_recv_blocks, 1U, __ATOMIC_RELAXED);
        else
            check(0);
        message = make_message(sequence);
        check(maia_queue_send_wait(&g_to_core1, &message, SMP_SYNC_WAIT_TICKS) == MAIA_OK);
        if (maia_queue_recv_wait(&g_to_core0, &message, SMP_SYNC_WAIT_TICKS) != MAIA_OK) {
            check(0);
        } else {
            check_message(&message, sequence);
        }
    }

    if (wait_task_state(g_core1_task, MAIA_TASK_BLOCKED, SMP_SYNC_WAIT_TICKS))
        __atomic_add_fetch(&g_sem_blocks, 1U, __ATOMIC_RELAXED);
    else
        check(0);
    check(maia_sem_post(&g_sem) == MAIA_OK);
    if (maia_queue_recv_wait(&g_to_core0, &message, SMP_SYNC_WAIT_TICKS) != MAIA_OK) {
        check(0);
    } else {
        check_message(&message, UINT32_MAX - 1U);
    }

    check(maia_mutex_lock(&g_mutex, SMP_SYNC_WAIT_TICKS) == MAIA_OK);
    message = make_message(UINT32_MAX - 2U);
    check(maia_queue_send_wait(&g_to_core1, &message, SMP_SYNC_WAIT_TICKS) == MAIA_OK);
    if (wait_task_state(g_core1_task, MAIA_TASK_BLOCKED, SMP_SYNC_WAIT_TICKS))
        __atomic_add_fetch(&g_mutex_blocks, 1U, __ATOMIC_RELAXED);
    else
        check(0);
    check(maia_mutex_unlock(&g_mutex, maia_task_current_id()) == MAIA_OK);
    if (maia_queue_recv_wait(&g_to_core0, &message, SMP_SYNC_WAIT_TICKS) != MAIA_OK) {
        check(0);
    } else {
        check_message(&message, UINT32_MAX - 3U);
    }

    check(wait_task_state(g_core1_task, MAIA_TASK_EXITED, SMP_SYNC_WAIT_TICKS));
    check(__atomic_load_n(&g_core1_done, __ATOMIC_ACQUIRE) == 1U);
    uint32_t errors = __atomic_load_n(&g_errors, __ATOMIC_RELAXED);
    uint32_t reads = __atomic_load_n(&g_clock_reads, __ATOMIC_RELAXED);
    uint32_t tick_reads = __atomic_load_n(&g_tick_reads, __ATOMIC_RELAXED);
    uint32_t send_blocks = __atomic_load_n(&g_send_blocks, __ATOMIC_RELAXED);
    uint32_t recv_blocks = __atomic_load_n(&g_recv_blocks, __ATOMIC_RELAXED);
    uint32_t sem_blocks = __atomic_load_n(&g_sem_blocks, __ATOMIC_RELAXED);
    uint32_t mutex_blocks = __atomic_load_n(&g_mutex_blocks, __ATOMIC_RELAXED);
    maia_console_puts("SMP_SYNC rounds=");
    print_u32(SMP_SYNC_ROUNDS);
    maia_console_puts(" clock_reads=");
    print_u32(reads);
    maia_console_puts(" tick_reads=");
    print_u32(tick_reads);
    maia_console_puts(" send_blocks=");
    print_u32(send_blocks);
    maia_console_puts(" recv_blocks=");
    print_u32(recv_blocks);
    maia_console_puts(" sem_blocks=");
    print_u32(sem_blocks);
    maia_console_puts(" mutex_blocks=");
    print_u32(mutex_blocks);
    maia_console_puts(" errors=");
    print_u32(errors);
    maia_console_puts("\n");
    if (errors == 0U && reads == 2U * SMP_SYNC_CLOCK_SAMPLES &&
        tick_reads == 2U * SMP_SYNC_CLOCK_SAMPLES && send_blocks == 1U &&
        recv_blocks == SMP_SYNC_ROUNDS - 2U && sem_blocks == 1U &&
        mutex_blocks == 1U) {
        maia_console_puts("MAIA_NATIVE_SMP_SYNC_PASS\n");
        maia_console_puts("MAIA_NATIVE_PREEMPT_PASS\n");
    } else {
        maia_console_puts("MAIA_NATIVE_SMP_SYNC_FAIL stage=checks result=");
        print_u32(errors);
        maia_console_puts("\nMAIA_NATIVE_PREEMPT_FAIL\n");
    }
    for (;;) __asm__ volatile("wfi");
}

void maia_boot_main(void) {
    maia_core1_report_t core1_report;
    if (maia_esp32p4_core1_start(&core1_report) != MAIA_CORE1_OK)
        fail("core1_start", MAIA_CORE1_FAULT);

    maia_soc_systimer_init(1000U);
    maia_esp32p4_smp_init_core0();
    if (maia_sched_init() != MAIA_OK) fail("scheduler_init", MAIA_ERR_BUSY);
    if (maia_queue_init(&g_to_core1, g_to_core1_storage,
                        sizeof(smp_sync_message_t), 1U) != MAIA_OK)
        fail("queue_core1", MAIA_ERR_INVALID);
    if (maia_queue_init(&g_to_core0, g_to_core0_storage,
                        sizeof(smp_sync_message_t), 1U) != MAIA_OK)
        fail("queue_core0", MAIA_ERR_INVALID);
    if (maia_mutex_init(&g_mutex) != MAIA_OK) fail("mutex_init", MAIA_ERR_INVALID);
    if (maia_sem_init(&g_sem, 0U, 1U) != MAIA_OK) fail("sem_init", MAIA_ERR_INVALID);
    if (maia_task_create("smp_sender", core0_sender, NULL, MAIA_PRIO_NORMAL,
                         g_core0_stack, sizeof(g_core0_stack), &g_core0_task) != MAIA_OK)
        fail("sender_create", MAIA_ERR_INVALID);
    if (maia_task_create("smp_receiver", core1_worker, NULL, MAIA_PRIO_NORMAL,
                         g_core1_stack, sizeof(g_core1_stack), &g_core1_task) != MAIA_OK)
        fail("receiver_create", MAIA_ERR_INVALID);
    if (maia_task_set_affinity(g_core1_task, 2U) != MAIA_OK)
        fail("receiver_affinity", MAIA_ERR_INVALID);
    if (maia_esp32p4_smp_launch_core1() != MAIA_CORE1_OK)
        fail("core1_launch", MAIA_CORE1_FAULT);

    maia_sched_start();
    fail("scheduler_returned", MAIA_ERR_INVALID);
}
