#include "lwip/apps/sntp.h"
#include "lwip/ip4.h"
#include "lwip/sys.h"
#include "lwip/tcpip.h"
#include "lwip/pbuf.h"
#include "lwip/ip4_addr.h"
#include "lwip/timeouts.h"
#include "lwip/udp.h"

#include <maia/arch/irq.h>
#include <maia/boards/tab5_network_time.h>
#include <maia/boards/tab5_wifi_netif.h>
#include <maia/console.h>
#include <maia/kernel.h>

#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if NO_SYS != 0 || LWIP_IPV4 != 1 || \
    LWIP_IPV6 != 0 || \
    LWIP_NETCONN != 0 || LWIP_SOCKET != 0 || LWIP_TCPIP_CORE_LOCKING != 0
#error "The host smoke test requires the isolated Maia lwIP configuration"
#endif
#ifndef LWIP_RAND
#error "The host smoke test must configure LWIP_RAND"
#endif

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(1); \
    } \
} while (0)

void maia_lwip_platform_assert(const char *message) {
    fprintf(stderr, "lwIP platform assertion: %s\n",
            message != NULL ? message : "(null)");
    exit(EXIT_FAILURE);
}

static uint64_t g_now_us = 1000000U;
static uint64_t g_ticks;
static uint32_t g_wait_timeout;
static uint32_t g_delay_ticks;
static uint32_t g_critical_depth;
static uint32_t g_random_calls;
static uint32_t g_random_state = UINT32_C(0x6d2b79f5);
static size_t g_allocations;
static maia_task_info_t g_tasks[MAIA_MAX_TASKS];
static maia_task_id_t g_next_task_id;
static maia_task_entry_fn g_created_entry;
static void *g_created_arg;
static void *g_created_stack;
static size_t g_created_stack_size;
static uint8_t g_created_priority;
static unsigned g_thread_runs;
static unsigned g_task_create_count;
static jmp_buf g_task_exit;
static uintptr_t g_tcpip_callback_values[4];
static size_t g_tcpip_callback_count;
static struct netif *g_expected_input_netif;
static unsigned g_tcpip_input_accept_count;
static unsigned g_tcpip_input_reject_count;
static struct netif g_ipv4_test_netif;
static struct udp_pcb *g_ipv4_test_udp;
static unsigned g_ipv4_udp_received;
static int g_ipv4_payload_valid;
static int g_drive_sntp;
static int g_sntp_reply_on_retry;
static unsigned g_sntp_requests;
static uint64_t g_sntp_first_send_us;
static struct pbuf *g_sntp_response;

#define IPV4_UDP_TEST_PORT 12345U
#define IPV4_UDP_TEST_SOURCE_PORT 40000U
#define IPV4_UDP_TEST_FRAME_BYTES 60U
#define IPV4_UDP_TEST_PAYLOAD_BYTES 4U
#define SNTP_PACKET_BYTES 48U
#define SNTP_UDP_OFFSET 20U
#define SNTP_PAYLOAD_OFFSET (SNTP_UDP_OFFSET + 8U)

int32_t host_sntp_sync(const char *server);

int maia_tab5_wifi_netif_resolve(const char *name, uint32_t *ipv4,
                                uint32_t timeout_ms) {
    (void)timeout_ms;
    ip4_addr_t address;
    if (!ip4addr_aton(name, &address)) return -1;
    *ipv4 = ip4_addr_get_u32(&address);
    return 0;
}

void maia_console_puts(const char *message) {
    fprintf(stderr, "Unexpected console output: %s\n", message);
    exit(EXIT_FAILURE);
}

static uint16_t ipv4_header_checksum(const uint8_t *header) {
    uint32_t sum = 0U;
    for (size_t i = 0U; i < 20U; i += 2U)
        sum += ((uint32_t)header[i] << 8U) | header[i + 1U];
    while ((sum >> 16U) != 0U) sum = (sum & 0xFFFFU) + (sum >> 16U);
    return (uint16_t)~sum;
}

