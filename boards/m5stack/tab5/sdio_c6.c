/* SPDX-FileCopyrightText: 2015-2025 Espressif Systems (Shanghai) CO LTD
 * SPDX-License-Identifier: Apache-2.0
 * Slot-1 SDIO host for the Tab5 ESP32-C6, adapted from ESP-IDF v5.4.2
 * esp_driver_sdmmc (sdmmc_host.c, sdmmc_transaction.c, sdmmc_io.c) and
 * hal/esp32p4 sdmmc_ll.h. Polled, no ESP-IDF or FreeRTOS runtime.
 * License: LICENSES/Apache-2.0.txt. */
#include <maia/boards/tab5_sdio.h>
#include <maia/boards/tab5_sdmmc_service.h>
#include <maia/kernel.h>
#include <maia/soc/esp32p4_cache.h>
#include <maia/soc/esp32p4_regs.h>

#include <string.h>

#include "sdio_irq_control.h"

#define HOST_BASE UINT32_C(0x50083000)
#define HOST_CTRL (HOST_BASE + 0x00U)
#define HOST_CLKDIV (HOST_BASE + 0x08U)
#define HOST_CLKSRC (HOST_BASE + 0x0CU)
#define HOST_CLKENA (HOST_BASE + 0x10U)
#define HOST_TMOUT (HOST_BASE + 0x14U)
#define HOST_CTYPE (HOST_BASE + 0x18U)
#define HOST_BLKSIZ (HOST_BASE + 0x1CU)
#define HOST_BYTCNT (HOST_BASE + 0x20U)
#define HOST_INTMASK (HOST_BASE + 0x24U)
#define HOST_CMDARG (HOST_BASE + 0x28U)
#define HOST_CMD (HOST_BASE + 0x2CU)
#define HOST_RESP0 (HOST_BASE + 0x30U)
#define HOST_RINTSTS (HOST_BASE + 0x44U)
#define HOST_STATUS (HOST_BASE + 0x48U)
#define HOST_FIFOTH (HOST_BASE + 0x4CU)
#define HOST_CDETECT (HOST_BASE + 0x50U)
#define HOST_WRTPRT (HOST_BASE + 0x54U)
#define HOST_TCBCNT (HOST_BASE + 0x5CU)
#define HOST_UHS (HOST_BASE + 0x74U)
#define HOST_BMOD (HOST_BASE + 0x80U)
#define HOST_PLDMND (HOST_BASE + 0x84U)
#define HOST_DBADDR (HOST_BASE + 0x88U)
#define HOST_IDSTS (HOST_BASE + 0x8CU)
#define HOST_IDINTEN (HOST_BASE + 0x90U)
#define CLOCK_SYS (MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0x18U)
#define CLOCK_DIVIDER (MAIA_ESP32P4_HP_SYS_CLKRST_BASE + 0x38U)
#define HOST_RESET UINT32_C(0x5011104C)

#define CMD_START (UINT32_C(1) << 31)
#define CMD_HOLD (UINT32_C(1) << 29)
#define CMD_UPDATE_CLOCK (UINT32_C(1) << 21)
#define CMD_CARD1 (UINT32_C(1) << 16)
#define CMD_INITIALIZE (UINT32_C(1) << 15)
#define CMD_WAIT_PREVIOUS (UINT32_C(1) << 13)
#define CMD_WRITE (UINT32_C(1) << 10)
#define CMD_DATA_EXPECTED (UINT32_C(1) << 9)
#define CMD_RESPONSE_CRC (UINT32_C(1) << 8)
#define CMD_RESPONSE (UINT32_C(1) << 6)

#define INT_END_BIT (UINT32_C(1) << 15)
#define INT_START_BIT (UINT32_C(1) << 13)
#define INT_HARDWARE_LOCK (UINT32_C(1) << 12)
#define INT_FIFO_ERROR (UINT32_C(1) << 11)
#define INT_HOST_TIMEOUT (UINT32_C(1) << 10)
#define INT_DATA_TIMEOUT (UINT32_C(1) << 9)
#define INT_RESPONSE_TIMEOUT (UINT32_C(1) << 8)
#define INT_DATA_CRC (UINT32_C(1) << 7)
#define INT_RESPONSE_CRC (UINT32_C(1) << 6)
#define INT_DATA_OVER (UINT32_C(1) << 3)
#define INT_COMMAND_DONE (UINT32_C(1) << 2)
#define INT_RESPONSE_ERROR (UINT32_C(1) << 1)
#define INT_TIMEOUTS (INT_HOST_TIMEOUT | INT_DATA_TIMEOUT | INT_RESPONSE_TIMEOUT)
#define INT_COMMAND_ERRORS (INT_END_BIT | INT_START_BIT | INT_HARDWARE_LOCK | \
                            INT_FIFO_ERROR | INT_TIMEOUTS | INT_DATA_CRC | \
                            INT_RESPONSE_CRC | INT_RESPONSE_ERROR)
