#include <maia/console.h>
#include <maia/kernel.h>
#include <maia/soc/esp32p4_core1.h>
#include <maia/soc/esp32p4_smp.h>

#include "lwip/opt.h"
#include "lwip/ip4_addr.h"
#include "lwip/tcpip.h"
#include "lwip/udp.h"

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
#define IPV4_UDP_TEST_PORT 12345U
#define IPV4_UDP_TEST_SOURCE_PORT 40000U
#define IPV4_UDP_TEST_FRAME_BYTES 60U
#define IPV4_UDP_TEST_PAYLOAD_BYTES 4U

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
static struct netif g_ipv4_test_netif;
static struct udp_pcb *g_ipv4_test_udp;
static maia_sem_t g_ipv4_test_complete;
static uint32_t g_ipv4_udp_received;
static uint32_t g_ipv4_payload_valid;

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

static uint16_t ipv4_header_checksum(const uint8_t *header) {
    uint32_t sum = 0U;
    for (uint32_t i = 0U; i < 20U; i += 2U)
        sum += ((uint32_t)header[i] << 8U) | header[i + 1U];
    while ((sum >> 16U) != 0U) sum = (sum & 0xFFFFU) + (sum >> 16U);
    return (uint16_t)~sum;
}

static void build_ipv4_udp_frame(uint8_t frame[IPV4_UDP_TEST_FRAME_BYTES],
                                 const uint8_t destination_mac[6]) {
    static const uint8_t source_mac[6] = {0x02U, 0x00U, 0x00U, 0x00U, 0x00U, 0x02U};
    static const uint8_t payload[IPV4_UDP_TEST_PAYLOAD_BYTES] = {'M', 'A', 'I', 'A'};
    for (uint32_t i = 0U; i < IPV4_UDP_TEST_FRAME_BYTES; ++i) frame[i] = 0U;
    for (uint32_t i = 0U; i < 6U; ++i) {
        frame[i] = destination_mac[i];
        frame[i + 6U] = source_mac[i];
    }
    frame[12] = 0x08U;
    frame[13] = 0x00U;
    frame[14] = 0x45U;
    frame[17] = 0x20U;
    frame[19] = 0x01U;
    frame[22] = 64U;
    frame[23] = 17U;
    frame[26] = 192U;
    frame[28] = 2U;
    frame[29] = 2U;
    frame[30] = 192U;
    frame[32] = 2U;
    frame[33] = 1U;
    uint16_t checksum = ipv4_header_checksum(frame + 14U);
    frame[24] = (uint8_t)(checksum >> 8U);
    frame[25] = (uint8_t)checksum;
    frame[34] = (uint8_t)(IPV4_UDP_TEST_SOURCE_PORT >> 8U);
    frame[35] = (uint8_t)IPV4_UDP_TEST_SOURCE_PORT;
    frame[36] = (uint8_t)(IPV4_UDP_TEST_PORT >> 8U);
    frame[37] = (uint8_t)IPV4_UDP_TEST_PORT;
    frame[39] = 12U;
    for (uint32_t i = 0U; i < sizeof(payload); ++i) frame[42U + i] = payload[i];
}

static err_t discard_test_netif_output(struct netif *netif, struct pbuf *packet) {
    (void)netif;
    (void)packet;
    return ERR_OK;
}

static err_t init_ipv4_test_netif(struct netif *netif) {
    static const uint8_t mac[6] = {0x02U, 0x00U, 0x00U, 0x00U, 0x00U, 0x01U};
    netif->name[0] = 'm';
    netif->name[1] = 't';
    netif->mtu = 1500U;
    netif->hwaddr_len = 6U;
    for (uint32_t i = 0U; i < sizeof(mac); ++i) netif->hwaddr[i] = mac[i];
    netif->linkoutput = discard_test_netif_output;
    netif->flags = NETIF_FLAG_BROADCAST | NETIF_FLAG_ETHARP | NETIF_FLAG_ETHERNET;
    return ERR_OK;
}

static void receive_ipv4_udp_test(void *arg, struct udp_pcb *pcb,
                                  struct pbuf *packet, const ip_addr_t *source,
                                  u16_t source_port) {
    static const uint8_t expected[IPV4_UDP_TEST_PAYLOAD_BYTES] = {'M', 'A', 'I', 'A'};
    uint8_t actual[IPV4_UDP_TEST_PAYLOAD_BYTES];
    (void)arg;
    if (pcb != g_ipv4_test_udp || source == NULL || !current_task_on_core(1U))
        record_error();
    int valid = packet != NULL && packet->tot_len == sizeof(expected) &&
                source_port == IPV4_UDP_TEST_SOURCE_PORT &&
                pbuf_copy_partial(packet, actual, sizeof(actual), 0U) == sizeof(actual);
    if (valid) {
        for (uint32_t i = 0U; i < sizeof(expected); ++i)
            if (actual[i] != expected[i]) valid = 0;
    }
    __atomic_store_n(&g_ipv4_payload_valid, (uint32_t)valid, __ATOMIC_RELEASE);
    if (packet != NULL) (void)pbuf_free(packet);
    __atomic_add_fetch(&g_ipv4_udp_received, 1U, __ATOMIC_RELAXED);
    if (maia_sem_post(&g_ipv4_test_complete) != MAIA_OK) record_error();
}