static void build_ipv4_udp_frame(uint8_t frame[IPV4_UDP_TEST_FRAME_BYTES],
                                 const uint8_t destination_mac[6]) {
    static const uint8_t source_mac[6] = {0x02U, 0x00U, 0x00U, 0x00U, 0x00U, 0x02U};
    static const uint8_t payload[IPV4_UDP_TEST_PAYLOAD_BYTES] = {'M', 'A', 'I', 'A'};
    memset(frame, 0, IPV4_UDP_TEST_FRAME_BYTES);
    memcpy(frame, destination_mac, 6U);
    memcpy(frame + 6U, source_mac, 6U);
    frame[12] = 0x08U;
    frame[13] = 0x00U;
    frame[14] = 0x45U;
    frame[16] = 0x00U;
    frame[17] = 0x20U;
    frame[19] = 0x01U;
    frame[22] = 64U;
    frame[23] = 17U;
    frame[26] = 192U;
    frame[27] = 0U;
    frame[28] = 2U;
    frame[29] = 2U;
    frame[30] = 192U;
    frame[31] = 0U;
    frame[32] = 2U;
    frame[33] = 1U;
    uint16_t checksum = ipv4_header_checksum(frame + 14U);
    frame[24] = (uint8_t)(checksum >> 8U);
    frame[25] = (uint8_t)checksum;
    frame[34] = (uint8_t)(IPV4_UDP_TEST_SOURCE_PORT >> 8U);
    frame[35] = (uint8_t)IPV4_UDP_TEST_SOURCE_PORT;
    frame[36] = (uint8_t)(IPV4_UDP_TEST_PORT >> 8U);
    frame[37] = (uint8_t)IPV4_UDP_TEST_PORT;
    frame[38] = 0U;
    frame[39] = 12U;
    memcpy(frame + 42U, payload, sizeof(payload));
}

/* Deterministic host stand-in; never used by target builds. */
uint32_t maia_esp32p4_random(void) {
    ++g_random_calls;
    g_random_state ^= g_random_state << 13U;
    g_random_state ^= g_random_state >> 17U;
    g_random_state ^= g_random_state << 5U;
    return g_random_state;
}

uintptr_t maia_arch_irq_save(void) {
    uintptr_t previous = g_critical_depth;
    ++g_critical_depth;
    return previous;
}

void maia_arch_irq_restore(uintptr_t previous) {
    g_critical_depth = (uint32_t)previous;
}

maia_status_t maia_sem_init(maia_sem_t *sem, uint32_t initial_count,
                            uint32_t max_count) {
    if (sem == NULL || max_count == 0U || initial_count > max_count)
        return MAIA_ERR_INVALID;
    sem->count = initial_count;
    sem->max_count = max_count;
    sem->waiters = 0U;
    return MAIA_OK;
}

maia_status_t maia_sem_trywait(maia_sem_t *sem) {
    if (sem == NULL) return MAIA_ERR_INVALID;
    if (sem->count == 0U) return MAIA_ERR_EMPTY;
    --sem->count;
    return MAIA_OK;
}

maia_status_t maia_sem_wait(maia_sem_t *sem, uint32_t timeout_ticks) {
    g_wait_timeout = timeout_ticks;
    if (maia_sem_trywait(sem) == MAIA_OK) return MAIA_OK;
    if (g_drive_sntp) {
        if (timeout_ticks == MAIA_TASK_WAIT_FOREVER) {
            CHECK(tcpip_thread_poll_one() == 1);
            CHECK(maia_sem_trywait(sem) == MAIA_OK);
            return MAIA_OK;
        }
        uint64_t deadline = g_now_us + (uint64_t)timeout_ticks * 1000U;
        while (g_now_us < deadline) {
            uint64_t next = g_now_us + (uint64_t)sys_timeouts_sleeptime() * 1000U;
            if (next >= deadline) {
                g_now_us = deadline;
                break;
            }
            g_now_us = next;
            sys_check_timeouts();
            if (g_sntp_response != NULL) {
                struct pbuf *reply = g_sntp_response;
                g_sntp_response = NULL;
                CHECK(ip4_input(reply, &g_ipv4_test_netif) == ERR_OK);
            }
            if (maia_sem_trywait(sem) == MAIA_OK) return MAIA_OK;
        }
        return MAIA_ERR_TIMEOUT;
    }
    if (timeout_ticks != MAIA_TASK_WAIT_FOREVER)
        g_now_us += (uint64_t)timeout_ticks * 1000U;
    return MAIA_ERR_TIMEOUT;
}