#define INT_DATA_ERRORS (INT_END_BIT | INT_START_BIT | INT_HARDWARE_LOCK | \
                         INT_FIFO_ERROR | INT_HOST_TIMEOUT | INT_DATA_TIMEOUT | \
                         INT_DATA_CRC)
#define INT_COMMAND_CLEAR UINT32_C(0xFFFF)

#define STATUS_DATA_BUSY (UINT32_C(1) << 9)
#define STATUS_DATA_FSM_BUSY (UINT32_C(1) << 10)
#define STATUS_FIFO_COUNT_MASK (UINT32_C(0x1FFF) << 17)

#define CTRL_RESET_ALL UINT32_C(7)
#define CTRL_DMA_RESET (UINT32_C(1) << 2)
#define CTRL_DMA_ENABLE (UINT32_C(1) << 5)
#define CTRL_USE_INTERNAL_DMA (UINT32_C(1) << 25)
#define BMOD_SOFTWARE_RESET UINT32_C(1)
#define BMOD_FIXED_BURST (UINT32_C(1) << 1)
#define BMOD_ENABLE (UINT32_C(1) << 7)
#define IDSTS_TX (UINT32_C(1) << 0)
#define IDSTS_RX (UINT32_C(1) << 1)
#define IDSTS_NORMAL_SUMMARY (UINT32_C(1) << 8)
#define IDSTS_ERROR_MASK UINT32_C(0x234)
#define IDSTS_CLEAR_MASK UINT32_C(0x337)

#define SLOT_CLOCK_ENABLE (UINT32_C(1) << 1)
#define SLOT_CLOCK_LOW_POWER (UINT32_C(1) << 17)
#define SLOT_WIDTH_4 (UINT32_C(1) << 1)
#define SLOT_WIDTH_8 (UINT32_C(1) << 17)

/* Shared LS clock: 160 MHz PLL / 10 = 16 MHz, as programmed by slot 0. */
#define BASE_CLOCK_KHZ 16000U
#define DIVIDER_MASK ((15U << 9) | (15U << 13) | (15U << 17) | (3U << 21) | \
                      (3U << 23) | (3U << 25) | (7U << 27))
#define DIVIDER_VALUE ((9U << 9) | (4U << 13) | (9U << 17) | (1U << 23) | (7U << 27))
#define PROBE_CLKDIV 20U
#define TRANSFER_CLKDIV 0U
/* 100 ms data timeout at 16 MHz, maximum response timeout. */
#define TIMEOUT_VALUE ((UINT32_C(1600000) << 8) | 0xFFU)

#define PIN_D3 8U
#define PIN_D2 9U
#define PIN_D1 10U
#define PIN_D0 11U
#define PIN_CLK 12U
#define PIN_CMD 13U
#define PIN_RESET 15U
#define SIG_CLK 0U
#define SIG_CMD 1U
#define SIG_D0 2U
#define SIG_D3 5U
#define SIG_DETECT 127U
#define SIG_INT 129U
#define SIG_WRITE_PROTECT 131U
#define MATRIX_CONST_ZERO 0xBEU
#define MATRIX_CONST_ONE 0xBFU
#define IO_MUX_FIELD_MASK UINT32_C(0x7F80)

#define CCCR_REVISION 0x00U
#define CCCR_IO_ENABLE 0x02U
#define CCCR_IO_READY 0x03U
#define CCCR_INT_ENABLE 0x04U
#define CCCR_IO_ABORT 0x06U
#define CCCR_BUS_WIDTH 0x07U
#define CCCR_CARD_CAP 0x08U
#define CCCR_CARD_CAP_LSC 0x40U
#define CCCR_CARD_CAP_4BLS 0x80U
#define FBR_BLOCK_SIZE_LOW 0x10U
#define R5_ERROR_MASK UINT32_C(0xCB00)
#define OCR_VOLTAGE_MASK UINT32_C(0x00FF8000)
#define OCR_READY UINT32_C(0x80000000)

#define POLL_LIMIT 2000000U
#define CPU_CYCLES_PER_US 400U
#define BUS_WAIT_MS 2000U
#define DMA_ALIGNMENT 128U
#define DMA_DESCRIPTOR_BYTES 128U
#define DMA_STORAGE_BYTES (DMA_DESCRIPTOR_BYTES + MAIA_SDIO_MAX_TRANSFER)
#define DMA_UNCACHED_ALIAS_OFFSET UINT32_C(0x40000000)
#define DMA_SRAM_START UINT32_C(0x4FF00000)
#define DMA_SRAM_END UINT32_C(0x4FFC0000)

static uint8_t *g_dma;
static uint32_t g_clock_div = PROBE_CLKDIV;
static uint8_t g_ready;
static uint8_t g_sdio_irq_owns_global_enable;

