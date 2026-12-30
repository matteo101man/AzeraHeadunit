/* SPDX-License-Identifier: GPL-2.0-only
 *
 * uart3.c — OMAP3530 UART3 (0x49020000, 115200 8N1) Bare-Metal Console Driver
 * Matches stock Azera ebootinand OEMDebugInit (0x87E10D50) register sequence.
 */
#include "omap3_hw.h"

#define UART3_TIMEOUT 200000U

void uart3_init(void) {
    uint32_t t;

    /* Soft-reset UART3 (matches ebootinand!0x87E10D64..0x87E10D74) */
    mmio_write8(OMAP3_UART3_BASE + UART_SYSC, UART_SYSC_SOFTRESET);
    for (t = 0; t < UART3_TIMEOUT; t++) {
        if (mmio_read8(OMAP3_UART3_BASE + UART_SYSS) & UART_SYSS_RESETDONE) {
            break;
        }
    }

    /* 48 MHz / (16 * 26) = 115,385 bps (DLL=0x1A, DLH=0x00) */
    mmio_write8(OMAP3_UART3_BASE + UART_LCR, 0x80U);
    mmio_write8(OMAP3_UART3_BASE + UART_DLL, 0x1AU);
    mmio_write8(OMAP3_UART3_BASE + UART_DLH, 0x00U);

    /* 8N1, FIFO enabled, IRQs off, DTR+RTS asserted, UART 16x mode */
    mmio_write8(OMAP3_UART3_BASE + UART_LCR, 0x03U);
    mmio_write8(OMAP3_UART3_BASE + UART_FCR, 0x01U);
    mmio_write8(OMAP3_UART3_BASE + UART_IER, 0x00U);
    mmio_write8(OMAP3_UART3_BASE + UART_MCR, 0x03U);
    mmio_write8(OMAP3_UART3_BASE + UART_MDR1, 0x00U);
}

static void uart3_putc_raw(char c) {
    uint32_t t;
    for (t = 0; t < UART3_TIMEOUT; t++) {
        if ((mmio_read8(OMAP3_UART3_BASE + UART_SSR) & UART_SSR_TX_FIFO_FULL) == 0U) {
            break;
        }
    }
    mmio_write8(OMAP3_UART3_BASE + UART_THR, (uint8_t)c);
}

void uart3_putc(char c) {
    if (c == '\n') {
        uart3_putc_raw('\r');
    }
    uart3_putc_raw(c);
}

void uart3_puts(const char *s) {
    while (*s != '\0') {
        uart3_putc(*s++);
    }
}

void uart3_put_hex32(uint32_t v) {
    static const char hex[] = "0123456789ABCDEF";
    int shift;
    uart3_puts("0x");
    for (shift = 28; shift >= 0; shift -= 4) {
        uart3_putc_raw(hex[(v >> shift) & 0xFU]);
    }
}

void uart3_put_dec(uint32_t v) {
    char buf[12];
    int n = 0;
    if (v == 0U) {
        uart3_putc_raw('0');
        return;
    }
    while (v > 0U && n < 10) {
        /* Avoid __aeabi_uidivmod by using simple base-10 subtraction */
        uint32_t q = 0U;
        uint32_t rem = v;
        static const uint32_t p10[] = {
            1000000000U, 100000000U, 10000000U, 1000000U, 100000U,
            10000U, 1000U, 100U, 10U
        };
        int i;
        for (i = 0; i < 9; i++) {
            uint32_t d = 0U;
            while (rem >= p10[i]) {
                rem -= p10[i];
                d++;
            }
            if (d > 0U || q > 0U) {
                buf[n++] = (char)('0' + d);
                q = 1U;
            }
        }
        buf[n++] = (char)('0' + rem);
        break;
    }
    for (int i = 0; i < n; i++) {
        uart3_putc_raw(buf[i]);
    }
}

void uart3_flush_tx(void) {
    uint32_t t;
    for (t = 0; t < UART3_TIMEOUT; t++) {
        if (mmio_read8(OMAP3_UART3_BASE + UART_LSR) & UART_LSR_TX_SR_E) {
            break;
        }
    }
}

int uart3_try_getc(void) {
    uint8_t lsr = mmio_read8(OMAP3_UART3_BASE + UART_LSR);
    if ((lsr & UART_LSR_RX_FIFO_E) == 0U) {
        return -1;
    }
    uint8_t ch = mmio_read8(OMAP3_UART3_BASE + UART_RHR);
    if (lsr & UART_LSR_ERR_MASK) {
        return -1;
    }
    return (int)ch;
}
