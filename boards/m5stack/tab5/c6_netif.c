/* lwIP STA netif over the Tab5 ESP32-C6 esp_hosted link.
 *
 * Frame flow follows esp_hosted's host netif: STA Ethernet frames are sent as
 * if_type ESP_STA_IF (1), if_num 0, packet type 0, and received frames are
 * routed by the C6 link into its STA frame queue. lwIP runs with
 * LWIP_TCPIP_CORE_LOCKING=0, so every netif/DHCP call is marshalled into the
 * tcpip thread with tcpip_callback(). */

#include <maia/boards/tab5_wifi_netif.h>
#include <maia/boards/tab5_network_time.h>

#include <maia/boards/tab5_c6_link.h>
#include <maia/boards/tab5_wifi_rpc.h>
#include <maia/console.h>
#include <maia/kernel.h>

#include "c6_netif_input.h"

#include "lwip/dhcp.h"
#include "lwip/dns.h"
#include "lwip/etharp.h"
#include "lwip/icmp.h"
#include "lwip/inet_chksum.h"
#include "lwip/ip.h"
#include "lwip/ip4_addr.h"
#include "lwip/netif.h"
#include "lwip/pbuf.h"
#include "lwip/raw.h"
#include "lwip/sockets.h"
#include "lwip/sys.h"
#include "lwip/tcpip.h"
#include "lwip/prot/icmp.h"
#include "lwip/prot/ip.h"
#include "netif/ethernet.h"

#include <stdio.h>
#include <errno.h>
#include <string.h>

#define NETIF_TASK_STACK_BYTES 8192U
#define NETIF_RX_WAIT_TICKS 100U
#define NETIF_IDLE_DELAY_TICKS 100U
#define NETIF_TX_TIMEOUT_TICKS 100U
#define NETIF_ESP_STA_IF 1U
#define NETIF_DNS_NAME_MAX 255U
#define NETIF_PING_DATA_BYTES 8U
#define NETIF_PING_ID 0x4D41U

static struct netif g_netif;
static uint8_t *g_tx_frame;
static uint8_t g_mac[ETH_HWADDR_LEN];
static sys_sem_t g_done;
static uint8_t g_started;
static uint8_t g_netif_added;
static uint8_t g_link_up;
static volatile uint8_t g_tcpip_ready;

/* One DNS query at a time; g_dns.active is only touched in the tcpip thread. */
static struct {
    maia_mutex_t lock;
    sys_sem_t done;
    uint8_t ready;
    uint8_t active;
    int result;
    uint32_t address;
    char name[NETIF_DNS_NAME_MAX + 1U];
} g_dns;

struct ping_request {
    uint32_t destination;
    uint32_t timeout_ms;
    uint32_t round_trip_us;
    uint16_t sequence;
    uint64_t started_us;
    int result;
};

static struct raw_pcb *g_ping_pcb;
static struct ping_request *g_ping_active;
static maia_mutex_t g_ping_lock;
static sys_sem_t g_ping_reply;
static sys_sem_t g_ping_control;
static uint16_t g_ping_sequence;
static uint8_t g_ping_ready;

/* Written by the tcpip/netif task, read by any shell task. */
static uint32_t g_ipv4;
static uint32_t g_netmask;
static uint32_t g_gateway;
static uint32_t g_dns_server;
static uint32_t g_rx_frames;
static uint32_t g_rx_errors;
static uint32_t g_tx_frames;
static uint32_t g_tx_errors;

static void counter_add(uint32_t *counter) {
    (void)__atomic_fetch_add(counter, 1U, __ATOMIC_RELAXED);
}

static uint32_t load_u32(const uint32_t *value) {
    return __atomic_load_n(value, __ATOMIC_RELAXED);
}

static void store_u32(uint32_t *value, uint32_t next) {
    __atomic_store_n(value, next, __ATOMIC_RELAXED);
}

static void format_ipv4(char out[16], uint32_t network_order) {
    ip4_addr_t address;
    ip4_addr_set_u32(&address, network_order);
    (void)ip4addr_ntoa_r(&address, out, 16);
}

