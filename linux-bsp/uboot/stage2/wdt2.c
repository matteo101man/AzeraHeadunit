/* SPDX-License-Identifier: GPL-2.0-only
 *
 * wdt2.c — OMAP3530 Watchdog Timer2 (0x48314000, 32.768 kHz) Driver
 * Verified stop sequence matches stock xldrinand PlatformSetup (0x40208E68).
 */
#include "omap3_hw.h"

#define WDT2_TIMEOUT 100000U

static uint32_t g_wdt_tgr = 0x12345678U;

static void wdt2_wait_wwps(void) {
    uint32_t t;
    for (t = 0; t < WDT2_TIMEOUT; t++) {
        if (mmio_read32(OMAP3_WDT2_BASE + WDT_WWPS) == 0U) {
            return;
        }
    }
}

void wdt2_disarm(void) {
    /* TI OMAP3530 WDT2 disable sequence: WSPR = 0xAAAA -> WWPS=0 -> WSPR = 0x5555 -> WWPS=0 */
    mmio_write32(OMAP3_WDT2_BASE + WDT_WSPR, 0x0000AAAAU);
    wdt2_wait_wwps();
    mmio_write32(OMAP3_WDT2_BASE + WDT_WSPR, 0x00005555U);
    wdt2_wait_wwps();
}

void wdt2_arm_seconds(uint32_t seconds) {
    if (seconds == 0U) {
        seconds = 30U;
    }
    if (seconds > 120U) {
        seconds = 120U;
    }

    wdt2_disarm();

    /* Prescaler = 1 (32,768 Hz direct) */
    mmio_write32(OMAP3_WDT2_BASE + WDT_WCLR, 0x00000000U);
    wdt2_wait_wwps();

    /* Overflow occurs when WCRR wraps from 0xFFFFFFFF -> 0x00000000 */
    uint32_t ticks = seconds * 32768U;
    uint32_t reload = (0xFFFFFFFFU - ticks) + 1U;

    mmio_write32(OMAP3_WDT2_BASE + WDT_WLDR, reload);
    wdt2_wait_wwps();

    mmio_write32(OMAP3_WDT2_BASE + WDT_WCRR, reload);
    wdt2_wait_wwps();

    /* Trigger reload */
    g_wdt_tgr ^= 0x5A5A5A5AU;
    mmio_write32(OMAP3_WDT2_BASE + WDT_WTGR, g_wdt_tgr);
    wdt2_wait_wwps();

    /* TI OMAP3530 WDT2 enable sequence: WSPR = 0xBBBB -> WWPS=0 -> WSPR = 0x4444 -> WWPS=0 */
    mmio_write32(OMAP3_WDT2_BASE + WDT_WSPR, 0x0000BBBBU);
    wdt2_wait_wwps();
    mmio_write32(OMAP3_WDT2_BASE + WDT_WSPR, 0x00004444U);
    wdt2_wait_wwps();
}
