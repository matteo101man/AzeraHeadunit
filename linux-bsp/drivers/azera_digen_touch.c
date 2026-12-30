// SPDX-License-Identifier: GPL-2.0-only
/*
 * Clean-room Linux Input Driver for 2013 Hyundai Azera HG Digen Touchscreen
 *
 * Hardware & packet format verified from OEM digen_touch.dll & ddi.dll:
 *   - Transport: Shared OMAP3530 McSPI1 ch3 (0x48098000, Mode 0, 32-bit, 23.4 kHz)
 *                with GPIO118 (gpio4[22]) falling-edge IRQ (or SC16IS740 UART at
 *                38400 bps on remote-LCD variants using identical 4-byte frames).
 *   - On GPIO118 falling edge, host clocks TX 0x80000000 and receives 32-bit word:
 *       bits [31:24] = Status: 0xC1 = PEN DOWN, 0xC0 = PEN UP
 *       bits [21:20] = X[9:8], bits [15:8] = X[7:0]  (10-bit unsigned, 0..1023)
 *       bits [17:16] = Y[9:8], bits [7:0]  = Y[7:0]  (10-bit unsigned, 0..1023)
 *   - Jitter deadband (digen_touch.dll 0xC0842774..0xC08427A4):
 *       Suppress movement while pen-down if |dx| < 6 && |dy| < 8.
 *   - Pen-down safety timeout (digen_touch.dll 0xC08427EC): 100 ms.
 *   - Factory default.hv CalibrationData:
 *       "421,405 185,180 189,635 661,640 656,177" (for 800x480 panel)
 *       -> default linear bounds X:[25..817], Y:[28..786].
 *
 * Hardware verification TODOs [HW-VERIFY]:
 *   - Verify X/Y axis polarity and edge margins on physical Azera HG panel.
 *   - Verify whether 100 ms pen-up timeout matches physical report rate (~90-150 Hz)
 *     or whether held-still touches stop generating GPIO118 IRQs.
 */

#include <linux/input.h>
#include <linux/input/touchscreen.h>
#include <linux/interrupt.h>
#include <linux/math64.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/spi/spi.h>
#include <linux/workqueue.h>

#define DIGEN_CMD_POLL_REPLY		0x80000000U

#define DIGEN_STATUS_MASK		0xFF000000U
#define DIGEN_STATUS_PEN_UP		0xC0000000U
#define DIGEN_STATUS_PEN_DOWN		0xC1000000U

#define DIGEN_RAW_MAX			1023
#define DIGEN_DEFAULT_SCREEN_W		800
#define DIGEN_DEFAULT_SCREEN_H		480

/* Factory calibration bounds derived from default.hv CalibrationData */
#define DIGEN_DEFAULT_CAL_X_MIN		25
#define DIGEN_DEFAULT_CAL_X_MAX		817
#define DIGEN_DEFAULT_CAL_Y_MIN		28
#define DIGEN_DEFAULT_CAL_Y_MAX		786

/* Verified digen_touch.dll deadband & timeout constants */
#define DIGEN_DEFAULT_JITTER_DX		6
#define DIGEN_DEFAULT_JITTER_DY		8
#define DIGEN_PENUP_TIMEOUT_MS		100

typedef void (*azera_digen_touch_cb_t)(void *ctx, u32 packet);
extern int azera_digen_register_touch_cb(azera_digen_touch_cb_t cb, void *ctx);
extern void azera_digen_unregister_touch_cb(void);

struct azera_digen_touch {
	struct device *dev;
	struct spi_device *spi; /* NULL when attached via azera_spi_backlight */
	struct input_dev *input;
	struct touchscreen_properties prop;
	struct delayed_work penup_work;

	u32 cal_x_min;
	u32 cal_x_max;
	u32 cal_y_min;
	u32 cal_y_max;
	u32 jitter_dx;
	u32 jitter_dy;

	bool pen_down;
	int prev_raw_x;
	int prev_raw_y;
};

static inline void digen_unpack_packet(u32 word, bool *is_down,
				       int *raw_x, int *raw_y)
{
	/* Exact bit extraction from digen_touch.dll sub_c0841350 (0xC084136C..0xC08413A8) */
	*is_down = ((word & DIGEN_STATUS_MASK) == DIGEN_STATUS_PEN_DOWN);
	*raw_x = (int)((((word >> 20) & 0x3U) << 8) | ((word >> 8) & 0xFFU));
	*raw_y = (int)((((word >> 16) & 0x3U) << 8) | (word & 0xFFU));
}

static int digen_scale_coord(int raw, u32 cal_min, u32 cal_max, u32 max_out)
{
	s64 num;
	s64 den;

	if (cal_max <= cal_min)
		return clamp(raw, 0, (int)max_out);

	num = (s64)(raw - (int)cal_min) * (s64)max_out;
	den = (s64)(cal_max - cal_min);
	return (int)clamp_t(s64, div64_s64(num, den), 0, (s64)max_out);
}