maia_status_t maia_sem_post(maia_sem_t *sem) {
    if (sem == NULL) return MAIA_ERR_INVALID;
    if (sem->count >= sem->max_count) return MAIA_ERR_FULL;
    ++sem->count;
    return MAIA_OK;
}

maia_status_t maia_mutex_init(maia_mutex_t *mutex) {
    if (mutex == NULL) return MAIA_ERR_INVALID;
    memset(mutex, 0, sizeof(*mutex));
    mutex->owner_task_id = -1;
    return MAIA_OK;
}

maia_status_t maia_mutex_trylock(maia_mutex_t *mutex, int32_t task_id) {
    if (mutex == NULL || task_id < 0) return MAIA_ERR_INVALID;
    if (mutex->locked != 0U) return MAIA_ERR_BUSY;
    mutex->locked = 1U;
    mutex->owner_task_id = task_id;
    return MAIA_OK;
}

maia_status_t maia_mutex_lock(maia_mutex_t *mutex, uint32_t timeout_ticks) {
    (void)timeout_ticks;
    return maia_mutex_trylock(mutex, maia_task_current_id());
}

maia_status_t maia_mutex_unlock(maia_mutex_t *mutex, int32_t task_id) {
    if (mutex == NULL || mutex->owner_task_id != task_id) return MAIA_ERR_PERM;
    mutex->locked = 0U;
    mutex->owner_task_id = -1;
    return MAIA_OK;
}

maia_status_t maia_queue_init(maia_queue_t *queue, void *storage,
                              size_t item_size, size_t capacity) {
    if (queue == NULL || storage == NULL || item_size == 0U || capacity == 0U)
        return MAIA_ERR_INVALID;
    queue->buffer = storage;
    queue->item_size = item_size;
    queue->capacity = capacity;
    queue->head = 0U;
    queue->tail = 0U;
    queue->count = 0U;
    queue->send_waiters = 0U;
    queue->recv_waiters = 0U;
    return MAIA_OK;
}

maia_status_t maia_queue_send(maia_queue_t *queue, const void *item) {
    if (queue == NULL || item == NULL) return MAIA_ERR_INVALID;
    if (queue->count == queue->capacity) return MAIA_ERR_FULL;
    memcpy(queue->buffer + queue->tail * queue->item_size, item, queue->item_size);
    queue->tail = (queue->tail + 1U) % queue->capacity;
    ++queue->count;
    return MAIA_OK;
}

maia_status_t maia_queue_send_wait(maia_queue_t *queue, const void *item,
                                   uint32_t timeout_ticks) {
    (void)timeout_ticks;
    return maia_queue_send(queue, item);
}

maia_status_t maia_queue_recv(maia_queue_t *queue, void *item) {
    if (queue == NULL || item == NULL) return MAIA_ERR_INVALID;
    if (queue->count == 0U) return MAIA_ERR_EMPTY;
    memcpy(item, queue->buffer + queue->head * queue->item_size, queue->item_size);
    queue->head = (queue->head + 1U) % queue->capacity;
    --queue->count;
    return MAIA_OK;
}