static uint32_t read32(uintptr_t address) { return MAIA_MMIO32(address); }
static void write32(uintptr_t address, uint32_t value) {
    MAIA_MMIO32(address) = value;
    __asm__ volatile("fence iorw, iorw" ::: "memory");
}
static void modify(uintptr_t address, uint32_t mask, uint32_t value) {
    write32(address, (read32(address) & ~mask) | (value & mask));
}
static void fence(void) { __asm__ volatile("fence iorw, iorw" ::: "memory"); }

static void delay_us(uint32_t microseconds) {
    uint32_t first, now;
    __asm__ volatile("csrr %0, mcycle" : "=r"(first));
    do {
        __asm__ volatile("csrr %0, mcycle" : "=r"(now));
    } while ((uint32_t)(now - first) < microseconds * CPU_CYCLES_PER_US);
}
static void delay_ms(uint32_t ms) { maia_task_delay_ticks(ms == 0U ? 1U : ms); }

static volatile uint32_t *dma_words(void) {
    return (volatile uint32_t *)((uintptr_t)g_dma + DMA_UNCACHED_ALIAS_OFFSET);
}
static volatile uint8_t *dma_data(void) {
    return (volatile uint8_t *)((uintptr_t)g_dma + DMA_UNCACHED_ALIAS_OFFSET +
                                DMA_DESCRIPTOR_BYTES);
}

static maia_sdio_result_t wait_command_taken(void) {
    for (unsigned i = 0U; i < POLL_LIMIT; ++i) {
        if (read32(HOST_RINTSTS) & INT_HARDWARE_LOCK) return MAIA_SDIO_IO;
        if (!(read32(HOST_CMD) & CMD_START)) return MAIA_SDIO_OK;
    }
    return MAIA_SDIO_TIMEOUT;
}

static maia_sdio_result_t start_command(uint32_t command, uint32_t argument) {
    maia_sdio_result_t r = wait_command_taken();
    if (r != MAIA_SDIO_OK) return r;
    /* Keep the latched SDIO card-interrupt bits (16/17). */
    write32(HOST_RINTSTS, INT_COMMAND_CLEAR);
    write32(HOST_CMDARG, argument);
    write32(HOST_CMD, command | CMD_CARD1 | CMD_HOLD | CMD_START);
    return wait_command_taken();
}

static maia_sdio_result_t update_clock(void) {
    return start_command(CMD_UPDATE_CLOCK | CMD_WAIT_PREVIOUS, 0U);
}

static maia_sdio_result_t send_command(uint32_t command, uint32_t argument,
                                       uint32_t *response, uint32_t *raw_out) {
    maia_sdio_result_t r = start_command(command, argument);
    if (r != MAIA_SDIO_OK) return r;
    for (unsigned i = 0U; i < POLL_LIMIT; ++i) {
        uint32_t raw = read32(HOST_RINTSTS);
        if (raw & INT_COMMAND_ERRORS & ~INT_DATA_ERRORS) {
            if (raw_out) *raw_out = raw;
            return (raw & INT_RESPONSE_TIMEOUT) ? MAIA_SDIO_TIMEOUT : MAIA_SDIO_IO;
        }
        if (raw & INT_COMMAND_DONE) {
            if (raw_out) *raw_out = raw;
            if (response) *response = read32(HOST_RESP0);
            return MAIA_SDIO_OK;
        }
    }
    return MAIA_SDIO_TIMEOUT;
}

static maia_sdio_result_t cmd52(int write, unsigned function, uint32_t address,
                                uint8_t data, uint8_t *out) {
    uint32_t argument = ((uint32_t)(write != 0) << 31) |
                        ((uint32_t)(function & 7U) << 28) |
                        ((address & 0x1FFFFU) << 9) | data;
    uint32_t response = 0U;
    maia_sdio_result_t r = send_command(
        52U | CMD_WAIT_PREVIOUS | CMD_RESPONSE | CMD_RESPONSE_CRC, argument,
        &response, NULL);
    if (r != MAIA_SDIO_OK) return r;
    if (response & R5_ERROR_MASK) return MAIA_SDIO_RESPONSE;
    if (out) *out = (uint8_t)response;
    return MAIA_SDIO_OK;
}

static int dma_stop(void) {
    modify(HOST_BMOD, BMOD_ENABLE | BMOD_FIXED_BURST, 0U);
    modify(HOST_CTRL, CTRL_USE_INTERNAL_DMA, 0U);
    write32(HOST_CTRL, read32(HOST_CTRL) | CTRL_DMA_RESET);
    unsigned poll;
    for (poll = 0U; poll < POLL_LIMIT && (read32(HOST_CTRL) & CTRL_DMA_RESET); ++poll) { }
    modify(HOST_CTRL, CTRL_DMA_ENABLE, 0U);
    modify(HOST_IDINTEN, IDSTS_CLEAR_MASK, 0U);
    write32(HOST_IDSTS, IDSTS_CLEAR_MASK);
    return poll < POLL_LIMIT;
}

