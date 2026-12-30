// SPDX-License-Identifier: GPL-2.0-only
/*
 * azera_hg.c — Mainline U-Boot Board Support for 2013 Hyundai Azera HG
 * (HACO Gen2.0 / TI OMAP3530, 256 MiB LPDDR, 8-bit moviNAND on HSMMC1).
 *
 * Chainloaded at PA 0x80008000 by azera-uboot-eboot.bin (Zero-Brick Stage-2)
 * so stock XLDR (sec 0x0000..0x00FF) remains 100% untouched.
 */

#include <common.h>
#include <command.h>
#include <cpu_func.h>
#include <dm.h>
#include <env.h>
#include <init.h>
#include <log.h>
#include <mmc.h>
#include <twl4030.h>
#include <linux/usb/musb.h>
#include <asm/global_data.h>
#include <asm/gpio.h>
#include <asm/io.h>
#include <asm/mach-types.h>
#include <asm/omap_mmc.h>
#include <asm/omap_musb.h>
#include <asm/arch/mem.h>
#include <asm/arch/mmc_host_def.h>
#include <asm/arch/mux.h>
#include <asm/arch/sys_proto.h>

#include "azera_hg.h"

DECLARE_GLOBAL_DATA_PTR;

/* Verified Azera SDRAM geometry: 256 MiB contiguous @ 0x80000000..0x90000000 */
#define AZERA_SDRAM_BASE            0x80000000UL
#define AZERA_SDRAM_SIZE            0x10000000UL
#define AZERA_EBOOT_LOAD_PA         0x87E00000UL
#define AZERA_GOLDEN_STAGE_PA       0x82000000UL
#define AZERA_EBOOT_SLOT_BYTES      0x00040000UL

int board_init(void)
{
	/* GPMC already configured by stock XLDR for external quad-UART / LAN */
	gpmc_init();

	/* Boot parameter address in SDRAM */
	gd->bd->bi_boot_params = AZERA_SDRAM_BASE + 0x100;

	return 0;
}

int dram_init(void)
{
	gd->ram_size = AZERA_SDRAM_SIZE;
	return 0;
}

int dram_init_banksize(void)
{
	gd->bd->bi_dram[0].start = AZERA_SDRAM_BASE;
	gd->bd->bi_dram[0].size = AZERA_SDRAM_SIZE;
	return 0;
}

void set_muxconf_regs(void)
{
	MUX_AZERA_HG();
}

#if CONFIG_IS_ENABLED(USB_MUSB_OMAP2PLUS)
static struct musb_hdrc_config azera_musb_config = {
	.multipoint     = 1,
	.dyn_fifo       = 1,
	.num_eps        = 16,
	.ram_bits       = 12,
};

static struct omap_musb_board_data azera_musb_board_data = {
	.interface_type = MUSB_INTERFACE_ULPI,
};

static struct musb_hdrc_platform_data azera_musb_plat = {
	.mode           = MUSB_OTG,
	.config         = &azera_musb_config,
	.power          = 100,
	.platform_ops   = &omap2430_ops,
	.board_data     = &azera_musb_board_data,
};
#endif

int misc_init_r(void)
{
#ifdef CONFIG_TWL4030_POWER
	twl4030_power_init();
#endif

#if CONFIG_IS_ENABLED(USB_MUSB_OMAP2PLUS)
	musb_register(&azera_musb_plat, &azera_musb_board_data,
		      (void *)MUSB_BASE);
#endif

	/* Check hardware force-recovery strap (GPIO_2 / sys_boot0) */
	if (gpio_request(AZERA_GPIO_FORCE_RECOVERY, "force_recovery") == 0) {
		gpio_direction_input(AZERA_GPIO_FORCE_RECOVERY);
		if (gpio_get_value(AZERA_GPIO_FORCE_RECOVERY) == 1) {
			printf("Azera HG: GPIO_2 (sys_boot0) HIGH -> forcing recovery mode!\n");
			env_set("bootcmd", "run boot_golden_eboot");
		}
		gpio_free(AZERA_GPIO_FORCE_RECOVERY);
	}

	/* Indicate normal boot on GPIO_42 (matches stock ebootinand) */
	if (gpio_request(AZERA_GPIO_BOOT_INDICATOR, "boot_indicator") == 0) {
		gpio_direction_output(AZERA_GPIO_BOOT_INDICATOR, 1);
		gpio_free(AZERA_GPIO_BOOT_INDICATOR);
	}

	omap_die_id_display();
	return 0;
}

#if !CONFIG_IS_ENABLED(DM_MMC)
int board_mmc_init(struct bd_info *bis)
{
	return omap_mmc_init(0, 0, 0, -1, -1);
}
#endif

/* Custom U-Boot command: `azera_golden` — bounce cleanly into preserved
 * 256 KiB Golden Stock Hyundai EBOOT @ moviNAND sector 0x0900 (0x120000). */
static int do_azera_golden(struct cmd_tbl *cmdtp, int flag, int argc,
			   char *const argv[])
{
	struct mmc *mmc;
	u32 nblk = AZERA_EBOOT_SLOT_BYTES / 512;
	u32 vec0;

	mmc = find_mmc_device(0);
	if (!mmc || mmc_init(mmc)) {
		printf("Azera HG: HSMMC1 moviNAND init failed\n");
		return CMD_RET_FAILURE;
	}

	printf("Azera HG: Loading Golden Stock EBOOT (sec 0x%x, %u blks) -> 0x%lx...\n",
	       CONFIG_AZERA_HG_GOLDEN_EBOOT_SEC, nblk, AZERA_EBOOT_LOAD_PA);

	if (blk_dread(mmc_get_blk_desc(mmc), CONFIG_AZERA_HG_GOLDEN_EBOOT_SEC,
		      nblk, (void *)AZERA_EBOOT_LOAD_PA) != nblk) {
		printf("Azera HG: Failed reading Golden Stock EBOOT\n");
		return CMD_RET_FAILURE;
	}

	vec0 = readl(AZERA_EBOOT_LOAD_PA);
	if ((vec0 & 0xFF000000U) != 0xEA000000U) {
		printf("Azera HG: Invalid Golden EBOOT vector 0x%08x\n", vec0);
		return CMD_RET_FAILURE;
	}

	printf("Azera HG: Jumping to Golden Stock EBOOT @ 0x%lx\n",
	       AZERA_EBOOT_LOAD_PA);
	cleanup_before_linux();
	((void (*)(void))AZERA_EBOOT_LOAD_PA)();
	return 0;
}

U_BOOT_CMD(
	azera_golden, 1, 0, do_azera_golden,
	"Chainload preserved Golden Stock Hyundai EBOOT (moviNAND sec 0x0900)",
	""
);
