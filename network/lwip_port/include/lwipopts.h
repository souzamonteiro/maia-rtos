#ifndef MAIA_LWIPOPTS_H
#define MAIA_LWIPOPTS_H

#define NO_SYS 0
#define SYS_LIGHTWEIGHT_PROT 1
#define LWIP_TCPIP_CORE_LOCKING 0
#define LWIP_TIMEVAL_PRIVATE 0
/* Maps to MAIA_PRIO_HIGH in sys_arch.c. The scheduler is strict-priority, so
 * the default (1, LOW) let NORMAL application tasks starve the tcpip thread. */
#define TCPIP_THREAD_PRIO 3
#define SO_REUSE 1

#define LWIP_DHCP 1
#define LWIP_DNS 1
#define LWIP_RAW 1
#define LWIP_NETIF_STATUS_CALLBACK 1
#define MEMP_NUM_SYS_TIMEOUT (LWIP_NUM_SYS_TIMEOUT_INTERNAL + 1)
#define SNTP_MAX_SERVERS 1
#define SNTP_SERVER_DNS 1
#define SNTP_CHECK_RESPONSE 2
#define SNTP_STARTUP_DELAY 0

#include <maia/boards/tab5_network_time.h>
#define SNTP_SET_SYSTEM_TIME_US(seconds, microseconds) \
    maia_tab5_network_time_set_unix_us((uint32_t)(seconds), \
                                       (uint32_t)(microseconds))

/* The Tab5 product has no static SRAM left for lwIP's heap/pools; take them
 * from the MaiaRTOS kernel heap (task context only, never from an ISR). */
#ifdef MAIA_LWIP_KERNEL_HEAP
#include <stddef.h>
void *maia_lwip_mem_malloc(size_t size);
void *maia_lwip_mem_calloc(size_t count, size_t size);
void maia_lwip_mem_free(void *pointer);
#define MEM_LIBC_MALLOC 1
#define MEMP_MEM_MALLOC 1
#define mem_clib_malloc maia_lwip_mem_malloc
#define mem_clib_calloc maia_lwip_mem_calloc
#define mem_clib_free maia_lwip_mem_free
#endif

#include <maia/soc/esp32p4_random.h>
#define LWIP_RAND maia_esp32p4_random

#define DHCP_DOES_ARP_CHECK 0
#define ESP_LWIP_DHCP_FINE_TIMERS_ONDEMAND 0
#define ESP_LWIP_DNS_TIMERS_ONDEMAND 0
#define ESP_LWIP_IGMP_TIMERS_ONDEMAND 0
#define ESP_LWIP_MLD6_TIMERS_ONDEMAND 0
#define ESP_LWIP_IP4_REASSEMBLY_TIMERS_ONDEMAND 0
#define ESP_LWIP_IP6_REASSEMBLY_TIMERS_ONDEMAND 0

#endif