maia_status_t maia_queue_recv_wait(maia_queue_t *queue, void *item,
                                   uint32_t timeout_ticks) {
    g_wait_timeout = timeout_ticks;
    maia_status_t status = maia_queue_recv(queue, item);
    if (status == MAIA_OK || timeout_ticks == MAIA_TASK_WAIT_FOREVER)
        return status;
    g_now_us += (uint64_t)timeout_ticks * 1000U;
    return MAIA_ERR_TIMEOUT;
}

size_t maia_queue_count(const maia_queue_t *queue) {
    return queue == NULL ? 0U : queue->count;
}

void *maia_mem_alloc_aligned(size_t size, size_t alignment) {
    (void)alignment;
    void *result = malloc(size);
    if (result != NULL) ++g_allocations;
    return result;
}

maia_status_t maia_mem_free(void *ptr) {
    free(ptr);
    return MAIA_OK;
}

maia_task_id_t maia_task_current_id(void) {
    return 1;
}

maia_status_t maia_task_create(const char *name, maia_task_entry_fn entry,
                               void *arg, uint8_t priority, void *stack,
                               size_t stack_size, maia_task_id_t *out_id) {
    if (g_critical_depth != 0U) return MAIA_ERR_PERM;
    maia_task_id_t id = g_next_task_id++;
    if (id < 0 || (uint32_t)id >= MAIA_MAX_TASKS) return MAIA_ERR_NOMEM;
    maia_task_info_t *info = &g_tasks[id];
    memset(info, 0, sizeof(*info));
    info->id = id;
    info->state = MAIA_TASK_READY;
    info->priority = priority;
    info->stack_size = stack_size;
    if (name != NULL) {
        size_t length = strlen(name);
        if (length >= sizeof(info->name)) length = sizeof(info->name) - 1U;
        memcpy(info->name, name, length);
    }
    g_created_entry = entry;
    g_created_arg = arg;
    g_created_stack = stack;
    g_created_stack_size = stack_size;
    g_created_priority = priority;
    ++g_task_create_count;
    *out_id = id;
    return MAIA_OK;
}

maia_status_t maia_task_get_info(uint32_t index, maia_task_info_t *out_info) {
    if (index >= MAIA_MAX_TASKS || out_info == NULL) return MAIA_ERR_INVALID;
    if (g_tasks[index].state == MAIA_TASK_UNUSED) return MAIA_ERR_EMPTY;
    *out_info = g_tasks[index];
    return MAIA_OK;
}

void maia_task_exit_current(void) {
    longjmp(g_task_exit, 1);
}

void maia_task_delay_ticks(uint32_t ticks) {
    g_delay_ticks = ticks;
}

uint64_t maia_tick_get(void) {
    return g_ticks;
}

uint64_t maia_time_us(void) {
    return g_now_us;
}

static void run_thread(void *arg) {
    CHECK(arg == (void *)(uintptr_t)0x1234U);
    ++g_thread_runs;
}

static void record_tcpip_callback(void *arg) {
    CHECK(g_tcpip_callback_count <
          sizeof(g_tcpip_callback_values) / sizeof(g_tcpip_callback_values[0]));
    g_tcpip_callback_values[g_tcpip_callback_count++] = (uintptr_t)arg;
}

static void record_static_tcpip_callback(void *arg) {
    record_tcpip_callback(arg);
}

static err_t accept_tcpip_packet(struct pbuf *packet, struct netif *netif) {
    CHECK(packet != NULL);
    CHECK(netif == g_expected_input_netif);
    CHECK(packet->tot_len == 4U);
    ++g_tcpip_input_accept_count;
    (void)pbuf_free(packet);
    return ERR_OK;
}

static err_t reject_tcpip_packet(struct pbuf *packet, struct netif *netif) {
    CHECK(packet != NULL);
    CHECK(netif == g_expected_input_netif);
    CHECK(packet->tot_len == 4U);
    ++g_tcpip_input_reject_count;
    return ERR_IF;
}

static err_t discard_test_netif_output(struct netif *netif, struct pbuf *packet);

