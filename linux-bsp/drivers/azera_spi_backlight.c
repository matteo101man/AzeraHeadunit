// SPDX-License-Identifier: GPL-2.0-only
/*
 * Clean-room Linux Backlight & LCD Micom SPI Driver for 2013 Hyundai Azera HG
 *
 * Hardware interface verified from OEM ddi.dll (OMAP3530):
 *   - Bus:      OMAP3530 McSPI1 (0x48098000), Channel 3 (CS3 active-low)
 *   - SPI cfg:  Mode 0 (CPOL=0, CPHA=0), 32-bit word, ~23.4 kHz (CLKD=11)
 *   - IRQ:      GPIO118 (gpio4[22]), falling-edge triggered (gpio.dll mode 5)
 *
 * Verified 32-bit SPI wire protocol (MSB-first):
 *   TX 0x300000VV : Set backlight brightness (VV = 0x00..0xFF)
 *   TX 0x10000000 : Query backlight brightness -> GPIO118 -> TX 0x80000000 -> RX 0x200000VV
 *   TX 0x11000000 : Query LCD Micom version    -> GPIO118 -> TX 0x80000000 -> RX 0x12YYMMDD
 *   TX 0x13000000 : Query LCD Handler version  -> GPIO118 -> TX 0x80000000 -> RX 0x14YYMMDD
 *   TX 0x400000VV : Panel control command (ExtEscape 0x18A98)
 *   TX 0x80000000 : Clock out pending reply / unsolicited touch packet on GPIO118 IRQ
 *   RX 0xC1xxxxxx : Unsolicited touch pen-down packet (forwarded to touch handler)
 *   RX 0xC0xxxxxx : Unsolicited touch pen-up packet   (forwarded to touch handler)
 *
 * Hardware verification TODOs [HW-VERIFY]:
 *   - Confirm whether brightness=0 completely disables LED driver or sets minimum dim.
 *   - Confirm whether power blanking (FB_BLANK_POWERDOWN) requires 0x400000xx cmd.
 *   - Confirm 32-bit native word endianness vs byte-swapped transfer on mainline spi-omap2-mcspi.
 */

#include <linux/backlight.h>
#include <linux/completion.h>
#include <linux/interrupt.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/spi/spi.h>

#define AZERA_BL_MAX_BRIGHTNESS		255
#define AZERA_BL_DEFAULT_BRIGHTNESS	128
#define AZERA_BL_REPLY_TIMEOUT_MS	1000

/* Verified 32-bit Digen LCD Micom command opcodes (ddi.dll 0xC08E3BBC..0xC08E5000) */
#define DIGEN_CMD_GET_BRIGHTNESS	0x10000000U
#define DIGEN_CMD_GET_MICOM_VER		0x11000000U
#define DIGEN_CMD_GET_HANDLER_VER	0x13000000U
#define DIGEN_CMD_SET_BRIGHTNESS	0x30000000U
#define DIGEN_CMD_PANEL_CTRL		0x40000000U
#define DIGEN_CMD_POLL_REPLY		0x80000000U

#define DIGEN_RSP_MASK			0xFF000000U
#define DIGEN_RSP_MICOM_VER		0x12000000U
#define DIGEN_RSP_HANDLER_VER		0x14000000U
#define DIGEN_RSP_BRIGHTNESS		0x20000000U
#define DIGEN_RSP_TOUCH_UP		0xC0000000U
#define DIGEN_RSP_TOUCH_DOWN		0xC1000000U

typedef void (*azera_digen_touch_cb_t)(void *ctx, u32 packet);

struct azera_spi_backlight {
	struct spi_device *spi;
	struct backlight_device *bl;
	struct platform_device *touch_pdev;
	struct mutex xfer_lock;

	struct completion bright_done;
	u8 last_brightness;

	struct completion micom_ver_done;
	u32 micom_ver_raw;

	struct completion handler_ver_done;
	u32 handler_ver_raw;

	/* Optional touch consumer registered on the same physical SPI1 ch3 slave */
	spinlock_t cb_lock;
	azera_digen_touch_cb_t touch_cb;
	void *touch_ctx;
};

static struct azera_spi_backlight *g_digen_host;

/*
 * Allows azera_digen_touch.c to subscribe to 0xC0/0xC1 packets arriving on the
 * shared McSPI1 ch3 + GPIO118 Digen LCD Micom link without contending for CS3.
 */