static maia_sdio_result_t wait_not_busy(void) {
    for (unsigned i = 0U; i < POLL_LIMIT; ++i) {
        if (!(read32(HOST_STATUS) & (STATUS_DATA_BUSY | STATUS_DATA_FSM_BUSY)))
            return MAIA_SDIO_OK;
    }
    return MAIA_SDIO_TIMEOUT;
}

/* One CMD53: bytes is a multiple of 512 in block mode, or 1..512 in byte mode. */
static maia_sdio_result_t cmd53(int write, unsigned function, uint32_t address,
                                uint8_t *buffer, uint32_t bytes, int block_mode) {
    uint32_t transfer = block_mode ? bytes : (bytes >= 4U ? (bytes + 3U) & ~3U : bytes);
    if (transfer == 0U || transfer > MAIA_SDIO_MAX_TRANSFER ||
        (!block_mode && transfer > MAIA_SDIO_BLOCK_BYTES)) return MAIA_SDIO_INVALID;
    uint32_t count = block_mode ? bytes / MAIA_SDIO_BLOCK_BYTES
                                : (transfer == MAIA_SDIO_BLOCK_BYTES ? 0U : transfer);
    uint32_t initial = read32(HOST_STATUS);
    if ((initial & STATUS_FIFO_COUNT_MASK) ||
        (initial & (STATUS_DATA_BUSY | STATUS_DATA_FSM_BUSY))) return MAIA_SDIO_BUSY;

    volatile uint32_t *descriptor = dma_words();
    volatile uint8_t *data = dma_data();
    if (write) {
        for (uint32_t i = 0U; i < transfer; ++i) data[i] = i < bytes ? buffer[i] : 0U;
    }
    descriptor[0] = (UINT32_C(1) << 31) | (UINT32_C(1) << 4) |
                    (UINT32_C(1) << 3) | (UINT32_C(1) << 2);
    descriptor[1] = transfer;
    descriptor[2] = (uint32_t)((uintptr_t)g_dma + DMA_DESCRIPTOR_BYTES);
    descriptor[3] = 0U;
    fence();

    modify(HOST_CTRL, CTRL_DMA_ENABLE, CTRL_DMA_ENABLE);
    write32(HOST_BMOD, BMOD_SOFTWARE_RESET);
    unsigned poll;
    for (poll = 0U; poll < POLL_LIMIT && (read32(HOST_BMOD) & BMOD_SOFTWARE_RESET); ++poll) { }
    if (poll == POLL_LIMIT) { (void)dma_stop(); return MAIA_SDIO_TIMEOUT; }
    write32(HOST_IDSTS, IDSTS_CLEAR_MASK);
    uint32_t completion = write ? IDSTS_TX : IDSTS_RX;
    modify(HOST_IDINTEN, IDSTS_CLEAR_MASK, IDSTS_NORMAL_SUMMARY | completion);
    modify(HOST_FIFOTH, UINT32_C(0x07FF0000), 0U);
    write32(HOST_BLKSIZ, block_mode ? MAIA_SDIO_BLOCK_BYTES : transfer);
    write32(HOST_BYTCNT, transfer);
    write32(HOST_DBADDR, (uint32_t)(uintptr_t)g_dma);
    modify(HOST_CTRL, CTRL_DMA_ENABLE | CTRL_USE_INTERNAL_DMA,
           CTRL_DMA_ENABLE | CTRL_USE_INTERNAL_DMA);
    modify(HOST_BMOD, BMOD_ENABLE | BMOD_FIXED_BURST, BMOD_ENABLE | BMOD_FIXED_BURST);
    write32(HOST_PLDMND, 1U);

    uint32_t argument = ((uint32_t)(write != 0) << 31) |
                        ((uint32_t)(function & 7U) << 28) |
                        ((uint32_t)(block_mode != 0) << 27) | (UINT32_C(1) << 26) |
                        ((address & 0x1FFFFU) << 9) | (count & 0x1FFU);
    uint32_t response = 0U;
    maia_sdio_result_t r = send_command(
        53U | CMD_WAIT_PREVIOUS | CMD_RESPONSE | CMD_RESPONSE_CRC |
            CMD_DATA_EXPECTED | (write ? CMD_WRITE : 0U),
        argument, &response, NULL);
    if (r == MAIA_SDIO_OK && (response & R5_ERROR_MASK)) r = MAIA_SDIO_RESPONSE;
    if (r != MAIA_SDIO_OK) { (void)dma_stop(); return r; }

    uint32_t raw = 0U, status = 0U;
    for (poll = 0U; poll < POLL_LIMIT; ++poll) {
        raw = read32(HOST_RINTSTS);
        status = read32(HOST_IDSTS);
        if (raw & INT_DATA_ERRORS) {
            (void)dma_stop();
            return (raw & (INT_HOST_TIMEOUT | INT_DATA_TIMEOUT)) ? MAIA_SDIO_TIMEOUT
                                                                 : MAIA_SDIO_IO;
        }
        if (status & IDSTS_ERROR_MASK) { (void)dma_stop(); return MAIA_SDIO_IO; }
        if ((raw & INT_DATA_OVER) && (status & completion) &&
            !(descriptor[0] & (UINT32_C(1) << 31))) break;
    }
    if (poll == POLL_LIMIT) { (void)dma_stop(); return MAIA_SDIO_TIMEOUT; }
    fence();
    uint32_t moved = read32(HOST_TCBCNT);
    if (!dma_stop()) return MAIA_SDIO_IO;
    if (moved != transfer) return MAIA_SDIO_IO;
    if (write) return wait_not_busy();
    for (uint32_t i = 0U; i < bytes; ++i) buffer[i] = data[i];
    return MAIA_SDIO_OK;
}

