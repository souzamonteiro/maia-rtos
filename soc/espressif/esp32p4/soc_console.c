#include <maia/console.h>
#include <maia/drivers/serial_rx.h>
#include <maia/drivers/serial_tx.h>
#include <maia/soc/esp32p4_board_io.h>
#include <maia/soc/esp32p4_display.h>
#include <maia/soc/esp32p4_sram.h>

/* Legacy best-effort output only; bounded attempts, no time guarantee. */
#define MAIA_CONSOLE_SPIN_LIMIT 2000000U
void maia_console_init(void) { maia_serial_tx_legacy_init(); }
/* As ESP-IDF f5c3654 usb_serial_jtag_vfs.c:148-170: once a sink times out
 * (USB cable attached but no host reading), drop bytes after one attempt
 * until the FIFO accepts data again, so boot never crawls at the spin limit.
 * A stalled USB endpoint with nothing uncommitted is re-armed (WR_DONE). */
static volatile uint8_t s_sink_stalled[2];
static void legacy_putc(maia_serial_tx_sink_t sink, uint8_t byte) {
    unsigned index = sink == MAIA_SERIAL_TX_USB ? 0U : 1U;
    uint32_t limit = s_sink_stalled[index] ? 1U : MAIA_CONSOLE_SPIN_LIMIT;
    for (uint32_t spin=0U;spin<limit;++spin) {
        if (maia_serial_tx_try_put(NULL,sink,byte) != -1) {
            s_sink_stalled[index] = 0U;
            return;
        }
    }
    s_sink_stalled[index] = 1U;
    if (sink == MAIA_SERIAL_TX_USB) (void)maia_serial_tx_usb_rearm(NULL);
}
void maia_console_flush(void) { (void)maia_serial_tx_flush(NULL,MAIA_SERIAL_TX_USB); }

/* First console bytes since reset, so a power-on boot can be inspected after
 * USB reconnects. The LP SRAM buffer is not zeroed; the length lives in high
 * BSS, which start.S zeroes before the first output. Write-once. */
#define MAIA_CONSOLE_BOOT_LOG_BYTES 8192U
#ifdef __riscv
static char s_boot_log[MAIA_CONSOLE_BOOT_LOG_BYTES] __attribute__((section(".maia_lp_bootlog")));
#else
static char s_boot_log[MAIA_CONSOLE_BOOT_LOG_BYTES];
#endif
static uint32_t s_boot_log_used MAIA_SRAM_HIGH_BSS;

/* Reading freezes capture so replayed output is not captured again. */
#define MAIA_CONSOLE_BOOT_LOG_FROZEN 0x80000000U

const char *maia_console_boot_log(size_t *length) {
    uint32_t used = __atomic_fetch_or(&s_boot_log_used, MAIA_CONSOLE_BOOT_LOG_FROZEN, __ATOMIC_ACQ_REL);
    used &= ~MAIA_CONSOLE_BOOT_LOG_FROZEN;
    if (length != NULL) *length = used < MAIA_CONSOLE_BOOT_LOG_BYTES ? used : MAIA_CONSOLE_BOOT_LOG_BYTES;
    return s_boot_log;
}

void maia_console_putc(char c) {
    if (__atomic_load_n(&s_boot_log_used, __ATOMIC_RELAXED) < MAIA_CONSOLE_BOOT_LOG_BYTES) {
        uint32_t slot = __atomic_fetch_add(&s_boot_log_used, 1U, __ATOMIC_RELAXED);
        if (slot < MAIA_CONSOLE_BOOT_LOG_BYTES) s_boot_log[slot] = c;
    }
    if (!maia_serial_tx_may_write(NULL)) return;
    if (c == '\n') {
        legacy_putc(MAIA_SERIAL_TX_USB,(uint8_t)'\r');
        legacy_putc(MAIA_SERIAL_TX_UART0,(uint8_t)'\r');
    }
    legacy_putc(MAIA_SERIAL_TX_USB,(uint8_t)c);
    legacy_putc(MAIA_SERIAL_TX_UART0,(uint8_t)c);
    maia_display_putc(c);
    if (c == '\n') {
        maia_console_flush();
    }
}

void maia_console_write(const char *buf, size_t len) {
    if (buf == NULL) {
        return;
    }
    for (size_t i = 0; i < len; ++i) {
        maia_console_putc(buf[i]);
    }
    if (len > 0U && buf[len - 1U] == ' ') {
        maia_console_flush();
    }
}

void maia_console_puts(const char *str) {
    if (str == NULL) {
        return;
    }
    char last = '\0';
    while (*str != '\0') {
        last = *str++;
        maia_console_putc(last);
    }
    if (last == ' ') {
        maia_console_flush();
    }
}

int maia_console_getc_nonblocking(void) {
    int byte=maia_serial_rx_read(NULL);
    /* Managed input has a sole reader. Do not steal bytes or poll board/display. */
    if (byte == -2) return -1;
    maia_display_refresh_dma_if_needed();
    if (byte >= 0) return byte;
    return maia_tab5_keyboard_getc_nonblocking();
}