int azera_digen_register_touch_cb(azera_digen_touch_cb_t cb, void *ctx)
{
	unsigned long flags;

	if (!g_digen_host)
		return -EPROBE_DEFER;

	spin_lock_irqsave(&g_digen_host->cb_lock, flags);
	g_digen_host->touch_cb = cb;
	g_digen_host->touch_ctx = ctx;
	spin_unlock_irqrestore(&g_digen_host->cb_lock, flags);
	return 0;
}
EXPORT_SYMBOL_GPL(azera_digen_register_touch_cb);

void azera_digen_unregister_touch_cb(void)
{
	unsigned long flags;

	if (!g_digen_host)
		return;

	spin_lock_irqsave(&g_digen_host->cb_lock, flags);
	g_digen_host->touch_cb = NULL;
	g_digen_host->touch_ctx = NULL;
	spin_unlock_irqrestore(&g_digen_host->cb_lock, flags);
}
EXPORT_SYMBOL_GPL(azera_digen_unregister_touch_cb);

static int azera_digen_xfer32(struct azera_spi_backlight *ctx, u32 tx_word,
			      u32 *rx_word)
{
	u32 tx = tx_word;
	u32 rx = 0;
	struct spi_transfer xfer = {
		.tx_buf = &tx,
		.rx_buf = &rx,
		.len = sizeof(u32),
		.bits_per_word = 32,
	};
	int ret;

	/*
	 * Note [HW-VERIFY]: On little-endian ARMv7, spi-omap2-mcspi shifts a
	 * 32-bit word directly out of MCSPI_TX3 MSB-first (matching ddi.dll
	 * `str r1, [mcspi, #0x74]` at 0xC08E3B48). Verify bit/byte order on unit.
	 */
	mutex_lock(&ctx->xfer_lock);
	ret = spi_sync_transfer(ctx->spi, &xfer, 1);
	mutex_unlock(&ctx->xfer_lock);

	if (!ret && rx_word)
		*rx_word = rx;

	return ret;
}

static irqreturn_t azera_digen_irq_thread(int irq, void *dev_id)
{
	struct azera_spi_backlight *ctx = dev_id;
	azera_digen_touch_cb_t cb;
	void *cb_ctx;
	unsigned long flags;
	u32 rx = 0;
	int ret;

	/*
	 * Matches ddi.dll Spi1RxThread (0xC08E3BE4): upon GPIO118 falling edge,
	 * clock 0x80000000 to shift in the 32-bit packet queued by LCD Micom.
	 */
	ret = azera_digen_xfer32(ctx, DIGEN_CMD_POLL_REPLY, &rx);
	if (ret) {
		dev_err_ratelimited(&ctx->spi->dev,
				    "SPI1 ch3 poll transfer failed: %d\n", ret);
		return IRQ_HANDLED;
	}

	switch (rx & DIGEN_RSP_MASK) {
	case DIGEN_RSP_BRIGHTNESS:
		ctx->last_brightness = rx & 0xFFU;
		complete(&ctx->bright_done);
		break;

	case DIGEN_RSP_MICOM_VER:
		ctx->micom_ver_raw = rx & 0x00FFFFFFU;
		complete(&ctx->micom_ver_done);
		break;

	case DIGEN_RSP_HANDLER_VER:
		ctx->handler_ver_raw = rx & 0x00FFFFFFU;
		complete(&ctx->handler_ver_done);
		break;

	case DIGEN_RSP_TOUCH_DOWN:
	case DIGEN_RSP_TOUCH_UP:
		spin_lock_irqsave(&ctx->cb_lock, flags);
		cb = ctx->touch_cb;
		cb_ctx = ctx->touch_ctx;
		spin_unlock_irqrestore(&ctx->cb_lock, flags);
		if (cb)
			cb(cb_ctx, rx);
		break;

	default:
		dev_dbg(&ctx->spi->dev, "Ignoring unknown Digen word 0x%08x\n", rx);
		break;
	}

	return IRQ_HANDLED;
}

static int azera_bl_update_status(struct backlight_device *bl)
{
	struct azera_spi_backlight *ctx = bl_get_data(bl);
	int brightness = backlight_get_brightness(bl);
	u32 cmd;

	if (brightness < 0)
		brightness = 0;
	if (brightness > AZERA_BL_MAX_BRIGHTNESS)
		brightness = AZERA_BL_MAX_BRIGHTNESS;

	/* Verified ExtEscape 0x18A94 -> 0x30000000 | (val & 0xFF) */
	cmd = DIGEN_CMD_SET_BRIGHTNESS | (u32)(brightness & 0xFF);
	return azera_digen_xfer32(ctx, cmd, NULL);
}