static void configure_matrix_pin(unsigned gpio, unsigned signal, int input, int pullup) {
    modify(MAIA_ESP32P4_IO_MUX_GPIO_REG(gpio), IO_MUX_FIELD_MASK,
           MAIA_ESP32P4_IO_MUX_MCU_SEL_GPIO | (2UL << MAIA_ESP32P4_IO_MUX_FUN_DRV_SHIFT) |
               MAIA_ESP32P4_IO_MUX_FUN_IE | (pullup ? MAIA_ESP32P4_IO_MUX_FUN_WPU : 0U));
    modify(MAIA_ESP32P4_GPIO_PIN_REG(gpio), MAIA_ESP32P4_GPIO_PIN_PAD_DRIVER_OD, 0U);
    write32(MAIA_ESP32P4_GPIO_FUNC_OUT_SEL_REG(gpio), signal);
    if (input) write32(MAIA_ESP32P4_GPIO_FUNC_IN_SEL_REG(signal),
                       MAIA_ESP32P4_GPIO_SIG_IN_SEL | gpio);
}

static void drive_gpio(unsigned gpio, int level) {
    write32(level ? MAIA_ESP32P4_GPIO_OUT_W1TS_REG : MAIA_ESP32P4_GPIO_OUT_W1TC_REG,
            UINT32_C(1) << gpio);
    modify(MAIA_ESP32P4_IO_MUX_GPIO_REG(gpio), IO_MUX_FIELD_MASK,
           MAIA_ESP32P4_IO_MUX_MCU_SEL_GPIO | (2UL << MAIA_ESP32P4_IO_MUX_FUN_DRV_SHIFT) |
               MAIA_ESP32P4_IO_MUX_FUN_IE | MAIA_ESP32P4_IO_MUX_FUN_WPU);
    modify(MAIA_ESP32P4_GPIO_PIN_REG(gpio), MAIA_ESP32P4_GPIO_PIN_PAD_DRIVER_OD, 0U);
    write32(MAIA_ESP32P4_GPIO_FUNC_OUT_SEL_REG(gpio),
            MAIA_ESP32P4_GPIO_SIG_GPIO_OUT_IDX | MAIA_ESP32P4_GPIO_FUNC_OEN_SEL);
    write32(MAIA_ESP32P4_GPIO_ENABLE_W1TS_REG, UINT32_C(1) << gpio);
}

static void configure_pins(void) {
    configure_matrix_pin(PIN_CLK, SIG_CLK, 0, 0);
    configure_matrix_pin(PIN_CMD, SIG_CMD, 1, 1);
    configure_matrix_pin(PIN_D0, SIG_D0, 1, 1);
    configure_matrix_pin(PIN_D1, SIG_D0 + 1U, 1, 1);
    configure_matrix_pin(PIN_D2, SIG_D0 + 2U, 1, 1);
    /* D3 stays high until 4-bit mode so the C6 does not enter SPI mode. */
    write32(MAIA_ESP32P4_GPIO_FUNC_IN_SEL_REG(SIG_D3), MAIA_ESP32P4_GPIO_SIG_IN_SEL | PIN_D3);
    drive_gpio(PIN_D3, 1);
    write32(MAIA_ESP32P4_GPIO_FUNC_IN_SEL_REG(SIG_DETECT), MATRIX_CONST_ZERO);
    write32(MAIA_ESP32P4_GPIO_FUNC_IN_SEL_REG(SIG_INT), MATRIX_CONST_ONE);
    write32(MAIA_ESP32P4_GPIO_FUNC_IN_SEL_REG(SIG_WRITE_PROTECT), MATRIX_CONST_ZERO);
}

static maia_sdio_result_t set_card_clock(uint32_t divider) {
    modify(HOST_CLKENA, SLOT_CLOCK_ENABLE | SLOT_CLOCK_LOW_POWER, 0U);
    maia_sdio_result_t r = update_clock();
    if (r != MAIA_SDIO_OK) return r;
    modify(HOST_CLKSRC, 3U << 2, 1U << 2);
    modify(HOST_CLKDIV, 0xFFU << 8, divider << 8);
    r = update_clock();
    if (r != MAIA_SDIO_OK) return r;
    modify(HOST_CLKENA, SLOT_CLOCK_ENABLE | SLOT_CLOCK_LOW_POWER, SLOT_CLOCK_ENABLE);
    r = update_clock();
    if (r == MAIA_SDIO_OK) g_clock_div = divider;
    return r;
}