static void status_callback(struct netif *netif) {
    uint32_t address = ip4_addr_get_u32(netif_ip4_addr(netif));
    store_u32(&g_netmask, ip4_addr_get_u32(netif_ip4_netmask(netif)));
    store_u32(&g_gateway, ip4_addr_get_u32(netif_ip4_gw(netif)));
    store_u32(&g_dns_server, ip4_addr_get_u32(dns_getserver(0U)));
    store_u32(&g_ipv4, address);
    char ip[16];
    char line[64];
    format_ipv4(ip, address);
    (void)snprintf(line, sizeof(line), "[NET] STA IPv4 %s\n",
                   address != 0U ? ip : "cleared");
    maia_console_puts(line);
}

static err_t link_output(struct netif *netif, struct pbuf *packet) {
    (void)netif;
    if (packet->tot_len > MAIA_TAB5_C6_MAX_PAYLOAD_BYTES) {
        counter_add(&g_tx_errors);
        return ERR_BUF;
    }
    /* linkoutput only runs in the tcpip thread, so one TX buffer suffices. */
    u16_t length = pbuf_copy_partial(packet, g_tx_frame, packet->tot_len, 0U);
    if (length != packet->tot_len ||
        maia_tab5_c6_send(NETIF_ESP_STA_IF, 0U, 0U, 0U, 0U, g_tx_frame,
                          length, NETIF_TX_TIMEOUT_TICKS) != MAIA_TAB5_C6_OK) {
        counter_add(&g_tx_errors);
        return ERR_IF;
    }
    counter_add(&g_tx_frames);
    return ERR_OK;
}

static err_t netif_init_callback(struct netif *netif) {
    netif->name[0] = 's';
    netif->name[1] = 't';
    netif->hwaddr_len = ETH_HWADDR_LEN;
    memcpy(netif->hwaddr, g_mac, ETH_HWADDR_LEN);
    netif->mtu = 1500U;
    netif->flags = NETIF_FLAG_BROADCAST | NETIF_FLAG_ETHARP |
                   NETIF_FLAG_ETHERNET;
    netif->output = etharp_output;
    netif->linkoutput = link_output;
    return ERR_OK;
}

static void tcpip_ready(void *arg) {
    (void)arg;
    sys_sem_signal(&g_done);
}

static void add_netif_in_tcpip(void *arg) {
    int *result = (int *)arg;
    *result = netif_add(&g_netif, IP4_ADDR_ANY4, IP4_ADDR_ANY4, IP4_ADDR_ANY4,
                        NULL, netif_init_callback, tcpip_input) != NULL ? 0 : -1;
    if (*result == 0) {
        netif_set_status_callback(&g_netif, status_callback);
        netif_set_default(&g_netif);
    }
    sys_sem_signal(&g_done);
}

static void link_up_in_tcpip(void *arg) {
    int *result = (int *)arg;
    netif_set_up(&g_netif);
    netif_set_link_up(&g_netif);
    *result = dhcp_start(&g_netif) == ERR_OK ? 0 : -1;
    sys_sem_signal(&g_done);
}

static void link_down_in_tcpip(void *arg) {
    (void)arg;
    dhcp_release_and_stop(&g_netif);
    netif_set_link_down(&g_netif);
    netif_set_down(&g_netif);
    sys_sem_signal(&g_done);
}

static int run_in_tcpip(tcpip_callback_fn function, void *arg) {
    if (tcpip_callback(function, arg) != ERR_OK) return -1;
    (void)sys_arch_sem_wait(&g_done, 0U);
    return 0;
}

static void ensure_netif(void) {
    if (g_netif_added) return;
    if (host_wifi_get_sta_mac(g_mac) != 0) {
        maia_console_puts("[NET] STA MAC unavailable; netif not added\n");
        return;
    }
    int result = -1;
    if (run_in_tcpip(add_netif_in_tcpip, &result) != 0 || result != 0) {
        maia_console_puts("[NET] STA netif add failed\n");
        return;
    }
    g_netif_added = 1U;
    maia_console_puts("[NET] STA netif added\n");
}

static void update_link(int associated) {
    if (!g_netif_added || (associated != 0) == (g_link_up != 0U)) return;
    if (associated) {
        int result = -1;
        if (run_in_tcpip(link_up_in_tcpip, &result) != 0 || result != 0) {
            maia_console_puts("[NET] DHCP start failed\n");
            return;
        }
        g_link_up = 1U;
        maia_console_puts("[NET] STA link up; DHCP started\n");
    } else {
        if (run_in_tcpip(link_down_in_tcpip, NULL) != 0) return;
        g_link_up = 0U;
        maia_console_puts("[NET] STA link down; DHCP stopped\n");
    }
}