static int azera_bl_get_brightness(struct backlight_device *bl)
{
	struct azera_spi_backlight *ctx = bl_get_data(bl);
	unsigned long rem;
	int ret;

	if (ctx->spi->irq <= 0)
		return bl->props.brightness;

	reinit_completion(&ctx->bright_done);

	/* Verified ExtEscape 0x18A95 -> TX 0x10000000, wait for 0x200000VV */
	ret = azera_digen_xfer32(ctx, DIGEN_CMD_GET_BRIGHTNESS, NULL);
	if (ret)
		return ret;

	rem = wait_for_completion_timeout(
		&ctx->bright_done, msecs_to_jiffies(AZERA_BL_REPLY_TIMEOUT_MS));
	if (!rem) {
		dev_warn(&ctx->spi->dev, "DigenCommBright timeout\n");
		return -ETIMEDOUT;
	}

	return ctx->last_brightness;
}

static const struct backlight_ops azera_bl_ops = {
	.update_status = azera_bl_update_status,
	.get_brightness = azera_bl_get_brightness,
};

static ssize_t format_digen_version(char *buf, u32 raw)
{
	/* Matches ddi.dll 0xC08E4D30..0xC08E4DB8 / 0xC08E4F5C..0xC08E4FE0 */
	unsigned int year = 2000 + ((raw >> 16) & 0xFFU);
	unsigned int month = (raw >> 8) & 0xFFU;
	unsigned int day = (raw >> 3) & 0x1FU;
	unsigned int rev = raw & 0x07U;

	return sysfs_emit(buf, "000.%u.%02u.%02u.%02u.\n",
			  year, month, day, rev);
}

static ssize_t lcd_micom_version_show(struct device *dev,
				      struct device_attribute *attr, char *buf)
{
	struct azera_spi_backlight *ctx = dev_get_drvdata(dev);
	unsigned long rem;
	int ret;

	reinit_completion(&ctx->micom_ver_done);
	ret = azera_digen_xfer32(ctx, DIGEN_CMD_GET_MICOM_VER, NULL);
	if (ret)
		return ret;

	rem = wait_for_completion_timeout(
		&ctx->micom_ver_done,
		msecs_to_jiffies(AZERA_BL_REPLY_TIMEOUT_MS));
	if (!rem)
		return -ETIMEDOUT;

	return format_digen_version(buf, ctx->micom_ver_raw);
}
static DEVICE_ATTR_RO(lcd_micom_version);

static ssize_t lcd_handler_version_show(struct device *dev,
					struct device_attribute *attr, char *buf)
{
	struct azera_spi_backlight *ctx = dev_get_drvdata(dev);
	unsigned long rem;
	int ret;

	reinit_completion(&ctx->handler_ver_done);
	ret = azera_digen_xfer32(ctx, DIGEN_CMD_GET_HANDLER_VER, NULL);
	if (ret)
		return ret;

	rem = wait_for_completion_timeout(
		&ctx->handler_ver_done,
		msecs_to_jiffies(AZERA_BL_REPLY_TIMEOUT_MS));
	if (!rem)
		return -ETIMEDOUT;

	return format_digen_version(buf, ctx->handler_ver_raw);
}
static DEVICE_ATTR_RO(lcd_handler_version);

static struct attribute *azera_bl_attrs[] = {
	&dev_attr_lcd_micom_version.attr,
	&dev_attr_lcd_handler_version.attr,
	NULL,
};
ATTRIBUTE_GROUPS(azera_bl);