static maia_sdio_result_t prepare_host(void) {
    if (!(read32(CLOCK_SYS) & (1U << 14)) || (read32(HOST_RESET) & (1U << 28)))
        return MAIA_SDIO_HOST_STATE;
    if (!maia_tab5_sdmmc_slot0_owned()) {
        if ((read32(CLOCK_DIVIDER) & DIVIDER_MASK) != DIVIDER_VALUE) {
            modify(CLOCK_DIVIDER, DIVIDER_MASK, DIVIDER_VALUE);
            uint32_t divider = read32(CLOCK_DIVIDER);
            write32(CLOCK_DIVIDER, divider | (1U << 8));
            write32(CLOCK_DIVIDER, divider & ~(1U << 8));
            delay_us(10U);
        }
        if (!(read32(HOST_CLKENA) & 1U)) {
            write32(HOST_CTRL, read32(HOST_CTRL) | CTRL_RESET_ALL);
            unsigned poll;
            for (poll = 0U; poll < POLL_LIMIT && (read32(HOST_CTRL) & CTRL_RESET_ALL); ++poll) { }
            if (poll == POLL_LIMIT) return MAIA_SDIO_TIMEOUT;
            write32(HOST_INTMASK, 0U);
            write32(HOST_RINTSTS, UINT32_MAX);
        }
    }
    if ((read32(CLOCK_DIVIDER) & DIVIDER_MASK) != DIVIDER_VALUE) return MAIA_SDIO_HOST_STATE;
    write32(HOST_TMOUT, TIMEOUT_VALUE);
    return MAIA_SDIO_OK;
}

static int bus_lock(void) { return maia_tab5_sdmmc_bus_acquire(BUS_WAIT_MS); }
static void bus_unlock(void) { maia_tab5_sdmmc_bus_release(); }

/* Identification up to CMD7 at 400 kHz, 1-bit. Called with the bus held. */
static maia_sdio_result_t identify(maia_tab5_sdio_info_t *info) {
    maia_sdio_result_t r = set_card_clock(PROBE_CLKDIV);
    if (r != MAIA_SDIO_OK) return r;
    modify(HOST_CTYPE, SLOT_WIDTH_4 | SLOT_WIDTH_8, 0U);
    modify(HOST_UHS, (1U << 1) | (1U << 17), 0U);
    info->stage = 2U;
    delay_us(1000U);
    (void)cmd52(1, 0U, CCCR_IO_ABORT, 0x08U, NULL);
    r = send_command(0U | CMD_INITIALIZE, 0U, NULL, &info->raw_status);
    if (r != MAIA_SDIO_OK) return r;
    delay_us(2000U);
    uint32_t ocr = 0U;
    r = send_command(5U | CMD_WAIT_PREVIOUS | CMD_RESPONSE, 0U, &ocr, &info->raw_status);
    if (r != MAIA_SDIO_OK) return r;
    info->stage = 3U;
    info->ocr = ocr;
    info->functions = (uint8_t)((ocr >> 28) & 7U);
    if (info->functions == 0U) return MAIA_SDIO_RESPONSE;
    uint32_t argument = ocr & OCR_VOLTAGE_MASK;
    for (unsigned attempt = 0U; attempt < 100U; ++attempt) {
        info->cmd5_attempts = (uint8_t)(attempt + 1U);
        r = send_command(5U | CMD_WAIT_PREVIOUS | CMD_RESPONSE, argument, &ocr,
                         &info->raw_status);
        if (r != MAIA_SDIO_OK) return r;
        if (ocr & OCR_READY) break;
        delay_us(10000U);
    }
    if (!(ocr & OCR_READY)) return MAIA_SDIO_TIMEOUT;
    info->ocr = ocr;
    info->stage = 4U;
    uint32_t response = 0U;
    r = send_command(3U | CMD_WAIT_PREVIOUS | CMD_RESPONSE | CMD_RESPONSE_CRC, 0U,
                     &response, &info->raw_status);
    if (r != MAIA_SDIO_OK) return r;
    info->rca = (uint16_t)(response >> 16);
    r = send_command(7U | CMD_WAIT_PREVIOUS | CMD_RESPONSE | CMD_RESPONSE_CRC,
                     (uint32_t)info->rca << 16, &response, &info->raw_status);
    if (r != MAIA_SDIO_OK) return r;
    r = wait_not_busy();
    if (r == MAIA_SDIO_OK) info->stage = 5U;
    return r;
}