static void netif_task(void *arg) {
    (void)arg;
    if (sys_sem_new(&g_done, 0U) != ERR_OK) {
        maia_console_puts("[NET] semaphore allocation failed\n");
        maia_task_exit_current();
    }
    tcpip_init(tcpip_ready, NULL);
    (void)sys_arch_sem_wait(&g_done, 0U);
    g_tcpip_ready = 1U;
    maia_console_puts("[NET] lwIP tcpip thread ready\n");

    for (;;) {
        int associated = maia_tab5_wifi_rpc_is_associated();
        if (associated) ensure_netif();
        update_link(associated);
        if (!g_netif_added) {
            maia_task_delay_ticks(NETIF_IDLE_DELAY_TICKS);
            continue;
        }
        err_t result = maia_tab5_c6_lwip_input_one(&g_netif,
                                                   NETIF_RX_WAIT_TICKS);
        if (result == ERR_OK) {
            counter_add(&g_rx_frames);
        } else if (result != ERR_TIMEOUT && result != ERR_WOULDBLOCK) {
            counter_add(&g_rx_errors);
            if (result == ERR_IF) maia_task_delay_ticks(NETIF_IDLE_DELAY_TICKS);
        }
    }
}

static int netif_describe(char *buffer, size_t max_length) {
    char ip[16];
    char mask[16];
    char gateway[16];
    char dns[16];
    uint32_t address = load_u32(&g_ipv4);
    format_ipv4(ip, address);
    format_ipv4(mask, load_u32(&g_netmask));
    format_ipv4(gateway, load_u32(&g_gateway));
    format_ipv4(dns, load_u32(&g_dns_server));
    const char *state = address != 0U ? "DHCP bound" :
                        g_link_up ? "DHCP in progress" : "link down";
    if (address != 0U)
        return snprintf(buffer, max_length,
                        "IPv4 %s mask %s gw %s dns %s (%s); frames rx %lu err %lu tx %lu err %lu",
                        ip, mask, gateway, dns, state,
                        (unsigned long)load_u32(&g_rx_frames),
                        (unsigned long)load_u32(&g_rx_errors),
                        (unsigned long)load_u32(&g_tx_frames),
                        (unsigned long)load_u32(&g_tx_errors));
    return snprintf(buffer, max_length,
                    "IPv4 unavailable (%s); frames rx %lu err %lu tx %lu err %lu",
                    state,
                    (unsigned long)load_u32(&g_rx_frames),
                    (unsigned long)load_u32(&g_rx_errors),
                    (unsigned long)load_u32(&g_tx_frames),
                    (unsigned long)load_u32(&g_tx_errors));
}

int maia_tab5_wifi_netif_describe(char *buffer, size_t max_length) {
    if (buffer == NULL || max_length == 0U) return -1;
    return netif_describe(buffer, max_length);
}

static void dns_complete(int result, const ip_addr_t *address) {
    g_dns.active = 0U;
    g_dns.result = result;
    g_dns.address = address != NULL ? ip4_addr_get_u32(address) : 0U;
    sys_sem_signal(&g_dns.done);
}

static void dns_found(const char *name, const ip_addr_t *address, void *arg) {
    (void)arg;
    /* A late answer for a cancelled query must not complete a newer one. */
    if (g_dns.active && name != NULL && strcmp(name, g_dns.name) == 0)
        dns_complete(address != NULL ? 0 : -2, address);
}

static void dns_start_in_tcpip(void *arg) {
    (void)arg;
    ip_addr_t address;
    g_dns.active = 1U;
    err_t result = dns_gethostbyname(g_dns.name, &address, dns_found, NULL);
    if (result == ERR_OK) dns_complete(0, &address);
    else if (result != ERR_INPROGRESS) dns_complete(-2, NULL);
}

static void dns_cancel_in_tcpip(void *arg) {
    (void)arg;
    /* If the answer already arrived, its signal is pending and is consumed. */
    if (g_dns.active) dns_complete(-3, NULL);
}

