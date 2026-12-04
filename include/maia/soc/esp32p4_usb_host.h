#ifndef MAIA_SOC_ESP32P4_USB_HOST_H
#define MAIA_SOC_ESP32P4_USB_HOST_H

/* ESP32-P4 USB-OTG high-speed (DWC2) root-port host controller driver.
 *
 * Single root port, one device, channel 0 used for every transfer in
 * scatter-gather (descriptor) DMA through internal-SRAM bounce buffers, so
 * callers may pass any buffer. Completion is polled with short busy spins
 * followed by 1-tick task sleeps; every operation has a deadline.
 *
 * Not thread-safe: the owner serializes all calls. Thread context only
 * (port reset and recovery sleep). VBUS is supplied by the board. */

#include <maia/drivers/usb_msc.h>

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum maia_usb_speed {
    MAIA_USB_SPEED_HIGH = 0,
    MAIA_USB_SPEED_FULL = 1,
    MAIA_USB_SPEED_LOW = 2
} maia_usb_speed_t;

/* Clocks, PHY and core reset, forced host mode, port power. */
maia_usb_result_t maia_esp32p4_usb_host_start(void);
/* Port off, core held in reset, clocks restored to off. */
void maia_esp32p4_usb_host_stop(void);
int maia_esp32p4_usb_host_started(void);

/* Current root-port connect status (no debounce). */
int maia_esp32p4_usb_host_connected(void);

/* Waits for a connection stable for debounce_ms (bounded by timeout_ms),
 * resets the port and configures FIFOs and DMA. Returns DISCONNECTED when
 * nothing is attached, UNSUPPORTED for low-speed devices. */
maia_usb_result_t maia_esp32p4_usb_host_reset_port(uint32_t debounce_ms,
                                                   uint32_t timeout_ms,
                                                   maia_usb_speed_t *speed);

/* Port enabled and still connected. */
int maia_esp32p4_usb_host_port_ready(void);

/* Control transfer on EP0. setup[6..7] (wLength) gives the data stage size
 * (at most 512 bytes) and setup[0] bit 7 its direction. */
maia_usb_result_t maia_esp32p4_usb_host_control(uint8_t address,
                                                uint16_t ep0_mps,
                                                const uint8_t setup[8],
                                                void *data, uint32_t *actual,
                                                uint32_t timeout_ms);

/* Bulk transfer. endpoint includes the direction bit. *toggle (0 = DATA0,
 * 1 = DATA1) is read and advanced by completed packets. IN ends early on a
 * short packet; a device packet that would overflow length fails with
 * PROTOCOL. */
maia_usb_result_t maia_esp32p4_usb_host_bulk(uint8_t address,
                                             uint8_t endpoint, uint16_t mps,
                                             uint8_t *toggle, void *data,
                                             uint32_t length, uint32_t *actual,
                                             uint32_t timeout_ms);

typedef struct maia_esp32p4_usb_host_stats {
    uint32_t port_resets;
    uint32_t transfers;
    uint32_t naks_retried;
    uint32_t stalls;
    uint32_t timeouts;
    uint32_t errors;
    uint32_t disconnects;
    uint32_t last_hcint;
    uint32_t last_qtd;
    uint32_t last_hprt;
} maia_esp32p4_usb_host_stats_t;

void maia_esp32p4_usb_host_get_stats(maia_esp32p4_usb_host_stats_t *out);

#ifdef __cplusplus
}
#endif
#endif
