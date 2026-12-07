#define _POSIX_C_SOURCE 200809L

#include <maia/boards/tab5_network_time.h>
#include <maia/boards/tab5_wifi_netif.h>

#include <maia/console.h>
#include <maia/kernel.h>

#include "lwip/apps/sntp.h"
#include "lwip/sys.h"
#include "lwip/tcpip.h"

#include <string.h>
#include <time.h>

#define TAB5_SNTP_SERVER_MAX 255U
/* A lost reply triggers the first retransmission after both lwIP timers. */
#define TAB5_SNTP_SYNC_TIMEOUT_MS (SNTP_RECV_TIMEOUT + SNTP_RETRY_TIMEOUT + 10000U)

static maia_mutex_t g_clock_lock;
static maia_mutex_t g_sync_lock;
static sys_sem_t g_sync_done;
static sys_sem_t g_control_done;
static uint64_t g_unix_base_us;
static uint64_t g_monotonic_base_us;
static uint8_t g_clock_valid;
static uint8_t g_ready;
static uint8_t g_sync_waiting;

int maia_tab5_network_time_init(void) {
    if (g_ready) return 0;
    if (maia_mutex_init(&g_clock_lock) != MAIA_OK ||
        maia_mutex_init(&g_sync_lock) != MAIA_OK ||
        sys_sem_new(&g_sync_done, 0U) != ERR_OK ||
        sys_sem_new(&g_control_done, 0U) != ERR_OK)
        return -1;
    g_ready = 1U;
    return 0;
}

void maia_tab5_network_time_set_unix_us(uint32_t seconds, uint32_t microseconds) {
    if (!g_ready || microseconds > 999999U) return;
    if (maia_mutex_lock(&g_clock_lock, MAIA_TASK_WAIT_FOREVER) != MAIA_OK) {
        maia_console_puts("[TIME] wall-clock lock failed\n");
        return;
    }
    g_unix_base_us = (uint64_t)seconds * 1000000ULL + microseconds;
    g_monotonic_base_us = maia_time_us();
    g_clock_valid = 1U;
    (void)maia_mutex_unlock(&g_clock_lock, maia_task_current_id());

    if (__atomic_exchange_n(&g_sync_waiting, 0U, __ATOMIC_ACQ_REL) != 0U)
        sys_sem_signal(&g_sync_done);
}

static int get_unix_time(uint64_t *seconds, uint32_t *microseconds) {
    if (!g_ready || seconds == NULL || microseconds == NULL) return -1;
    if (maia_mutex_lock(&g_clock_lock, MAIA_TASK_WAIT_FOREVER) != MAIA_OK)
        return -1;
    if (!g_clock_valid) {
        (void)maia_mutex_unlock(&g_clock_lock, maia_task_current_id());
        return -1;
    }

    uint64_t monotonic_now = maia_time_us();
    if (monotonic_now < g_monotonic_base_us) {
        (void)maia_mutex_unlock(&g_clock_lock, maia_task_current_id());
        return -1;
    }
    uint64_t unix_now_us = g_unix_base_us +
                           (monotonic_now - g_monotonic_base_us);
    (void)maia_mutex_unlock(&g_clock_lock, maia_task_current_id());
    *seconds = unix_now_us / 1000000ULL;
    *microseconds = (uint32_t)(unix_now_us % 1000000ULL);
    return 0;
}

int maia_tab5_network_time_get_unix_seconds(uint64_t *seconds) {
    uint32_t microseconds;
    return get_unix_time(seconds, &microseconds);
}

static void sntp_start_in_tcpip(void *arg) {
    uint32_t server_address = *(const uint32_t *)arg;
    ip4_addr_t server4;
    ip_addr_t server;
    ip4_addr_set_u32(&server4, server_address);
    ip_addr_copy_from_ip4(server, server4);
    sntp_stop();
    sntp_setoperatingmode(SNTP_OPMODE_POLL);
    sntp_setserver(0U, &server);
    sntp_init();
    sys_sem_signal(&g_control_done);
}

static void sntp_stop_in_tcpip(void *arg) {
    (void)arg;
    __atomic_store_n(&g_sync_waiting, 0U, __ATOMIC_RELEASE);
    sntp_stop();
    sys_sem_signal(&g_control_done);
}

static void run_sntp_callback(tcpip_callback_fn callback, void *arg) {
    while (tcpip_callback(callback, arg) != ERR_OK)
        maia_task_delay_ticks(1U);
    (void)sys_arch_sem_wait(&g_control_done, 0U);
}

int32_t host_sntp_sync(const char *server) {
    if (!g_ready) return -1;
    if (server == NULL || server[0] == '\0') server = "pool.ntp.org";
    size_t length = strlen(server);
    if (length == 0U || length > TAB5_SNTP_SERVER_MAX) return -1;
    for (size_t i = 0U; i < length; ++i) {
        if ((unsigned char)server[i] <= 0x20U ||
            (unsigned char)server[i] >= 0x7FU)
            return -1;
    }
    uint32_t server_address;
    if (maia_tab5_wifi_netif_resolve(server, &server_address, 10000U) != 0)
        return -1;
    if (maia_mutex_lock(&g_sync_lock, MAIA_TASK_WAIT_FOREVER) != MAIA_OK)
        return -1;

    while (maia_sem_trywait(&g_sync_done.native) == MAIA_OK) {}
    __atomic_store_n(&g_sync_waiting, 1U, __ATOMIC_RELEASE);

    int32_t result = -1;
    if (tcpip_callback(sntp_start_in_tcpip, &server_address) == ERR_OK) {
        (void)sys_arch_sem_wait(&g_control_done, 0U);
        result = sys_arch_sem_wait(&g_sync_done,
                                   TAB5_SNTP_SYNC_TIMEOUT_MS) == SYS_ARCH_TIMEOUT
            ? -2 : 0;
        if (result != 0)
            __atomic_store_n(&g_sync_waiting, 0U, __ATOMIC_RELEASE);
        run_sntp_callback(sntp_stop_in_tcpip, NULL);
    } else {
        __atomic_store_n(&g_sync_waiting, 0U, __ATOMIC_RELEASE);
    }

    (void)maia_mutex_unlock(&g_sync_lock, maia_task_current_id());
    return result;
}

int32_t host_get_datetime(char *buffer, size_t max_length) {
    if (buffer == NULL || max_length == 0U) return -1;
    buffer[0] = '\0';
    uint64_t seconds;
    uint32_t microseconds;
    if (get_unix_time(&seconds, &microseconds) != 0) return -1;
    (void)microseconds;

    time_t unix_time = (time_t)seconds;
    if (unix_time < 0 || (uint64_t)unix_time != seconds) return -1;
    struct tm utc;
    if (gmtime_r(&unix_time, &utc) == NULL ||
        strftime(buffer, max_length, "%Y-%m-%d %H:%M:%S UTC", &utc) == 0U) {
        buffer[0] = '\0';
        return -1;
    }
    return 0;
}
