/* SPDX-License-Identifier: GPL-2.0-only
 *
 * azera_hg.h — Verified OMAP3530 Pinmux & Board Definitions for
 * 2013 Hyundai Azera HG (HACO Gen2.0) Headunit.
 *
 * PADCONF register values extracted via Unicorn ARMv7 execution of stock
 * xldrinand, ebootinand, and nk.exe (see native-firmware/docs/padconf-pinmux.json).
 */
#ifndef _HYUNDAI_AZERA_HG_BOARD_H_
#define _HYUNDAI_AZERA_HG_BOARD_H_

#include <asm/arch/mux.h>

/* Authoritative active boot-stage PADCONF subset for U-Boot peripherals
 * (HSMMC1 8-bit moviNAND, UART3 console, UART1 MICOM, MUSB0 ULPI, I2C1/I2C4,
 *  GPIO_2 recovery input, GPIO_42 EBOOT/USBFn indicator, SYS_NIRQ PMIC IRQ). */
#define MUX_AZERA_HG() \
	/* HSMMC1 (moviNAND eMMC 8-bit, feedback clk + DAT7 input-enabled) */ \
	MUX_VAL(CP(MMC1_CLK),       (IEN  | PTU | EN  | M0)) /* 0x0118 */ \
	MUX_VAL(CP(MMC1_CMD),       (IEN  | PTU | EN  | M0)) /* 0x0118 */ \
	MUX_VAL(CP(MMC1_DAT0),      (IEN  | PTU | EN  | M0)) /* 0x0118 */ \
	MUX_VAL(CP(MMC1_DAT1),      (IEN  | PTU | EN  | M0)) /* 0x0118 */ \
	MUX_VAL(CP(MMC1_DAT2),      (IEN  | PTU | EN  | M0)) /* 0x0118 */ \
	MUX_VAL(CP(MMC1_DAT3),      (IEN  | PTU | EN  | M0)) /* 0x0118 */ \
	MUX_VAL(CP(MMC1_DAT4),      (IEN  | PTU | EN  | M0)) /* 0x0118 */ \
	MUX_VAL(CP(MMC1_DAT5),      (IEN  | PTU | EN  | M0)) /* 0x0118 */ \
	MUX_VAL(CP(MMC1_DAT6),      (IEN  | PTU | EN  | M0)) /* 0x0118 */ \
	MUX_VAL(CP(MMC1_DAT7),      (IEN  | PTU | EN  | M0)) /* 0x0118 */ \
	/* UART3 (115200 8N1 debug/rescue console) */ \
	MUX_VAL(CP(UART3_RX_IRRX),  (IEN  | PTU | EN  | M0)) /* 0x0118 */ \
	MUX_VAL(CP(UART3_TX_IRTX),  (IDIS | PTD | DIS | M0)) /* 0x0000 */ \
	/* UART1 (2-wire MICOM bus) */ \
	MUX_VAL(CP(UART1_TX),       (IDIS | PTD | DIS | M0)) /* 0x0000 */ \
	MUX_VAL(CP(UART1_RX),       (IEN  | PTU | EN  | M0)) /* 0x0118 */ \
	/* MUSB OTG (HSUSB0 12-pin ULPI) */ \
	MUX_VAL(CP(HSUSB0_CLK),     (IEN  | PTD | DIS | M0)) /* 0x0100 */ \
	MUX_VAL(CP(HSUSB0_STP),     (IDIS | PTU | EN  | M0)) /* 0x0018 */ \
	MUX_VAL(CP(HSUSB0_DIR),     (IEN  | PTD | DIS | M0)) /* 0x0100 */ \
	MUX_VAL(CP(HSUSB0_NXT),     (IEN  | PTD | DIS | M0)) /* 0x0100 */ \
	MUX_VAL(CP(HSUSB0_DATA0),   (IEN  | PTD | DIS | M0)) /* 0x0100 */ \
	MUX_VAL(CP(HSUSB0_DATA1),   (IEN  | PTD | DIS | M0)) /* 0x0100 */ \
	MUX_VAL(CP(HSUSB0_DATA2),   (IEN  | PTD | DIS | M0)) /* 0x0100 */ \
	MUX_VAL(CP(HSUSB0_DATA3),   (IEN  | PTD | DIS | M0)) /* 0x0100 */ \
	MUX_VAL(CP(HSUSB0_DATA4),   (IEN  | PTD | DIS | M0)) /* 0x0100 */ \
	MUX_VAL(CP(HSUSB0_DATA5),   (IEN  | PTD | DIS | M0)) /* 0x0100 */ \
	MUX_VAL(CP(HSUSB0_DATA6),   (IEN  | PTD | DIS | M0)) /* 0x0100 */ \
	MUX_VAL(CP(HSUSB0_DATA7),   (IEN  | PTD | DIS | M0)) /* 0x0100 */ \
	/* I2C1 & I2C4 (TWL4030 PMIC) */ \
	MUX_VAL(CP(I2C1_SCL),       (IEN  | PTD | DIS | M0)) /* 0x0100 */ \
	MUX_VAL(CP(I2C1_SDA),       (IEN  | PTD | DIS | M0)) /* 0x0100 */ \
	MUX_VAL(CP(I2C4_SCL),       (IEN  | PTD | DIS | M0)) /* 0x0100 */ \
	MUX_VAL(CP(I2C4_SDA),       (IEN  | PTD | DIS | M0)) /* 0x0100 */ \
	/* Board Control GPIOs */ \
	MUX_VAL(CP(GPMC_A9),        (IDIS | PTD | EN  | M4)) /* GPIO_42 = 0x000c */ \
	MUX_VAL(CP(SYS_BOOT0),      (IEN  | PTD | EN  | M4)) /* GPIO_2  = 0x010c */ \
	MUX_VAL(CP(SYS_NIRQ),       (IEN  | PTU | EN  | M4)) /* TWL4030 IRQ */

/* Key Azera board GPIOs (verified from ebootinand & AutoStartUp.exe) */
#define AZERA_GPIO_FORCE_RECOVERY   2   /* sys_boot0: HIGH = force recovery */
#define AZERA_GPIO_BOOT_INDICATOR   42  /* gpmc_a9: HIGH = flash boot, LOW = USBFn */
#define AZERA_GPIO_PARROT_BT_RST    92  /* gpio3[28]: Parrot CK5050P reset */

#endif /* _HYUNDAI_AZERA_HG_BOARD_H_ */
