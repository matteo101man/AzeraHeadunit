/* SPDX-License-Identifier: GPL-2.0-only
 *
 * hyundai_azera_hg.h — Mainline U-Boot Board Configuration Header for
 * 2013 Hyundai Azera HG (HACO Gen2.0, TI OMAP3530).
 */
#ifndef __CONFIG_HYUNDAI_AZERA_HG_H
#define __CONFIG_HYUNDAI_AZERA_HG_H

#include <configs/ti_omap3_common.h>

/* 256 MiB LPDDR @ 0x80000000..0x90000000 */
#define CFG_SYS_SDRAM_BASE          0x80000000
#define CFG_SYS_INIT_RAM_ADDR       0x4020F800
#define CFG_SYS_INIT_RAM_SIZE       0x800

/* OMAP3530 UART3 (0x49020000, 48 MHz clock -> 115200 8N1) */
#define CFG_SYS_NS16550_COM3        OMAP34XX_UART3
#define CFG_SYS_NS16550_CLK         48000000

/* Verified moviNAND Dual-OS Sector Map (from azera_flash_layout.h) */
#define AZERA_LOADADDR_ZIMAGE       "0x80008000"
#define AZERA_LOADADDR_DTB          "0x81000000"
#define AZERA_LOADADDR_FIT          "0x82000000"

#define CFG_EXTRA_ENV_SETTINGS \
	"console=ttyO2,115200n8\0" \
	"bootlimit=3\0" \
	"kernel_addr_r=" AZERA_LOADADDR_ZIMAGE "\0" \
	"fdt_addr_r=" AZERA_LOADADDR_DTB "\0" \
	"fit_addr_r=" AZERA_LOADADDR_FIT "\0" \
	"fdtfile=omap3-hyundai-azera-hg.dtb\0" \
	"mmcdev=0\0" \
	"mmcroot=/dev/mmcblk0p2 rootwait rw\0" \
	"bootargs_base=console=ttyO2,115200n8 earlycon rootwait\0" \
	"set_bootargs=setenv bootargs ${bootargs_base} root=${mmcroot}\0" \
	"boot_linux_usb=" \
		"usb start; " \
		"if fatload usb 0:1 ${fit_addr_r} azera-linux.itb; then " \
			"run set_bootargs; bootm ${fit_addr_r}; " \
		"elif fatload usb 0:1 ${kernel_addr_r} zImage && " \
		     "fatload usb 0:1 ${fdt_addr_r} ${fdtfile}; then " \
			"run set_bootargs; bootz ${kernel_addr_r} - ${fdt_addr_r}; " \
		"fi\0" \
	"boot_linux_a=" \
		"echo [Azera] Booting Linux Slot A (moviNAND sec 0x10000)...; " \
		"mmc dev ${mmcdev}; " \
		"mmc read ${fit_addr_r} 0x10001 0x4000; " \
		"run set_bootargs; " \
		"bootm ${fit_addr_r}\0" \
	"boot_linux_b=" \
		"echo [Azera] Booting Linux Slot B (moviNAND sec 0x18000)...; " \
		"mmc dev ${mmcdev}; " \
		"mmc read ${fit_addr_r} 0x18001 0x4000; " \
		"run set_bootargs; " \
		"bootm ${fit_addr_r}\0" \
	"boot_golden_eboot=" \
		"echo [Azera] Failing back to Golden Stock Hyundai EBOOT (sec 0x0900)...; " \
		"azera_golden\0" \
	"altbootcmd=" \
		"echo [Azera] BOOTLIMIT REACHED -> Auto-fallback to Golden Stock EBOOT; " \
		"run boot_golden_eboot\0" \
	"azera_bootcmd=" \
		"run boot_linux_usb; " \
		"run boot_linux_a; " \
		"run boot_linux_b; " \
		"run boot_golden_eboot\0"

#endif /* __CONFIG_HYUNDAI_AZERA_HG_H */