static err_t init_ipv4_test_netif(struct netif *netif) {
    static const uint8_t mac[6] = {0x02U, 0x00U, 0x00U, 0x00U, 0x00U, 0x01U};
    netif->name[0] = 'm';
    netif->name[1] = 't';
    netif->mtu = 1500U;
    netif->hwaddr_len = 6U;
    memcpy(netif->hwaddr, mac, sizeof(mac));
    netif->linkoutput = discard_test_netif_output;
    netif->flags = NETIF_FLAG_BROADCAST | NETIF_FLAG_ETHARP | NETIF_FLAG_ETHERNET;
    return ERR_OK;
}

static err_t discard_test_netif_output(struct netif *netif, struct pbuf *packet) {
    (void)netif;
    (void)packet;
    return ERR_OK;
}

static void receive_ipv4_udp_test(void *arg, struct udp_pcb *pcb,
                                  struct pbuf *packet, const ip_addr_t *source,
                                  u16_t source_port) {
    static const uint8_t expected[IPV4_UDP_TEST_PAYLOAD_BYTES] = {'M', 'A', 'I', 'A'};
    uint8_t actual[IPV4_UDP_TEST_PAYLOAD_BYTES];
    (void)arg;
    CHECK(pcb == g_ipv4_test_udp);
    CHECK(source != NULL);
    g_ipv4_payload_valid =
        packet != NULL && packet->tot_len == sizeof(expected) &&
        source_port == IPV4_UDP_TEST_SOURCE_PORT &&
        pbuf_copy_partial(packet, actual, sizeof(actual), 0U) == sizeof(actual) &&
        memcmp(actual, expected, sizeof(expected)) == 0;
    if (packet != NULL) (void)pbuf_free(packet);
    ++g_ipv4_udp_received;
}

static void setup_ipv4_test_netif(void *arg) {
    ip4_addr_t address;
    ip4_addr_t netmask;
    ip4_addr_t gateway;
    (void)arg;
    IP4_ADDR(&address, 192U, 0U, 2U, 1U);
    IP4_ADDR(&netmask, 255U, 255U, 255U, 0U);
    IP4_ADDR(&gateway, 192U, 0U, 2U, 254U);
    CHECK(netif_add(&g_ipv4_test_netif, &address, &netmask, &gateway, NULL,
                    init_ipv4_test_netif, tcpip_input) == &g_ipv4_test_netif);
    netif_set_default(&g_ipv4_test_netif);
    netif_set_up(&g_ipv4_test_netif);
    netif_set_link_up(&g_ipv4_test_netif);
    g_ipv4_test_udp = udp_new();
    CHECK(g_ipv4_test_udp != NULL);
    CHECK(udp_bind(g_ipv4_test_udp, IP_ADDR_ANY, IPV4_UDP_TEST_PORT) == ERR_OK);
    udp_recv(g_ipv4_test_udp, receive_ipv4_udp_test, NULL);
}

static void cleanup_ipv4_test_netif(void *arg) {
    (void)arg;
    udp_remove(g_ipv4_test_udp);
    g_ipv4_test_udp = NULL;
    netif_remove(&g_ipv4_test_netif);
}

static void test_tcpip_ethernet_ipv4_input(void) {
    uint8_t frame[IPV4_UDP_TEST_FRAME_BYTES];
    struct pbuf *packet;
    CHECK(tcpip_callback(setup_ipv4_test_netif, NULL) == ERR_OK);
    CHECK(tcpip_thread_poll_one() == 1);
    build_ipv4_udp_frame(frame, g_ipv4_test_netif.hwaddr);
    packet = pbuf_alloc(PBUF_RAW, sizeof(frame), PBUF_RAM);
    CHECK(packet != NULL);
    CHECK(pbuf_take(packet, frame, sizeof(frame)) == ERR_OK);
    pbuf_ref(packet);
    CHECK(g_ipv4_test_netif.input(packet, &g_ipv4_test_netif) == ERR_OK);
    CHECK(tcpip_thread_poll_one() == 1);
    CHECK(g_ipv4_udp_received == 1U);
    CHECK(g_ipv4_payload_valid != 0);
    CHECK(packet->ref == 1U);
    CHECK(pbuf_free(packet) == 1U);
    CHECK(tcpip_callback(cleanup_ipv4_test_netif, NULL) == ERR_OK);
    CHECK(tcpip_thread_poll_one() == 1);
}