int maia_tab5_wifi_netif_resolve(const char *name, uint32_t *ipv4,
                                 uint32_t timeout_ms) {
    if (name == NULL || ipv4 == NULL || timeout_ms == 0U ||
        !g_dns.ready || !g_tcpip_ready)
        return -1;
    size_t length = strlen(name);
    if (length == 0U || length > NETIF_DNS_NAME_MAX) return -1;
    if (maia_mutex_lock(&g_dns.lock, MAIA_TASK_WAIT_FOREVER) != MAIA_OK)
        return -1;
    memcpy(g_dns.name, name, length + 1U);
    int result = -1;
    if (tcpip_callback(dns_start_in_tcpip, NULL) == ERR_OK) {
        if (sys_arch_sem_wait(&g_dns.done, timeout_ms) == SYS_ARCH_TIMEOUT) {
            while (tcpip_callback(dns_cancel_in_tcpip, NULL) != ERR_OK)
                maia_task_delay_ticks(1U);
            (void)sys_arch_sem_wait(&g_dns.done, 0U);
        }
        result = g_dns.result;
        if (result == 0) *ipv4 = g_dns.address;
    }
    (void)maia_mutex_unlock(&g_dns.lock, maia_task_current_id());
    return result;
}

static u8_t ping_receive(void *arg, struct raw_pcb *pcb, struct pbuf *packet,
                         const ip_addr_t *source) {
    (void)arg;
    (void)pcb;
    struct ping_request *request = g_ping_active;
    if (request == NULL || source == NULL || !IP_IS_V4(source) ||
        ip4_addr_get_u32(ip_2_ip4(source)) != request->destination)
        return 0U;

    uint16_t header_length = ip_current_header_tot_len();
    struct icmp_echo_hdr header;
    uint8_t echo_packet[sizeof(header) + NETIF_PING_DATA_BYTES];
    if (packet->tot_len != (u16_t)(header_length + sizeof(echo_packet)) ||
        pbuf_copy_partial(packet, echo_packet, sizeof(echo_packet),
                          header_length) != sizeof(echo_packet))
        return 0U;
    memcpy(&header, echo_packet, sizeof(header));
    if (header.type != ICMP_ER || header.code != 0U ||
        header.id != lwip_htons(NETIF_PING_ID) ||
        header.seqno != lwip_htons(request->sequence) ||
        inet_chksum(echo_packet, sizeof(echo_packet)) != 0U)
        return 0U;

    uint64_t elapsed_us = maia_time_us() - request->started_us;
    if (elapsed_us <= (uint64_t)request->timeout_ms * 1000U) {
        request->round_trip_us = (uint32_t)elapsed_us;
        request->result = 0;
        sys_sem_signal(&g_ping_reply);
    }
    pbuf_free(packet);
    return 1U;
}

static void ping_start_in_tcpip(void *arg) {
    struct ping_request *request = (struct ping_request *)arg;
    request->result = -2;
    if (g_ping_pcb == NULL) {
        g_ping_pcb = raw_new(IP_PROTO_ICMP);
        if (g_ping_pcb != NULL) raw_recv(g_ping_pcb, ping_receive, NULL);
    }
    if (g_ping_pcb == NULL) {
        sys_sem_signal(&g_ping_control);
        return;
    }

    struct pbuf *packet = pbuf_alloc(
        PBUF_IP, (u16_t)(sizeof(struct icmp_echo_hdr) + NETIF_PING_DATA_BYTES),
        PBUF_RAM);
    if (packet == NULL) {
        sys_sem_signal(&g_ping_control);
        return;
    }
    memset(packet->payload, 0,
           sizeof(struct icmp_echo_hdr) + NETIF_PING_DATA_BYTES);
    struct icmp_echo_hdr *header = (struct icmp_echo_hdr *)packet->payload;
    header->type = ICMP_ECHO;
    header->code = 0U;
    header->id = lwip_htons(NETIF_PING_ID);
    header->seqno = lwip_htons(request->sequence);
    memcpy((uint8_t *)packet->payload + sizeof(*header), "MAIAPING",
           NETIF_PING_DATA_BYTES);
    header->chksum = inet_chksum(packet->payload, packet->tot_len);

    ip4_addr_t destination4;
    ip_addr_t destination;
    ip4_addr_set_u32(&destination4, request->destination);
    ip_addr_copy_from_ip4(destination, destination4);
    request->started_us = maia_time_us();
    request->result = 1;
    g_ping_active = request;
    err_t error = raw_sendto(g_ping_pcb, packet, &destination);
    pbuf_free(packet);
    if (error != ERR_OK) {
        g_ping_active = NULL;
        request->result = -2;
    }
    sys_sem_signal(&g_ping_control);
}