static maia_sdio_result_t configure_card(maia_tab5_sdio_info_t *info) {
    maia_sdio_result_t r = cmd52(0, 0U, CCCR_REVISION, 0U, &info->cccr_rev);
    if (r == MAIA_SDIO_OK) r = cmd52(0, 0U, CCCR_CARD_CAP, 0U, &info->card_cap);
    if (r == MAIA_SDIO_OK) r = cmd52(1, 0U, CCCR_IO_ENABLE, 0x02U, NULL);
    if (r != MAIA_SDIO_OK) return r;
    uint8_t ready = 0U;
    for (unsigned attempt = 0U; attempt < 100U && !(ready & 0x02U); ++attempt) {
        r = cmd52(0, 0U, CCCR_IO_READY, 0U, &ready);
        if (r != MAIA_SDIO_OK) return r;
        if (!(ready & 0x02U)) delay_us(10000U);
    }
    if (!(ready & 0x02U)) return MAIA_SDIO_NOT_READY;
    info->stage = 6U;
    r = cmd52(1, 0U, CCCR_INT_ENABLE, 0x03U, NULL);
    if (r != MAIA_SDIO_OK) return r;
    info->bus_width = 1U;
    if (!(info->card_cap & CCCR_CARD_CAP_LSC) || (info->card_cap & CCCR_CARD_CAP_4BLS)) {
        uint8_t width = 0U;
        r = cmd52(0, 0U, CCCR_BUS_WIDTH, 0U, &width);
        if (r == MAIA_SDIO_OK)
            r = cmd52(1, 0U, CCCR_BUS_WIDTH, (uint8_t)((width & ~3U) | 2U), NULL);
        if (r != MAIA_SDIO_OK) return r;
        modify(HOST_CTYPE, SLOT_WIDTH_4 | SLOT_WIDTH_8, SLOT_WIDTH_4);
        configure_matrix_pin(PIN_D3, SIG_D3, 1, 1);
        info->bus_width = 4U;
    }
    for (unsigned function = 0U; function <= 1U; ++function) {
        uint32_t fbr = 0x100U * function + FBR_BLOCK_SIZE_LOW;
        r = cmd52(1, 0U, fbr, MAIA_SDIO_BLOCK_BYTES & 0xFFU, NULL);
        if (r == MAIA_SDIO_OK)
            r = cmd52(1, 0U, fbr + 1U, (MAIA_SDIO_BLOCK_BYTES >> 8) & 0xFFU, NULL);
        if (r != MAIA_SDIO_OK) return r;
    }
    info->stage = 7U;
    r = set_card_clock(TRANSFER_CLKDIV);
    if (r != MAIA_SDIO_OK) return r;
    uint8_t cap = 0U;
    r = cmd52(0, 0U, CCCR_CARD_CAP, 0U, &cap);
    if (r != MAIA_SDIO_OK) return r;
    if (cap != info->card_cap) return MAIA_SDIO_RESPONSE;
    info->clock_khz = TRANSFER_CLKDIV ? BASE_CLOCK_KHZ / (2U * TRANSFER_CLKDIV)
                                      : BASE_CLOCK_KHZ;
    info->stage = 8U;
    return MAIA_SDIO_OK;
}

maia_sdio_result_t maia_tab5_sdio_init(maia_tab5_sdio_info_t *info) {
    if (info == NULL) return MAIA_SDIO_INVALID;
    memset(info, 0, sizeof(*info));
    g_ready = 0U;
    if (g_dma == NULL) {
        uint8_t *storage = maia_mem_alloc_aligned(DMA_STORAGE_BYTES, DMA_ALIGNMENT);
        if (storage == NULL) return MAIA_SDIO_NO_MEMORY;
        uintptr_t start = (uintptr_t)storage;
        if (start < DMA_SRAM_START || start + DMA_STORAGE_BYTES > DMA_SRAM_END ||
            maia_esp32p4_cache_writeback_invalidate((uint32_t)start, DMA_STORAGE_BYTES) != 0) {
            (void)maia_mem_free(storage);
            return MAIA_SDIO_NO_MEMORY;
        }
        g_dma = storage;
    }

    drive_gpio(PIN_RESET, 0);
    delay_ms(20U);
    drive_gpio(PIN_RESET, 1);
    info->stage = 1U;
    delay_ms(300U);

    maia_sdio_result_t r = MAIA_SDIO_TIMEOUT;
    for (unsigned attempt = 0U; attempt < 20U; ++attempt) {
        if (!bus_lock()) return MAIA_SDIO_BUSY;
        r = prepare_host();
        if (r == MAIA_SDIO_OK) {
            configure_pins();
            r = identify(info);
        }
        if (r == MAIA_SDIO_OK) r = configure_card(info);
        bus_unlock();
        if (r == MAIA_SDIO_OK || r == MAIA_SDIO_HOST_STATE) break;
        delay_ms(100U);
    }
    if (r == MAIA_SDIO_OK) g_ready = 1U;
    return r;
}