static void digen_penup_timeout(struct work_struct *work)
{
	struct azera_digen_touch *ts =
		container_of(work, struct azera_digen_touch, penup_work.work);

	if (ts->pen_down) {
		ts->pen_down = false;
		input_report_key(ts->input, BTN_TOUCH, 0);
		input_sync(ts->input);
	}
}

static void azera_digen_handle_packet(void *ctx, u32 word)
{
	struct azera_digen_touch *ts = ctx;
	u32 status = word & DIGEN_STATUS_MASK;
	bool is_down;
	int raw_x, raw_y;
	int sx, sy;

	if (status != DIGEN_STATUS_PEN_DOWN && status != DIGEN_STATUS_PEN_UP)
		return;

	digen_unpack_packet(word, &is_down, &raw_x, &raw_y);

	/* Apply digen_touch.dll jitter deadband while pen remains down */
	if (is_down && ts->pen_down) {
		if (abs(ts->prev_raw_x - raw_x) < (int)ts->jitter_dx &&
		    abs(ts->prev_raw_y - raw_y) < (int)ts->jitter_dy) {
			raw_x = ts->prev_raw_x;
			raw_y = ts->prev_raw_y;
		}
	}

	ts->prev_raw_x = raw_x;
	ts->prev_raw_y = raw_y;

	if (is_down) {
		sx = digen_scale_coord(raw_x, ts->cal_x_min, ts->cal_x_max,
				       ts->prop.max_x);
		sy = digen_scale_coord(raw_y, ts->cal_y_min, ts->cal_y_max,
				       ts->prop.max_y);
		ts->pen_down = true;
		input_report_key(ts->input, BTN_TOUCH, 1);
		touchscreen_report_pos(ts->input, &ts->prop, sx, sy, false);
		input_sync(ts->input);

		mod_delayed_work(system_wq, &ts->penup_work,
				 msecs_to_jiffies(DIGEN_PENUP_TIMEOUT_MS));
	} else {
		cancel_delayed_work(&ts->penup_work);
		ts->pen_down = false;
		input_report_key(ts->input, BTN_TOUCH, 0);
		input_sync(ts->input);
	}
}

static irqreturn_t azera_digen_standalone_irq(int irq, void *dev_id)
{
	struct azera_digen_touch *ts = dev_id;
	u32 tx = DIGEN_CMD_POLL_REPLY;
	u32 rx = 0;
	struct spi_transfer xfer = {
		.tx_buf = &tx,
		.rx_buf = &rx,
		.len = sizeof(u32),
		.bits_per_word = 32,
	};
	int ret;

	ret = spi_sync_transfer(ts->spi, &xfer, 1);
	if (ret) {
		dev_err_ratelimited(ts->dev, "Digen touch SPI read failed: %d\n", ret);
		return IRQ_HANDLED;
	}

	azera_digen_handle_packet(ts, rx);
	return IRQ_HANDLED;
}

static int azera_digen_touch_init_input(struct azera_digen_touch *ts)
{
	struct device *dev = ts->dev;
	struct device_node *np = dev->of_node ? dev->of_node
				 : (dev->parent ? dev->parent->of_node : NULL);
	struct input_dev *input;
	int ret;

	ts->cal_x_min = DIGEN_DEFAULT_CAL_X_MIN;
	ts->cal_x_max = DIGEN_DEFAULT_CAL_X_MAX;
	ts->cal_y_min = DIGEN_DEFAULT_CAL_Y_MIN;
	ts->cal_y_max = DIGEN_DEFAULT_CAL_Y_MAX;
	ts->jitter_dx = DIGEN_DEFAULT_JITTER_DX;
	ts->jitter_dy = DIGEN_DEFAULT_JITTER_DY;

	if (np) {
		of_property_read_u32(np, "hyundai,cal-x-min", &ts->cal_x_min);
		of_property_read_u32(np, "hyundai,cal-x-max", &ts->cal_x_max);
		of_property_read_u32(np, "hyundai,cal-y-min", &ts->cal_y_min);
		of_property_read_u32(np, "hyundai,cal-y-max", &ts->cal_y_max);
		of_property_read_u32(np, "hyundai,jitter-dx", &ts->jitter_dx);
		of_property_read_u32(np, "hyundai,jitter-dy", &ts->jitter_dy);
	}

	input = devm_input_allocate_device(dev);
	if (!input)
		return -ENOMEM;

	input->name = "Hyundai Azera HG Digen Touchscreen";
	input->phys = "spi1.3/input0";
	input->id.bustype = BUS_SPI;
	input->dev.parent = dev;

	input_set_capability(input, EV_KEY, BTN_TOUCH);
	input_set_abs_params(input, ABS_X, 0, DIGEN_DEFAULT_SCREEN_W - 1, 0, 0);
	input_set_abs_params(input, ABS_Y, 0, DIGEN_DEFAULT_SCREEN_H - 1, 0, 0);

	touchscreen_parse_properties(input, false, &ts->prop);
	if (!ts->prop.max_x)
		ts->prop.max_x = DIGEN_DEFAULT_SCREEN_W - 1;
	if (!ts->prop.max_y)
		ts->prop.max_y = DIGEN_DEFAULT_SCREEN_H - 1;

	INIT_DELAYED_WORK(&ts->penup_work, digen_penup_timeout);

	ret = input_register_device(input);
	if (ret)
		return ret;

	ts->input = input;
	return 0;
}