static err_t capture_sntp_request(struct netif *netif, struct pbuf *packet,
                                  const ip4_addr_t *destination) {
    uint8_t reply[SNTP_PAYLOAD_OFFSET + SNTP_PACKET_BYTES];
    static const uint8_t ntp_time[8] = {
        0xed, 0x72, 0xea, 0x00, 0x00, 0x00, 0x00, 0x00,
    }; /* 2026-03-29 00:00:00 UTC */
    CHECK(netif == &g_ipv4_test_netif);
    CHECK(ip4_addr4(destination) == 2U);
    CHECK(packet->tot_len == sizeof(reply));
    CHECK(pbuf_copy_partial(packet, reply, sizeof(reply), 0U) == sizeof(reply));
    CHECK(reply[SNTP_UDP_OFFSET + 2U] == 0U && reply[SNTP_UDP_OFFSET + 3U] == 123U);
    if (++g_sntp_requests == 1U) {
        g_sntp_first_send_us = g_now_us;
        return ERR_OK;
    }
    CHECK(g_sntp_requests == 2U);
    CHECK(g_now_us - g_sntp_first_send_us >= 30000000U);
    if (!g_sntp_reply_on_retry) return ERR_OK;

    memcpy(reply + 12U, reply + 16U, 4U);
    reply[19] = 1U;
    reply[10] = reply[11] = 0U;
    uint16_t checksum = ipv4_header_checksum(reply);
    reply[10] = (uint8_t)(checksum >> 8U);
    reply[11] = (uint8_t)checksum;
    reply[SNTP_UDP_OFFSET + 2U] = reply[SNTP_UDP_OFFSET];
    reply[SNTP_UDP_OFFSET + 3U] = reply[SNTP_UDP_OFFSET + 1U];
    reply[SNTP_UDP_OFFSET] = 0U;
    reply[SNTP_UDP_OFFSET + 1U] = 123U;
    reply[SNTP_UDP_OFFSET + 6U] = reply[SNTP_UDP_OFFSET + 7U] = 0U;
    uint8_t *message = reply + SNTP_PAYLOAD_OFFSET;
    message[0] = 0x24U;
    message[1] = 2U;
    memcpy(message + 24U, message + 40U, 8U);
    memcpy(message + 32U, ntp_time, sizeof(ntp_time));
    memcpy(message + 40U, ntp_time, sizeof(ntp_time));
    g_sntp_response = pbuf_alloc(PBUF_RAW, sizeof(reply), PBUF_RAM);
    CHECK(g_sntp_response != NULL);
    CHECK(pbuf_take(g_sntp_response, reply, sizeof(reply)) == ERR_OK);
    return ERR_OK;
}

static void test_sntp_receive_retry(void) {
    uint64_t seconds;
    setup_ipv4_test_netif(NULL);
    g_ipv4_test_netif.output = capture_sntp_request;
    CHECK(maia_tab5_network_time_init() == 0);
    g_drive_sntp = 1;

    CHECK(host_sntp_sync("192.0.2.2") == -2);
    CHECK(g_sntp_requests == 2U);
    CHECK(g_now_us - g_sntp_first_send_us < 45000000U);
    CHECK(!sntp_enabled());
    CHECK(maia_tab5_network_time_get_unix_seconds(&seconds) != 0);

    g_sntp_requests = 0U;
    g_sntp_reply_on_retry = 1;
    CHECK(host_sntp_sync("192.0.2.2") == 0);
    CHECK(g_sntp_requests == 2U);
    CHECK(!sntp_enabled());
    CHECK(maia_tab5_network_time_get_unix_seconds(&seconds) == 0);
    CHECK(seconds == UINT64_C(1774742400));

    g_drive_sntp = 0;
    cleanup_ipv4_test_netif(NULL);
}

