#include <maia/console.h>
#include <maia/drivers/serial_rx.h>
#include <maia/drivers/serial_tx.h>
#include <maia/soc/esp32p4_board_io.h>
#include <maia/soc/esp32p4_display.h>
#include <maia/soc/esp32p4_sram.h>
#include <maia/arch/irq.h>
#include <maia/kernel.h>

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
#define MAIA_CONSOLE_BOOT_LOG_BYTES 7936U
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

static void console_emit(char c) {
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

/* Line arbitration between tasks: a task owns the console from the first byte
 * of a line until its '\n', so lines from different tasks/cores do not mix.
 * When the owner's partial line stays idle (no new byte) for
 * MAIA_CONSOLE_LINE_WAIT_TICKS, e.g. a shell prompt waiting for input, a
 * waiter breaks it, prints its own line, reprints the saved partial line and
 * only then returns ownership. After MAIA_CONSOLE_LINE_MAX_WAIT ticks a waiter
 * writes unarbitrated. Only task
 * context with interrupts enabled after scheduler start takes part; ISRs,
 * IRQ-masked code and early boot write directly and never wait. Lines longer
 * than MAIA_CONSOLE_LINE_CAP are reprinted truncated. */
#define MAIA_CONSOLE_LINE_CAP 128U
#define MAIA_CONSOLE_LINE_WAIT_TICKS 20U
#define MAIA_CONSOLE_LINE_MAX_WAIT 200U
#ifdef __riscv
extern int maia_sched_started(void) __attribute__((weak));
extern maia_task_id_t maia_task_current_id(void) __attribute__((weak));
extern void maia_task_delay_ticks(uint32_t ticks) __attribute__((weak));
#define MAIA_CONSOLE_LINE_BUF __attribute__((section(".maia_lp_bootlog")))
#else
#define MAIA_CONSOLE_LINE_BUF
#endif
static char s_line[MAIA_CONSOLE_LINE_CAP] MAIA_CONSOLE_LINE_BUF;
static char s_saved[MAIA_CONSOLE_LINE_CAP] MAIA_CONSOLE_LINE_BUF;
static int32_t s_line_owner,s_saved_owner;
static uint32_t s_line_len,s_saved_len,s_line_stamp;

static int32_t console_task_token(void) {
#ifdef __riscv
    uintptr_t mstatus;
    __asm__ volatile("csrr %0, mstatus" : "=r"(mstatus));
    if ((mstatus & 8U) == 0U || !maia_sched_started || !maia_task_current_id || !maia_task_delay_ticks) return 0;
#endif
    if (!maia_sched_started()) return 0;
    maia_task_id_t id = maia_task_current_id();
    return id >= 0 ? (int32_t)id + 1 : 0;
}

static void line_record(char c) {
    ++s_line_stamp;
    if (c == '\r') s_line_len = 0U;
    else if (c == '\b' || c == 0x7F) { if (s_line_len > 0U) --s_line_len; }
    else if (c != '\n' && s_line_len < MAIA_CONSOLE_LINE_CAP) s_line[s_line_len++] = c;
}

/* Returns the caller's token when it owns the line, 0 to write unarbitrated. */
static int32_t line_acquire(char c) {
    int32_t me = console_task_token();
    if (me == 0) return 0;
    uint32_t idle = 0U,stamp = 0U;
    for (uint32_t waited = 0U;; ++waited) {
        int broke = 0;
        uintptr_t irq = maia_arch_irq_save();
        int32_t owner = s_line_owner;
        if (waited == 0U || stamp != s_line_stamp) { stamp = s_line_stamp;idle = 0U; }
        if (owner != 0 && owner != me && idle >= MAIA_CONSOLE_LINE_WAIT_TICKS && s_saved_owner == 0) {
            for (uint32_t i = 0U; i < s_line_len; ++i) s_saved[i] = s_line[i];
            s_saved_len = s_line_len;s_saved_owner = owner;s_line_len = 0U;
            owner = 0;broke = 1;
        }
        if (owner == 0 || owner == me) {
            s_line_owner = me;line_record(c);
            maia_arch_irq_restore(irq);
            if (broke) console_emit('\n');
            return me;
        }
        maia_arch_irq_restore(irq);
        if (waited >= MAIA_CONSOLE_LINE_MAX_WAIT) return 0;
        maia_task_delay_ticks(1U);++idle;
    }
}

static void line_release(int32_t me) {
    int32_t next = 0;
    uintptr_t irq = maia_arch_irq_save();
    if (s_line_owner == me) {
        s_line_len = 0U;
        if (s_saved_owner != 0 && s_saved_owner != me) {
            for (uint32_t i = 0U; i < s_saved_len; ++i) s_line[i] = s_saved[i];
            s_line_len = s_saved_len;next = s_saved_owner;s_saved_owner = 0;
        } else {
            s_line_owner = 0;
        }
    }
    maia_arch_irq_restore(irq);
    if (next == 0) return;
    /* Still the owner: the saved line's task cannot interleave the reprint. */
    for (uint32_t i = 0U; i < s_line_len; ++i) console_emit(s_line[i]);
    maia_console_flush();
    irq = maia_arch_irq_save();
    s_line_owner = next;++s_line_stamp;
    maia_arch_irq_restore(irq);
}

void maia_console_putc(char c) {
    int32_t me = line_acquire(c);
    console_emit(c);
    if (me != 0 && c == '\n') line_release(me);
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