/* Standalone SPI probe (when used without azera_spi_backlight owning CS3) */
static int azera_digen_touch_spi_probe(struct spi_device *spi)
{
	struct azera_digen_touch *ts;
	int ret;

	spi->mode = SPI_MODE_0;
	spi->bits_per_word = 32;
	if (!spi->max_speed_hz)
		spi->max_speed_hz = 23437;

	ret = spi_setup(spi);
	if (ret)
		return ret;

	ts = devm_kzalloc(&spi->dev, sizeof(*ts), GFP_KERNEL);
	if (!ts)
		return -ENOMEM;

	ts->dev = &spi->dev;
	ts->spi = spi;
	spi_set_drvdata(spi, ts);

	ret = azera_digen_touch_init_input(ts);
	if (ret)
		return ret;

	ret = devm_request_threaded_irq(&spi->dev, spi->irq,
					NULL, azera_digen_standalone_irq,
					IRQF_TRIGGER_FALLING | IRQF_ONESHOT,
					dev_name(&spi->dev), ts);
	if (ret) {
		dev_err(&spi->dev, "Failed to request GPIO118 IRQ %d: %d\n",
			spi->irq, ret);
		return ret;
	}

	dev_info(&spi->dev, "Azera HG Digen standalone SPI touch ready (irq=%d)\n",
		 spi->irq);
	return 0;
}

static void azera_digen_touch_spi_remove(struct spi_device *spi)
{
	struct azera_digen_touch *ts = spi_get_drvdata(spi);

	cancel_delayed_work_sync(&ts->penup_work);
}

static const struct of_device_id azera_digen_touch_of_match[] = {
	{ .compatible = "hyundai,azera-digen-touch" },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, azera_digen_touch_of_match);

static struct spi_driver azera_digen_touch_spi_driver = {
	.driver = {
		.name = "azera-digen-touch",
		.of_match_table = azera_digen_touch_of_match,
	},
	.probe = azera_digen_touch_spi_probe,
	.remove = azera_digen_touch_spi_remove,
};

/* Shared-transport platform probe (attaches to azera_spi_backlight on McSPI1 ch3) */
static int azera_digen_touch_plat_probe(struct platform_device *pdev)
{
	struct azera_digen_touch *ts;
	int ret;

	ts = devm_kzalloc(&pdev->dev, sizeof(*ts), GFP_KERNEL);
	if (!ts)
		return -ENOMEM;

	ts->dev = &pdev->dev;
	platform_set_drvdata(pdev, ts);

	ret = azera_digen_touch_init_input(ts);
	if (ret)
		return ret;

	ret = azera_digen_register_touch_cb(azera_digen_handle_packet, ts);
	if (ret)
		return ret;

	dev_info(&pdev->dev, "Azera HG Digen touch attached to shared SPI1-ch3 link\n");
	return 0;
}

static int azera_digen_touch_plat_remove(struct platform_device *pdev)
{
	struct azera_digen_touch *ts = platform_get_drvdata(pdev);

	azera_digen_unregister_touch_cb();
	cancel_delayed_work_sync(&ts->penup_work);
	return 0;
}

static struct platform_driver azera_digen_touch_plat_driver = {
	.driver = {
		.name = "azera-digen-touch-shared",
	},
	.probe = azera_digen_touch_plat_probe,
	.remove = azera_digen_touch_plat_remove,
};

static int __init azera_digen_touch_init(void)
{
	int ret;

	ret = spi_register_driver(&azera_digen_touch_spi_driver);
	if (ret)
		return ret;

	ret = platform_driver_register(&azera_digen_touch_plat_driver);
	if (ret) {
		spi_unregister_driver(&azera_digen_touch_spi_driver);
		return ret;
	}
	pr_info("azera_digen_touch: Hyundai Azera HG Digen touchscreen driver registered\n");
	return 0;
}

static void __exit azera_digen_touch_exit(void)
{
	platform_driver_unregister(&azera_digen_touch_plat_driver);
	spi_unregister_driver(&azera_digen_touch_spi_driver);
}

module_init(azera_digen_touch_init);
module_exit(azera_digen_touch_exit);

MODULE_AUTHOR("AzeraHeadunit Linux BSP Project");
MODULE_DESCRIPTION("2013 Hyundai Azera HG Digen Touchscreen Input Driver");
MODULE_LICENSE("GPL");