static void test_tcpip_core_sys_arch(void) {
    unsigned tasks_before = g_task_create_count;
    uint32_t random_calls_before = g_random_calls;
    tcpip_init(NULL, NULL);
    CHECK(g_task_create_count == tasks_before + 1U);
    CHECK(g_random_calls > random_calls_before);
    CHECK(g_created_entry != NULL);
    CHECK(g_created_stack != NULL);
    /* Below HIGH, NORMAL application tasks starve tcpip (UQ-026b). */
    CHECK(g_created_priority == MAIA_PRIO_HIGH);

    CHECK(tcpip_callback(record_tcpip_callback,
                        (void *)(uintptr_t)0x1234U) == ERR_OK);
    CHECK(tcpip_try_callback(record_tcpip_callback,
                             (void *)(uintptr_t)0x5678U) == ERR_OK);
    CHECK(tcpip_thread_poll_one() == 1);
    CHECK(tcpip_thread_poll_one() == 1);
    CHECK(tcpip_thread_poll_one() == 0);
    CHECK(g_tcpip_callback_count == 2U);
    CHECK(g_tcpip_callback_values[0] == (uintptr_t)0x1234U);
    CHECK(g_tcpip_callback_values[1] == (uintptr_t)0x5678U);

    struct netif test_netif;
    memset(&test_netif, 0, sizeof(test_netif));
    g_expected_input_netif = &test_netif;
    const uint8_t payload[4] = {0x45U, 0x00U, 0x00U, 0x04U};

    struct pbuf *accepted = pbuf_alloc(PBUF_RAW, sizeof(payload), PBUF_RAM);
    CHECK(accepted != NULL);
    CHECK(pbuf_take(accepted, payload, sizeof(payload)) == ERR_OK);
    pbuf_ref(accepted);
    CHECK(tcpip_inpkt(accepted, &test_netif, accept_tcpip_packet) == ERR_OK);
    CHECK(tcpip_thread_poll_one() == 1);
    CHECK(g_tcpip_input_accept_count == 1U);
    CHECK(accepted->ref == 1U);
    CHECK(pbuf_free(accepted) == 1U);

    struct pbuf *rejected = pbuf_alloc(PBUF_RAW, sizeof(payload), PBUF_RAM);
    CHECK(rejected != NULL);
    CHECK(pbuf_take(rejected, payload, sizeof(payload)) == ERR_OK);
    pbuf_ref(rejected);
    CHECK(tcpip_inpkt(rejected, &test_netif, reject_tcpip_packet) == ERR_OK);
    CHECK(tcpip_thread_poll_one() == 1);
    CHECK(g_tcpip_input_reject_count == 1U);
    CHECK(rejected->ref == 1U);
    CHECK(pbuf_free(rejected) == 1U);

    struct tcpip_callback_msg *static_message =
        tcpip_callbackmsg_new(record_static_tcpip_callback,
                              (void *)(uintptr_t)0x9abcU);
    CHECK(static_message != NULL);
    CHECK(tcpip_callbackmsg_trycallback(static_message) == ERR_OK);
    CHECK(tcpip_thread_poll_one() == 1);
    CHECK(g_tcpip_callback_count == 3U);
    CHECK(g_tcpip_callback_values[2] == (uintptr_t)0x9abcU);
    tcpip_callbackmsg_delete(static_message);

    test_tcpip_ethernet_ipv4_input();
}

