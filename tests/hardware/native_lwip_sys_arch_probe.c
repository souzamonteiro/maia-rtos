#include <maia/console.h>
#include <maia/kernel.h>
#include <maia/soc/esp32p4_core1.h>
#include <maia/soc/esp32p4_smp.h>

#include "lwip/opt.h"
#include "lwip/tcpip.h"

#if NO_SYS != 0 || LWIP_DHCP != 0 || LWIP_DNS != 0 || LWIP_IPV4 != 1 || \
    LWIP_IPV6 != 0 || LWIP_NETCONN != 0 || LWIP_SOCKET != 0 || \
    LWIP_TCPIP_CORE_LOCKING != 0
#error "The RAM probe requires the isolated Maia lwIP configuration"
#endif
#ifndef LWIP_RAND
#error "The RAM probe must use the native Maia RNG provider"
#endif
#ifdef TCPIP_THREAD_TEST
#error "The RAM probe must run the real tcpip_thread"
#endif

#define LWIP_PROBE_WAIT_TICKS 5000U
#define LWIP_PROBE_HEAP_BYTES 32768U
#define LWIP_PROBE_STACK_BYTES 4096U

static _Alignas(16) uint8_t g_heap_pool[LWIP_PROBE_HEAP_BYTES];
static _Alignas(16) uint8_t g_core0_stack[LWIP_PROBE_STACK_BYTES];
static _Alignas(16) uint8_t g_core1_stack[LWIP_PROBE_STACK_BYTES];
static maia_sem_t g_lwip_ready;
static maia_sem_t g_callback_complete;
static maia_task_id_t g_core0_task = -1;
static maia_task_id_t g_core1_task = -1;
static uint32_t g_errors;
static uint32_t g_init_done;
static uint32_t g_tcpip_core_verified;
static uint32_t g_callback_wait_seen;
static uint32_t g_async_callbacks;
static uint32_t g_expected_token;

extern void maia_soc_systimer_init(uint32_t hz);

void maia_display_putc(char c) {
    (void)c;
}