static void setup_ipv4_test_netif(void *arg) {
    ip4_addr_t address;
    ip4_addr_t netmask;
    ip4_addr_t gateway;
    (void)arg;
    IP4_ADDR(&address, 192U, 0U, 2U, 1U);
    IP4_ADDR(&netmask, 255U, 255U, 255U, 0U);
    IP4_ADDR(&gateway, 192U, 0U, 2U, 254U);
    if (netif_add(&g_ipv4_test_netif, &address, &netmask, &gateway, NULL,
                  init_ipv4_test_netif, tcpip_input) != &g_ipv4_test_netif)
        probe_fail("netif_add");
    netif_set_default(&g_ipv4_test_netif);
    netif_set_up(&g_ipv4_test_netif);
    netif_set_link_up(&g_ipv4_test_netif);
    g_ipv4_test_udp = udp_new();
    if (g_ipv4_test_udp == NULL ||
        udp_bind(g_ipv4_test_udp, IP_ADDR_ANY, IPV4_UDP_TEST_PORT) != ERR_OK)
        probe_fail("udp_bind");
    udp_recv(g_ipv4_test_udp, receive_ipv4_udp_test, NULL);
}

static void cleanup_ipv4_test_netif(void *arg) {
    (void)arg;
    udp_remove(g_ipv4_test_udp);
    g_ipv4_test_udp = NULL;
    netif_remove(&g_ipv4_test_netif);
}

static uint32_t exercise_ipv4_udp_input(void) {
    uint8_t frame[IPV4_UDP_TEST_FRAME_BYTES];
    struct pbuf *packet;
    if (tcpip_callback_wait(setup_ipv4_test_netif, NULL) != ERR_OK)
        probe_fail("netif_setup_callback");
    build_ipv4_udp_frame(frame, g_ipv4_test_netif.hwaddr);
    packet = pbuf_alloc(PBUF_RAW, sizeof(frame), PBUF_RAM);
    if (packet == NULL) probe_fail("frame_pbuf_alloc");
    if (pbuf_take(packet, frame, sizeof(frame)) != ERR_OK)
        probe_fail("frame_pbuf_copy");
    pbuf_ref(packet);
    if (g_ipv4_test_netif.input(packet, &g_ipv4_test_netif) != ERR_OK) {
        (void)pbuf_free(packet);
        (void)pbuf_free(packet);
        probe_fail("tcpip_input");
    }
    if (maia_sem_wait(&g_ipv4_test_complete, LWIP_PROBE_WAIT_TICKS) != MAIA_OK)
        probe_fail("ipv4_udp_timeout");
    uint32_t ref_count = packet->ref;
    if (ref_count != 1U) record_error();
    (void)pbuf_free(packet);
    if (tcpip_callback_wait(cleanup_ipv4_test_netif, NULL) != ERR_OK)
        probe_fail("netif_cleanup_callback");
    return ref_count;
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

    uint32_t ipv4_pbuf_ref = exercise_ipv4_udp_input();
    uint32_t errors = __atomic_load_n(&g_errors, __ATOMIC_RELAXED);
    uint32_t callback_wait_seen =
        __atomic_load_n(&g_callback_wait_seen, __ATOMIC_ACQUIRE);
    uint32_t async_callbacks =
        __atomic_load_n(&g_async_callbacks, __ATOMIC_RELAXED);
    uint32_t ipv4_udp_received =
        __atomic_load_n(&g_ipv4_udp_received, __ATOMIC_RELAXED);
    uint32_t ipv4_payload_valid =
        __atomic_load_n(&g_ipv4_payload_valid, __ATOMIC_ACQUIRE);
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
    maia_console_puts(" ipv4_udp=");
    print_u32(ipv4_udp_received);
    maia_console_puts(" payload_ok=");
    print_u32(ipv4_payload_valid);
    maia_console_puts(" pbuf_ref=");
    print_u32(ipv4_pbuf_ref);
    maia_console_puts(" errors=");
    print_u32(errors);
    maia_console_puts("\n");

    if (errors == 0U && callback_wait_seen == 1U && async_callbacks == 2U &&
        ipv4_udp_received == 1U && ipv4_payload_valid == 1U &&
        ipv4_pbuf_ref == 1U) {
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
        maia_sem_init(&g_callback_complete, 0U, 1U) != MAIA_OK ||
        maia_sem_init(&g_ipv4_test_complete, 0U, 1U) != MAIA_OK)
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