static int azera_spi_backlight_probe(struct spi_device *spi)
{
	struct azera_spi_backlight *ctx;
	struct backlight_properties props;
	u32 max_bl = AZERA_BL_MAX_BRIGHTNESS;
	u32 def_bl = AZERA_BL_DEFAULT_BRIGHTNESS;
	int ret;

	/* Verified from ddi.dll MCSPI_CH3CONF = 0x00010FEC */
	spi->mode = SPI_MODE_0;
	spi->bits_per_word = 32;
	if (!spi->max_speed_hz)
		spi->max_speed_hz = 23437;

	ret = spi_setup(spi);
	if (ret)
		return ret;

	ctx = devm_kzalloc(&spi->dev, sizeof(*ctx), GFP_KERNEL);
	if (!ctx)
		return -ENOMEM;

	ctx->spi = spi;
	mutex_init(&ctx->xfer_lock);
	spin_lock_init(&ctx->cb_lock);
	init_completion(&ctx->bright_done);
	init_completion(&ctx->micom_ver_done);
	init_completion(&ctx->handler_ver_done);
	spi_set_drvdata(spi, ctx);

	of_property_read_u32(spi->dev.of_node, "max-brightness", &max_bl);
	of_property_read_u32(spi->dev.of_node, "default-brightness-level", &def_bl);
	if (max_bl > AZERA_BL_MAX_BRIGHTNESS)
		max_bl = AZERA_BL_MAX_BRIGHTNESS;
	if (def_bl > max_bl)
		def_bl = max_bl;

	if (spi->irq > 0) {
		ret = devm_request_threaded_irq(&spi->dev, spi->irq,
						NULL, azera_digen_irq_thread,
						IRQF_TRIGGER_FALLING | IRQF_ONESHOT,
						dev_name(&spi->dev), ctx);
		if (ret) {
			dev_err(&spi->dev, "Failed to request GPIO118 IRQ %d: %d\n",
				spi->irq, ret);
			return ret;
		}
	}

	memset(&props, 0, sizeof(props));
	props.type = BACKLIGHT_RAW;
	props.max_brightness = max_bl;
	props.brightness = def_bl;

	ctx->bl = devm_backlight_device_register(&spi->dev, "azera-lcd-bl",
						 &spi->dev, ctx,
						 &azera_bl_ops, &props);
	if (IS_ERR(ctx->bl))
		return PTR_ERR(ctx->bl);

	g_digen_host = ctx;
	/* Keep OEM boot backlight brightness intact on probe; only write SPI when userspace adjusts */

	/* Spawn shared touchscreen child device so azera_digen_touch attaches to McSPI1 ch3 + GPIO118 */
	ctx->touch_pdev = platform_device_register_data(&spi->dev,
							"azera-digen-touch-shared",
							PLATFORM_DEVID_NONE,
							NULL, 0);
	if (IS_ERR(ctx->touch_pdev)) {
		dev_warn(&spi->dev, "Failed to register shared Digen touch child: %ld\n",
			 PTR_ERR(ctx->touch_pdev));
		ctx->touch_pdev = NULL;
	}

	dev_info(&spi->dev,
		 "Azera HG Digen SPI1-ch3 backlight initialized (speed=%u Hz, irq=%d)\n",
		 spi->max_speed_hz, spi->irq);
	return 0;
}

static void azera_spi_backlight_remove(struct spi_device *spi)
{
	struct azera_spi_backlight *ctx = spi_get_drvdata(spi);

	if (ctx && ctx->touch_pdev)
		platform_device_unregister(ctx->touch_pdev);
	if (g_digen_host == ctx)
		g_digen_host = NULL;
}

static const struct of_device_id azera_spi_backlight_of_match[] = {
	{ .compatible = "hyundai,azera-digen-lcd" },
	{ .compatible = "hyundai,azera-spi-backlight" },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, azera_spi_backlight_of_match);

static const struct spi_device_id azera_spi_backlight_id[] = {
	{ "azera-digen-lcd", 0 },
	{ "azera-spi-backlight", 0 },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(spi, azera_spi_backlight_id);

static struct spi_driver azera_spi_backlight_driver = {
	.driver = {
		.name = "azera-spi-backlight",
		.of_match_table = azera_spi_backlight_of_match,
		.dev_groups = azera_bl_groups,
	},
	.id_table = azera_spi_backlight_id,
	.probe = azera_spi_backlight_probe,
	.remove = azera_spi_backlight_remove,
};
static int __init azera_spi_backlight_init(void)
{
	int ret;

	ret = spi_register_driver(&azera_spi_backlight_driver);
	if (!ret)
		pr_info("azera_spi_backlight: Hyundai Azera HG Digen SPI1-ch3 backlight driver registered\n");
	return ret;
}

static void __exit azera_spi_backlight_exit(void)
{
	spi_unregister_driver(&azera_spi_backlight_driver);
}

module_init(azera_spi_backlight_init);
module_exit(azera_spi_backlight_exit);

MODULE_AUTHOR("AzeraHeadunit Linux BSP Project");
MODULE_DESCRIPTION("2013 Hyundai Azera HG Digen SPI1-ch3 Backlight & LCD Micom Driver");
MODULE_LICENSE("GPL");