void maia_display_refresh_dma_if_needed(void) {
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

static _Noreturn void probe_fail(const char *stage) {
    maia_console_puts("MAIA_NATIVE_LWIP_SYS_ARCH_FAIL stage=");
    maia_console_puts(stage);
    maia_console_puts("\n");
    for (;;) __asm__ volatile("wfi");
}

void maia_lwip_platform_assert(const char *message) {
    maia_console_puts("MAIA_NATIVE_LWIP_SYS_ARCH_FAIL stage=lwip_assert message=");
    maia_console_puts(message != NULL ? message : "(null)");
    maia_console_puts("\n");
    for (;;) __asm__ volatile("wfi");
}

static void record_error(void) {
    __atomic_add_fetch(&g_errors, 1U, __ATOMIC_RELAXED);
}

static int current_task_on_core(uint32_t expected_core) {
    maia_task_id_t task_id = maia_task_current_id();
    maia_task_info_t info;
    return task_id >= 0 &&
           maia_task_get_info((uint32_t)task_id, &info) == MAIA_OK &&
           info.core == (int8_t)expected_core;
}

static void tcpip_initialized(void *arg) {
    if (arg != NULL || !current_task_on_core(1U)) record_error();
    __atomic_store_n(&g_tcpip_core_verified, 1U, __ATOMIC_RELEASE);
    __atomic_store_n(&g_init_done, 1U, __ATOMIC_RELEASE);
    if (maia_sem_post(&g_lwip_ready) != MAIA_OK) record_error();
}

static void tcpip_bootstrap(void *arg) {
    (void)arg;
    tcpip_init(tcpip_initialized, NULL);
    maia_task_exit_current();
}

static void callback_wait_probe(void *arg) {
    uint32_t token = (uint32_t)(uintptr_t)arg;
    if (!current_task_on_core(1U) ||
        token != __atomic_load_n(&g_expected_token, __ATOMIC_ACQUIRE))
        record_error();
    __atomic_store_n(&g_callback_wait_seen, 1U, __ATOMIC_RELEASE);
}

static void callback_probe(void *arg) {
    uint32_t token = (uint32_t)(uintptr_t)arg;
    if (!current_task_on_core(1U) ||
        token != __atomic_load_n(&g_expected_token, __ATOMIC_ACQUIRE))
        record_error();
    __atomic_add_fetch(&g_async_callbacks, 1U, __ATOMIC_RELAXED);
    if (maia_sem_post(&g_callback_complete) != MAIA_OK) record_error();
}

static void wait_for_async_callback(void) {
    if (maia_sem_wait(&g_callback_complete, LWIP_PROBE_WAIT_TICKS) != MAIA_OK)
        probe_fail("callback_timeout");
}

static void lwip_client(void *arg) {
    (void)arg;
    if (!current_task_on_core(0U)) record_error();
    if (maia_sem_wait(&g_lwip_ready, LWIP_PROBE_WAIT_TICKS) != MAIA_OK)
        probe_fail("init_timeout");
    if (__atomic_load_n(&g_init_done, __ATOMIC_ACQUIRE) != 1U ||
        __atomic_load_n(&g_tcpip_core_verified, __ATOMIC_ACQUIRE) != 1U)
        record_error();

    uint32_t rand_sample = LWIP_RAND();

    __atomic_store_n(&g_expected_token, UINT32_C(0x51a7), __ATOMIC_RELEASE);
    if (tcpip_callback_wait(callback_wait_probe,
                            (void *)(uintptr_t)UINT32_C(0x51a7)) != ERR_OK)
        probe_fail("callback_wait");

    __atomic_store_n(&g_expected_token, UINT32_C(0x62b8), __ATOMIC_RELEASE);
    if (tcpip_callback(callback_probe,
                       (void *)(uintptr_t)UINT32_C(0x62b8)) != ERR_OK)
        probe_fail("callback_post");
    wait_for_async_callback();

    __atomic_store_n(&g_expected_token, UINT32_C(0x73c9), __ATOMIC_RELEASE);
    if (tcpip_try_callback(callback_probe,
                           (void *)(uintptr_t)UINT32_C(0x73c9)) != ERR_OK)
        probe_fail("callback_try_post");
    wait_for_async_callback();

    uint32_t errors = __atomic_load_n(&g_errors, __ATOMIC_RELAXED);
    uint32_t callback_wait_seen =
        __atomic_load_n(&g_callback_wait_seen, __ATOMIC_ACQUIRE);
    uint32_t async_callbacks =
        __atomic_load_n(&g_async_callbacks, __ATOMIC_RELAXED);
    maia_console_puts("LWIP_SYS_ARCH init=");
    print_u32(__atomic_load_n(&g_init_done, __ATOMIC_ACQUIRE));
    maia_console_puts(" tcpip_core=");
    print_u32(__atomic_load_n(&g_tcpip_core_verified, __ATOMIC_ACQUIRE));
    maia_console_puts(" callback_wait=");
    print_u32(callback_wait_seen);
    maia_console_puts(" callbacks=");
    print_u32(async_callbacks);
    maia_console_puts(" lwip_rand=");
    print_u32(rand_sample);
    maia_console_puts(" errors=");
    print_u32(errors);
    maia_console_puts("\n");

    if (errors == 0U && callback_wait_seen == 1U && async_callbacks == 2U) {
        maia_console_puts("MAIA_NATIVE_LWIP_SYS_ARCH_PASS\n");
    } else {
        maia_console_puts("MAIA_NATIVE_LWIP_SYS_ARCH_FAIL stage=checks errors=");
        print_u32(errors);
        maia_console_puts("\n");
    }
    for (;;) __asm__ volatile("wfi");
}

void maia_boot_main(void) {
    maia_core1_report_t core1_report;
    if (maia_esp32p4_core1_start(&core1_report) != MAIA_CORE1_OK)
        probe_fail("core1_start");

    maia_soc_systimer_init(1000U);
    maia_esp32p4_smp_init_core0();
    if (maia_sched_init() != MAIA_OK) probe_fail("scheduler_init");
    if (maia_mem_init(g_heap_pool, sizeof(g_heap_pool)) != MAIA_OK)
        probe_fail("heap_init");
    if (maia_sem_init(&g_lwip_ready, 0U, 1U) != MAIA_OK ||
        maia_sem_init(&g_callback_complete, 0U, 1U) != MAIA_OK)
        probe_fail("semaphore_init");
    if (maia_task_create("lwip_boot", tcpip_bootstrap, NULL, MAIA_PRIO_NORMAL,
                         g_core1_stack, sizeof(g_core1_stack),
                         &g_core1_task) != MAIA_OK)
        probe_fail("tcpip_boot_create");
    if (maia_task_set_affinity(g_core1_task, 2U) != MAIA_OK)
        probe_fail("tcpip_boot_affinity");
    if (maia_task_create("lwip_client", lwip_client, NULL, MAIA_PRIO_NORMAL,
                         g_core0_stack, sizeof(g_core0_stack),
                         &g_core0_task) != MAIA_OK)
        probe_fail("client_create");
    if (maia_esp32p4_smp_launch_core1() != MAIA_CORE1_OK)
        probe_fail("core1_launch");

    maia_sched_start();
    probe_fail("scheduler_returned");
}