maia_sdio_result_t maia_tab5_sdio_read_byte(unsigned function, uint32_t address,
                                            uint8_t *value) {
    if (!g_ready || value == NULL) return MAIA_SDIO_NOT_READY;
    if (!bus_lock()) return MAIA_SDIO_BUSY;
    maia_sdio_result_t r = cmd52(0, function, address, 0U, value);
    bus_unlock();
    return r;
}

maia_sdio_result_t maia_tab5_sdio_write_byte(unsigned function, uint32_t address,
                                             uint8_t value) {
    if (!g_ready) return MAIA_SDIO_NOT_READY;
    if (!bus_lock()) return MAIA_SDIO_BUSY;
    maia_sdio_result_t r = cmd52(1, function, address, value, NULL);
    bus_unlock();
    return r;
}

static maia_sdio_result_t transfer(int write, unsigned function, uint32_t address,
                                   uint8_t *buffer, size_t length) {
    if (!g_ready) return MAIA_SDIO_NOT_READY;
    if (buffer == NULL || length == 0U) return MAIA_SDIO_INVALID;
    if (!bus_lock()) return MAIA_SDIO_BUSY;
    maia_sdio_result_t r = MAIA_SDIO_OK;
    while (length > 0U && r == MAIA_SDIO_OK) {
        uint32_t chunk;
        int block_mode = length >= MAIA_SDIO_BLOCK_BYTES;
        if (block_mode) {
            chunk = (uint32_t)(length < MAIA_SDIO_MAX_TRANSFER ? length : MAIA_SDIO_MAX_TRANSFER);
            chunk -= chunk % MAIA_SDIO_BLOCK_BYTES;
        } else {
            chunk = (uint32_t)length;
        }
        r = cmd53(write, function, address, buffer, chunk, block_mode);
        buffer += chunk;
        address += chunk;
        length -= chunk;
    }
    bus_unlock();
    return r;
}

maia_sdio_result_t maia_tab5_sdio_read(unsigned function, uint32_t address,
                                       void *buffer, size_t length) {
    return transfer(0, function, address, (uint8_t *)buffer, length);
}

maia_sdio_result_t maia_tab5_sdio_write(unsigned function, uint32_t address,
                                        const void *buffer, size_t length) {
    return transfer(1, function, address, (uint8_t *)(uintptr_t)buffer, length);
}

int maia_tab5_sdio_take_irq(void) {
    if (!(read32(HOST_RINTSTS) & MAIA_TAB5_SDIO_MASK_SLOT1_IRQ)) return 0;
    write32(HOST_RINTSTS, MAIA_TAB5_SDIO_MASK_SLOT1_IRQ);
    return 1;
}

maia_sdio_result_t maia_tab5_sdio_irq_enable(int enabled) {
    if (!g_ready) return MAIA_SDIO_NOT_READY;
    if (!bus_lock()) return MAIA_SDIO_BUSY;
    maia_tab5_sdio_irq_control_t current = {
        .host_ctrl = read32(HOST_CTRL),
        .host_intmask = read32(HOST_INTMASK),
        .owns_global_enable = g_sdio_irq_owns_global_enable
    };
    maia_tab5_sdio_irq_control_t updated =
        maia_tab5_sdio_irq_control_update(current, enabled);
    write32(HOST_INTMASK, updated.host_intmask);
    if (updated.host_ctrl != current.host_ctrl)
        write32(HOST_CTRL, updated.host_ctrl);
    g_sdio_irq_owns_global_enable = updated.owns_global_enable;
    maia_sdio_result_t result =
        read32(HOST_INTMASK) == updated.host_intmask &&
        (read32(HOST_CTRL) & MAIA_TAB5_SDIO_CTRL_GLOBAL_IRQ) ==
            (updated.host_ctrl & MAIA_TAB5_SDIO_CTRL_GLOBAL_IRQ)
        ? MAIA_SDIO_OK : MAIA_SDIO_HOST_STATE;
    bus_unlock();
    return result;
}

#if defined(MAIA_DIAGNOSTIC_C6_IRQ_ONLY) || defined(MAIA_DIAGNOSTIC_C6_IRQ_TRACE)
maia_sdio_result_t maia_tab5_sdio_irq_diagnostic_snapshot(
    maia_tab5_sdio_irq_diagnostic_t *snapshot) {
    if (snapshot == NULL) return MAIA_SDIO_INVALID;
    if (!g_ready) return MAIA_SDIO_NOT_READY;
    if (!bus_lock()) return MAIA_SDIO_BUSY;
    snapshot->host_ctrl = read32(HOST_CTRL);
    snapshot->host_intmask = read32(HOST_INTMASK);
    snapshot->host_rintsts_before = read32(HOST_RINTSTS);
    maia_sdio_result_t result =
        cmd52(0, 0U, CCCR_INT_ENABLE, 0U, &snapshot->cccr_int_enable);
    snapshot->host_rintsts_after = read32(HOST_RINTSTS);
    bus_unlock();
    return result;
}
#endif