int main(void) {
    CHECK(g_critical_depth == 0U);
    sys_prot_t outer = sys_arch_protect();
    sys_prot_t inner = sys_arch_protect();
    CHECK(g_critical_depth == 2U);
    sys_arch_unprotect(inner);
    CHECK(g_critical_depth == 1U);
    sys_arch_unprotect(outer);
    CHECK(g_critical_depth == 0U);

    sys_sem_t sem = {0};
    CHECK(sys_sem_new(&sem, 1U) == ERR_OK);
    CHECK(sys_arch_sem_wait(&sem, 8U) == 0U);
    CHECK(g_wait_timeout == 8U);
    sys_sem_signal(&sem);
    sys_sem_signal(&sem);
    CHECK(sys_arch_sem_wait(&sem, 0U) == 0U);
    CHECK(g_wait_timeout == MAIA_TASK_WAIT_FOREVER);
    CHECK(sys_arch_sem_wait(&sem, 3U) == SYS_ARCH_TIMEOUT);
    CHECK(g_wait_timeout == 3U);
    sys_sem_free(&sem);
    CHECK(!sys_sem_valid(&sem));

    sys_mutex_t mutex = {0};
    CHECK(sys_mutex_new(&mutex) == ERR_OK);
    sys_mutex_lock(&mutex);
    CHECK(mutex.native.locked == 1U);
    sys_mutex_unlock(&mutex);
    CHECK(mutex.native.locked == 0U);
    sys_mutex_free(&mutex);

    sys_mbox_t mbox = {0};
    CHECK(sys_mbox_new(&mbox, 2) == ERR_OK);
    void *first = (void *)(uintptr_t)0x10U;
    void *second = (void *)(uintptr_t)0x20U;
    void *received = NULL;
    CHECK(sys_mbox_trypost(&mbox, first) == ERR_OK);
    CHECK(sys_mbox_trypost_fromisr(&mbox, second) == ERR_OK);
    CHECK(sys_mbox_trypost(&mbox, NULL) == ERR_MEM);
    CHECK(sys_arch_mbox_tryfetch(&mbox, &received) == 0U);
    CHECK(received == first);
    CHECK(sys_arch_mbox_fetch(&mbox, &received, 5U) == 0U);
    CHECK(received == second);
    CHECK(sys_arch_mbox_tryfetch(&mbox, &received) == SYS_MBOX_EMPTY);
    CHECK(sys_arch_mbox_fetch(&mbox, &received, 2U) == SYS_ARCH_TIMEOUT);
    CHECK(g_wait_timeout == 2U);
    CHECK(sys_mbox_trypost(&mbox, NULL) == ERR_OK);
    CHECK(sys_arch_mbox_fetch(&mbox, &received, UINT32_MAX) == 0U);
    CHECK(g_wait_timeout == MAIA_TASK_WAIT_FOREVER - 1U);
    CHECK(received == NULL);
    sys_mbox_free(&mbox);
    CHECK(!sys_mbox_valid(&mbox));

    g_ticks = 42U;
    CHECK(sys_now() == (u32_t)(g_now_us / 1000U));
    CHECK(sys_jiffies() == 42U);
    sys_msleep(7U);
    CHECK(g_delay_ticks == 7U);

    sys_thread_t thread = sys_thread_new("lwip_tcpip", run_thread,
                                          (void *)(uintptr_t)0x1234U, 512, 5);
    CHECK(thread == 0);
    CHECK(g_created_entry != NULL && g_created_arg != NULL);
    CHECK(g_created_stack != NULL);
    CHECK(g_created_stack_size == 1024U);
    CHECK(g_created_priority == MAIA_PRIO_HIGH);
    size_t allocations = g_allocations;
    if (setjmp(g_task_exit) == 0) g_created_entry(g_created_arg);
    CHECK(g_thread_runs == 1U);
    g_tasks[thread].state = MAIA_TASK_EXITED;
    thread = sys_thread_new("lwip_tcpip", run_thread,
                            (void *)(uintptr_t)0x1234U, 512, 5);
    CHECK(thread == 1);
    CHECK(g_allocations == allocations);

    test_tcpip_core_sys_arch();
    test_sntp_receive_retry();

    puts("lwip_sys_arch_test: PASS");
    return 0;
}
