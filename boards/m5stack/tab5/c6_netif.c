/* lwIP STA netif over the Tab5 ESP32-C6 esp_hosted link.
 *
 * Frame flow follows esp_hosted's host netif: STA Ethernet frames are sent as
 * if_type ESP_STA_IF (1), if_num 0, packet type 0, and received frames are
 * routed by the C6 link into its STA frame queue. lwIP runs with
 * LWIP_TCPIP_CORE_LOCKING=0, so every netif/DHCP call is marshalled into the
 * tcpip thread with tcpip_callback(). */

#include <maia/boards/tab5_wifi_netif.h>

#include <maia/boards/tab5_c6_link.h>
#include <maia/boards/tab5_wifi_rpc.h>
#include <maia/console.h>
#include <maia/kernel.h>

#include "c6_netif_input.h"

#include "lwip/dhcp.h"
#include "lwip/dns.h"
#include "lwip/etharp.h"
#include "lwip/ip4_addr.h"
#include "lwip/netif.h"
#include "lwip/pbuf.h"
#include "lwip/sys.h"
#include "lwip/tcpip.h"
#include "netif/ethernet.h"

#include <stdio.h>
#include <string.h>

#define NETIF_TASK_STACK_BYTES 8192U
#define NETIF_RX_WAIT_TICKS 100U
#define NETIF_IDLE_DELAY_TICKS 100U
#define NETIF_TX_TIMEOUT_TICKS 100U
#define NETIF_ESP_STA_IF 1U
#define NETIF_DNS_NAME_MAX 255U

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

int maia_tab5_wifi_netif_start(void) {
    if (g_started) return 0;
    if (!g_dns.ready) {
        if (maia_mutex_init(&g_dns.lock) != MAIA_OK ||
            sys_sem_new(&g_dns.done, 0U) != ERR_OK)
            return -1;
        g_dns.ready = 1U;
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