static void ping_finish_in_tcpip(void *arg) {
    struct ping_request *request = (struct ping_request *)arg;
    if (g_ping_active == request) g_ping_active = NULL;
    sys_sem_signal(&g_ping_control);
}

int maia_tab5_wifi_netif_ping(uint32_t destination, uint32_t timeout_ms,
                              uint32_t *round_trip_us) {
    if (destination == 0U || timeout_ms == 0U || timeout_ms > 60000U ||
        round_trip_us == NULL ||
        !g_ping_ready || !g_tcpip_ready)
        return -1;
    if (maia_mutex_lock(&g_ping_lock, MAIA_TASK_WAIT_FOREVER) != MAIA_OK)
        return -1;

    struct ping_request request = {
        .destination = destination,
        .timeout_ms = timeout_ms,
        .round_trip_us = 0U,
        .sequence = ++g_ping_sequence,
        .started_us = 0U,
        .result = -1,
    };
    int result = -1;
    if (tcpip_callback(ping_start_in_tcpip, &request) == ERR_OK) {
        (void)sys_arch_sem_wait(&g_ping_control, 0U);
        result = request.result;
        if (result == 1) {
            if (sys_arch_sem_wait(&g_ping_reply, timeout_ms) ==
                SYS_ARCH_TIMEOUT)
                result = -3;
            else
                result = request.result;
        }
        while (tcpip_callback(ping_finish_in_tcpip, &request) != ERR_OK)
            maia_task_delay_ticks(1U);
        (void)sys_arch_sem_wait(&g_ping_control, 0U);
        while (maia_sem_trywait(&g_ping_reply.native) == MAIA_OK) {}
        if (result == 0) *round_trip_us = request.round_trip_us;
    }
    (void)maia_mutex_unlock(&g_ping_lock, maia_task_current_id());
    return result;
}

static int tcp_probe_host_valid(const char *host) {
    if (host == NULL) return 0;
    size_t length = strlen(host);
    if (length == 0U || length > NETIF_DNS_NAME_MAX) return 0;
    for (size_t i = 0U; i < length; ++i) {
        char ch = host[i];
        if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
              (ch >= '0' && ch <= '9') || ch == '.' || ch == '-'))
            return 0;
    }
    return 1;
}

static int tcp_probe_wait(int socket_fd, int want_write,
                          uint64_t deadline_us) {
    for (;;) {
        uint64_t now = maia_time_us();
        if (now >= deadline_us) return 0;
        uint64_t remaining_us = deadline_us - now;
        struct timeval timeout = {
            .tv_sec = (long)(remaining_us / UINT64_C(1000000)),
            .tv_usec = (long)(remaining_us % UINT64_C(1000000)),
        };
        fd_set descriptors;
        FD_ZERO(&descriptors);
        FD_SET(socket_fd, &descriptors);
        int ready = lwip_select(socket_fd + 1,
                                want_write ? NULL : &descriptors,
                                want_write ? &descriptors : NULL,
                                NULL, &timeout);
        if (ready > 0) return 1;
        if (ready == 0) return 0;
        if (errno != EINTR) return -1;
    }
}

int maia_tab5_wifi_netif_tcp_probe(const char *host, uint16_t port,
                                   uint32_t timeout_ms,
                                   size_t *response_bytes) {
    if (!tcp_probe_host_valid(host) || port == 0U || timeout_ms == 0U ||
        timeout_ms > 60000U || response_bytes == NULL ||
        !g_dns.ready || !g_tcpip_ready)
        return -1;

    uint32_t address = 0U;
    if (maia_tab5_wifi_netif_resolve(host, &address, timeout_ms) != 0)
        return -2;

    int socket_fd = lwip_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socket_fd < 0) return -3;

    int result = -3;
    size_t received = 0U;
    uint8_t nonblocking = 1U;
    uint64_t deadline_us =
        maia_time_us() + (uint64_t)timeout_ms * UINT64_C(1000);
    if (lwip_ioctl(socket_fd, FIONBIO, &nonblocking) != 0) goto cleanup;

    struct sockaddr_in endpoint;
    memset(&endpoint, 0, sizeof(endpoint));
    endpoint.sin_family = AF_INET;
    endpoint.sin_port = lwip_htons(port);
    endpoint.sin_addr.s_addr = address;
    int connected = lwip_connect(socket_fd,
                                 (const struct sockaddr *)&endpoint,
                                 sizeof(endpoint));
    if (connected != 0) {
        if (errno != EINPROGRESS && errno != EWOULDBLOCK) goto cleanup;
        int ready = tcp_probe_wait(socket_fd, 1, deadline_us);
        if (ready <= 0) goto cleanup;
        int socket_error = 0;
        socklen_t error_length = sizeof(socket_error);
        if (lwip_getsockopt(socket_fd, SOL_SOCKET, SO_ERROR, &socket_error,
                            &error_length) != 0 || socket_error != 0)
            goto cleanup;
    }

    char request[320];
    int request_length;
    if (port == 80U) {
        request_length = snprintf(request, sizeof(request),
                                  "HEAD / HTTP/1.0\r\nHost: %s\r\n"
                                  "Connection: close\r\n\r\n", host);
    } else {
        request_length = snprintf(request, sizeof(request),
                                  "HEAD / HTTP/1.0\r\nHost: %s:%u\r\n"
                                  "Connection: close\r\n\r\n",
                                  host, (unsigned)port);
    }
    if (request_length <= 0 ||
        (size_t)request_length >= sizeof(request))
        goto cleanup;

    size_t sent = 0U;
    while (sent < (size_t)request_length) {
        int ready = tcp_probe_wait(socket_fd, 1, deadline_us);
        if (ready <= 0) {
            result = -4;
            goto cleanup;
        }
        ssize_t count = lwip_send(socket_fd, request + sent,
                                  (size_t)request_length - sent, 0);
        if (count > 0) {
            sent += (size_t)count;
        } else if (count < 0 &&
                   (errno == EWOULDBLOCK || errno == EAGAIN || errno == EINTR)) {
            continue;
        } else {
            result = -4;
            goto cleanup;
        }
    }

    char response[256];
    while (received < 5U) {
        int ready = tcp_probe_wait(socket_fd, 0, deadline_us);
        if (ready <= 0) {
            result = -5;
            goto cleanup;
        }
        ssize_t count = lwip_recv(socket_fd, response + received,
                                  sizeof(response) - received, 0);
        if (count > 0) {
            received += (size_t)count;
            if (received >= 5U && memcmp(response, "HTTP/", 5U) != 0) {
                result = -5;
                goto cleanup;
            }
        }
        else if (count < 0 &&
            (errno == EWOULDBLOCK || errno == EAGAIN || errno == EINTR))
            continue;
        else {
            result = -5;
            goto cleanup;
        }
    }
    result = 0;

cleanup:
    if (lwip_close(socket_fd) != 0 && result == 0) result = -6;
    if (result == 0) *response_bytes = received;
    return result;
}

int maia_tab5_wifi_netif_start(void) {
    if (g_started) return 0;
    if (maia_tab5_network_time_init() != 0) return -1;
    if (!g_dns.ready) {
        if (maia_mutex_init(&g_dns.lock) != MAIA_OK ||
            sys_sem_new(&g_dns.done, 0U) != ERR_OK)
            return -1;
        g_dns.ready = 1U;
    }
    if (!g_ping_ready) {
        if (maia_mutex_init(&g_ping_lock) != MAIA_OK ||
            sys_sem_new(&g_ping_reply, 0U) != ERR_OK ||
            sys_sem_new(&g_ping_control, 0U) != ERR_OK)
            return -1;
        g_ping_ready = 1U;
    }
    if (g_tx_frame == NULL)
        g_tx_frame = (uint8_t *)maia_mem_alloc(MAIA_TAB5_C6_MAX_PAYLOAD_BYTES);
    void *stack = maia_mem_alloc_aligned(NETIF_TASK_STACK_BYTES, 16U);
    if (g_tx_frame == NULL || stack == NULL) {
        if (stack != NULL) (void)maia_mem_free(stack);
        return -1;
    }
    maia_task_id_t id = -1;
    if (maia_task_create("wifi_netif", netif_task, NULL, MAIA_PRIO_NORMAL,
                         stack, NETIF_TASK_STACK_BYTES, &id) != MAIA_OK) {
        (void)maia_mem_free(stack);
        return -1;
    }
    maia_tab5_wifi_rpc_set_ip_describer(maia_tab5_wifi_netif_describe);
    g_started = 1U;
    return 0;
}
