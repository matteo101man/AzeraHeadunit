// SPDX-License-Identifier: GPL-2.0-only
/*
 * Clean-room Linux ASoC Audio Driver for 2013 Hyundai Azera HG (HACO Gen2.0)
 * Hardware: TI OMAP3530 McBSP1 + McBSP2, NXP SAF7730 Audio DSP (I2S sink),
 *           AKM AK5701 Stereo Microphone ADC (McSPI1 CS0 + GPIO 27 PDN).
 *
 * Clean-room specification derived from static hardware interface analysis of
 * saf7730wav.dll (see linux-bsp/specs/SAF7730-AUDIO-SPEC.md).
 *
 * Architecture summary (VERIFIED FROM saf7730wav.dll):
 *  - Playback 0 (Main/Media): OMAP3530 McBSP1 TX (0x48074000, SDMA req 31),
 *    I2S Master clocked from external 11.2896 MHz MCBSP_CLKS
 *    (CONTROL_DEVCONF0 @ 0x48002274 bit 2 = 1).
 *  - Playback 1 (Nav/System): OMAP3530 McBSP2 TX (0x49022000, SDMA req 33),
 *    I2S Master clocked from internal PER_96M_FCLK (96 MHz, CLKGDV=67 -> 44.118 kHz).
 *  - Capture 0 (Microphone):  OMAP3530 McBSP1 RX (0x48074000, SDMA req 32),
 *    I2S Slave driven by AKM AK5701 ADC (I2S Master, 16 kHz or 11.025 kHz).
 *  - AK5701 Control Bus:      OMAP3530 McSPI1 CS0 (0x48098000, 3 MHz, Mode 0,
 *    16-bit TX-only) + GPIO 27 active-low PDN reset.
 *  - SAF7730 Control Bus:     NOT on OMAP3530 I2C! Master volume/mute/routing
 *    are managed by the Hyundai Micom MCU over UART1 (0xD0 packets via
 *    azera_micom.c).
 */

#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/mfd/syscon.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/regmap.h>
#include <linux/spi/spi.h>
#include <sound/core.h>
#include <sound/pcm.h>
#include <sound/pcm_params.h>
#include <sound/soc.h>
#include <sound/tlv.h>

/* =========================================================================
 * Section 1: OMAP3530 SCM / Clock Constants (VERIFIED FROM saf7730wav.dll)
 * ========================================================================= */

/* VERIFIED FROM saf7730wav.dll @ 0xC0878C44..0xC0878C70:
 * CONTROL_DEVCONF0 = 0x48002274 (offset 0x04 from OMAP3 scm_conf syscon base 0x48002270).
 * Bit 2 = MCBSP1_CLKS: 1 selects external MCBSP_CLKS pin (11.2896 MHz).
 */
#define OMAP3_CONTROL_DEVCONF0		0x0004
#define OMAP3_MCBSP1_CLKS_EXT		BIT(2)

/* VERIFIED FROM saf7730wav.dll @ 0xC0878D80 (0x00AC4400 = 11,289,600 Hz) */
#define AZERA_MCBSP1_CLKS_HZ		11289600U
/* VERIFIED FROM saf7730wav.dll @ 0xC0878DA8 (CLKGDV = 0x43 = 67 -> 96 MHz / (68 * 32) = 44117.6 Hz) */
#define AZERA_MCBSP2_FCLK_HZ		96000000U

/* =========================================================================
 * Section 2: AKM AK5701 Stereo Microphone ADC (McSPI1 CS0 + GPIO 27)
 * ========================================================================= */

/* VERIFIED FROM saf7730wav.dll @ 0xC087967C..0xC0879778:
 * Register logical indices 0x10..0x1E (15 registers), transmitted as 16-bit
 * SPI Mode 0 words: hi_byte = 0xA0 | (reg & 0x1F) => 0xB0..0xBE, lo_byte = val.
 */
#define AK5701_REG_BASE			0x10
#define AK5701_NUM_REGS			15

#define AK5701_REG_PWR1			0x10 /* PMVCM (bit 2), PMADL (bit 0) */
#define AK5701_REG_PWR2			0x11 /* PLL / I2S Master control (0x13) */
#define AK5701_REG_SIGSEL1		0x12 /* Differential mic input (0x1C) */
#define AK5701_REG_SIGSEL2		0x13 /* Mic boost gain bits [1:0] */
#define AK5701_REG_MODE1		0x14 /* Audio interface DIF[1:0] = 3 (I2S) */
#define AK5701_REG_MODE2		0x15 /* HPF bits [7:6], FS[3:0] */
#define AK5701_REG_MODE3		0x16 /* Mode control 3 (bit 2 = 1) */
#define AK5701_REG_TIMER		0x17
#define AK5701_REG_LVOL			0x18 /* Left ADC digital volume (0x91 = 0 dB) */
#define AK5701_REG_RVOL			0x19 /* Right ADC digital volume (0x91 = 0 dB) */

#define AK5701_SPI_HDR_MASK		0xA0
#define AK5701_FS_16000			0x02 /* VERIFIED @ 0xC0878E38 / 0xC0878EC8 */
#define AK5701_FS_11025			0x05 /* VERIFIED @ 0xC0878EC0..0xC0878ECC */

/* VERIFIED FROM AK5701ControlInit @ 0xC0879498..0xC0879514 */
static const u8 ak5701_init_defaults[AK5701_NUM_REGS] = {
	0x00, /* 0x10 */
	0x24, /* 0x11 */
	0x00, /* 0x12 */
	0x01, /* 0x13 (default 15 dB boost) */
	0x23, /* 0x14 (DIF=I2S) */
	0x1F, /* 0x15 */
	0x00, /* 0x16 */
	0x01, /* 0x17 */
	0x91, /* 0x18 (Lch digital vol) */
	0x91, /* 0x19 (Rch digital vol) */
	0x00, /* 0x1A */
	0xE1, /* 0x1B */
	0x00, /* 0x1C */
	0xA0, /* 0x1D */
	0x00, /* 0x1E */
};

struct ak5701_priv {
	struct spi_device *spi;
	struct gpio_desc *pdn_gpio; /* VERIFIED: OMAP3530 GPIO 27 active-low reset */
	struct mutex lock;
	u8 shadow[AK5701_NUM_REGS];
	u8 mic_boost_idx; /* 0 = 0 dB, 1 = 15 dB (default), 2 = 30 dB */
	u8 fs_code;
	bool hw_ready;
};

/* VERIFIED FROM AK5701::UpdateRegister @ 0xC087967C..0xC0879778 */
static int ak5701_write_reg(struct ak5701_priv *ak, u8 reg, u8 val)
{
	u16 frame;
	struct spi_transfer xfer = {
		.tx_buf = &frame,
		.len = sizeof(frame),
		.bits_per_word = 16,
		.speed_hz = 3000000, /* VERIFIED: 48 MHz / 16 = 3.0 MHz */
	};
	struct spi_message msg;
	int ret;

	if (reg < AK5701_REG_BASE || reg >= AK5701_REG_BASE + AK5701_NUM_REGS)
		return -EINVAL;

	ak->shadow[reg - AK5701_REG_BASE] = val;
	frame = (u16)(((AK5701_SPI_HDR_MASK | (reg & 0x1F)) << 8) | val);

	spi_message_init(&msg);
	spi_message_add_tail(&xfer, &msg);

	ret = spi_sync(ak->spi, &msg);
	if (ret)
		dev_err(&ak->spi->dev, "AK5701 SPI write reg 0x%02x=0x%02x failed: %d\n",
			reg, val, ret);
	return ret;
}

/* VERIFIED FROM AK5701::WaitForAmpInit @ 0xC087953C..0xC0879648 */
static void ak5701_wait_amp_init(struct ak5701_priv *ak)
{
	u8 mode2 = ak->shadow[AK5701_REG_MODE2 - AK5701_REG_BASE];
	u32 hpf_sel = (mode2 << 6) & 0xFF;
	u32 cycles;
	u32 rate_hz;
	u32 wait_ms;

	switch (hpf_sel) {
	case 0x00:
		cycles = 0x0C10;
		break;
	case 0x40:
		cycles = 0x0610;
		break;
	case 0x80:
		cycles = 0x0310;
		break;
	default:
		cycles = 0x0C10;
		break;
	}

	/* Map fs_code to approximate sample rate for wait calculation */
	switch (mode2 & 0x0F) {
	case AK5701_FS_11025:
		rate_hz = 11025;
		break;
	case AK5701_FS_16000:
	default:
		rate_hz = 16000;
		break;
	}

	wait_ms = (cycles * 1000U) / rate_hz + 1U;
	msleep(wait_ms);
}

/* VERIFIED FROM sub_c08797e8 + AK5701MicInputInit @ 0xC08797E8..0xC0879A28 */
static int ak5701_configure_capture(struct ak5701_priv *ak, u8 fs_code)
{
	int ret;
	u8 val;

	/* Pulse GPIO 27 PDN low 1 ms -> high 1 ms (VERIFIED @ 0xC0879804..0xC0879840) */
	if (ak->pdn_gpio) {
		gpiod_set_value_cansleep(ak->pdn_gpio, 0);
		usleep_range(1000, 1500);
		gpiod_set_value_cansleep(ak->pdn_gpio, 1);
		usleep_range(1000, 1500);
	}

	/* Reset shadow state to verified power-on defaults */
	memcpy(ak->shadow, ak5701_init_defaults, sizeof(ak->shadow));

	/* Sequence 1: PLL / I2S Master / DIF=I2S / VCOM (sub_c08797e8) */
	val = (ak->shadow[AK5701_REG_PWR2 - AK5701_REG_BASE] & 0xC1) | 0x13;
	ret = ak5701_write_reg(ak, AK5701_REG_PWR2, val);
	if (ret)
		return ret;

	val = ((ak->shadow[AK5701_REG_MODE2 - AK5701_REG_BASE] & 0xC0) |
	       (fs_code & 0x0F) | 0x10) & 0x3F;
	ret = ak5701_write_reg(ak, AK5701_REG_MODE2, val);
	if (ret)
		return ret;

	val = (ak->shadow[AK5701_REG_MODE1 - AK5701_REG_BASE] & ~0x03) | 0x03;
	ret = ak5701_write_reg(ak, AK5701_REG_MODE1, val);
	if (ret)
		return ret;

	val = ak->shadow[AK5701_REG_PWR1 - AK5701_REG_BASE] | 0x04;
	ret = ak5701_write_reg(ak, AK5701_REG_PWR1, val);
	if (ret)
		return ret;

	val = ak->shadow[AK5701_REG_MODE3 - AK5701_REG_BASE] | 0x04;
	ret = ak5701_write_reg(ak, AK5701_REG_MODE3, val);
	if (ret)
		return ret;

	msleep(40); /* VERIFIED @ 0xC08798C8: Sleep(0x28) */

	/* Sequence 2: Differential Mic + Boost + Digital Gain + PMADL (sub_c0879940) */
	val = (ak->shadow[AK5701_REG_SIGSEL1 - AK5701_REG_BASE] & 0xE0) | 0x1C;
	ret = ak5701_write_reg(ak, AK5701_REG_SIGSEL1, val);
	if (ret)
		return ret;

	val = (ak->shadow[AK5701_REG_SIGSEL2 - AK5701_REG_BASE] & 0xFC) |
	      (ak->mic_boost_idx & 0x03);
	ret = ak5701_write_reg(ak, AK5701_REG_SIGSEL2, val);
	if (ret)
		return ret;

	ret = ak5701_write_reg(ak, AK5701_REG_RVOL,
			       ak->shadow[AK5701_REG_RVOL - AK5701_REG_BASE]);
	if (ret)
		return ret;

	ret = ak5701_write_reg(ak, AK5701_REG_LVOL,
			       ak->shadow[AK5701_REG_LVOL - AK5701_REG_BASE]);
	if (ret)
		return ret;

	val = (ak->shadow[AK5701_REG_PWR1 - AK5701_REG_BASE] & 0xFC) | 0x01;
	ret = ak5701_write_reg(ak, AK5701_REG_PWR1, val);
	if (ret)
		return ret;

	ak5701_wait_amp_init(ak);
	ak->fs_code = fs_code;
	ak->hw_ready = true;
	return 0;
}

static const char *const ak5701_boost_texts[] = {
	"0 dB",
	"15 dB",
	"30 dB",
};

static SOC_ENUM_SINGLE_EXT_DECL(ak5701_boost_enum, ak5701_boost_texts);

static int ak5701_boost_get(struct snd_kcontrol *kcontrol,
			    struct snd_ctl_elem_value *ucontrol)
{
	struct snd_soc_component *comp = snd_soc_kcontrol_component(kcontrol);
	struct ak5701_priv *ak = snd_soc_component_get_drvdata(comp);

	mutex_lock(&ak->lock);
	ucontrol->value.enumerated.item[0] = ak->mic_boost_idx;
	mutex_unlock(&ak->lock);
	return 0;
}

static int ak5701_boost_put(struct snd_kcontrol *kcontrol,
			    struct snd_ctl_elem_value *ucontrol)
{
	struct snd_soc_component *comp = snd_soc_kcontrol_component(kcontrol);
	struct ak5701_priv *ak = snd_soc_component_get_drvdata(comp);
	unsigned int val = ucontrol->value.enumerated.item[0];
	int ret = 0;

	if (val > 2)
		return -EINVAL;

	mutex_lock(&ak->lock);
	if (ak->mic_boost_idx != val) {
		ak->mic_boost_idx = (u8)val;
		if (ak->hw_ready) {
			u8 regv = (ak->shadow[AK5701_REG_SIGSEL2 - AK5701_REG_BASE] & 0xFC) |
				  ak->mic_boost_idx;
			ret = ak5701_write_reg(ak, AK5701_REG_SIGSEL2, regv);
		}
		if (!ret)
			ret = 1;
	}
	mutex_unlock(&ak->lock);
	return ret;
}

static int ak5701_vol_get(struct snd_kcontrol *kcontrol,
			  struct snd_ctl_elem_value *ucontrol)
{
	struct snd_soc_component *comp = snd_soc_kcontrol_component(kcontrol);
	struct ak5701_priv *ak = snd_soc_component_get_drvdata(comp);

	mutex_lock(&ak->lock);
	ucontrol->value.integer.value[0] = ak->shadow[AK5701_REG_LVOL - AK5701_REG_BASE];
	ucontrol->value.integer.value[1] = ak->shadow[AK5701_REG_RVOL - AK5701_REG_BASE];
	mutex_unlock(&ak->lock);
	return 0;
}

static int ak5701_vol_put(struct snd_kcontrol *kcontrol,
			  struct snd_ctl_elem_value *ucontrol)
{
	struct snd_soc_component *comp = snd_soc_kcontrol_component(kcontrol);
	struct ak5701_priv *ak = snd_soc_component_get_drvdata(comp);
	u8 lvol = (u8)clamp_t(long, ucontrol->value.integer.value[0], 0, 255);
	u8 rvol = (u8)clamp_t(long, ucontrol->value.integer.value[1], 0, 255);
	int ret = 0;

	mutex_lock(&ak->lock);
	if (ak->shadow[AK5701_REG_LVOL - AK5701_REG_BASE] != lvol ||
	    ak->shadow[AK5701_REG_RVOL - AK5701_REG_BASE] != rvol) {
		ak->shadow[AK5701_REG_LVOL - AK5701_REG_BASE] = lvol;
		ak->shadow[AK5701_REG_RVOL - AK5701_REG_BASE] = rvol;
		if (ak->hw_ready) {
			ret = ak5701_write_reg(ak, AK5701_REG_LVOL, lvol);
			if (!ret)
				ret = ak5701_write_reg(ak, AK5701_REG_RVOL, rvol);
		}
		if (!ret)
			ret = 1;
	}
	mutex_unlock(&ak->lock);
	return ret;
}

static const struct snd_kcontrol_new ak5701_controls[] = {
	SOC_ENUM_EXT("Mic Boost Gain", ak5701_boost_enum,
		     ak5701_boost_get, ak5701_boost_put),
	SOC_DOUBLE_EXT("Mic Capture Volume", 0, 0, 0, 255, 0,
		       ak5701_vol_get, ak5701_vol_put),
};

static int ak5701_hw_params(struct snd_pcm_substream *substream,
			    struct snd_pcm_hw_params *params,
			    struct snd_soc_dai *dai)
{
	struct ak5701_priv *ak = snd_soc_component_get_drvdata(dai->component);
	unsigned int rate = params_rate(params);
	u8 fs_code;
	int ret;

	/* VERIFIED FROM saf7730wav.dll @ 0xC0878EBC..0xC0878EE0:
	 * Only 11025 Hz (fs_code=5) and 16000 Hz (fs_code=2) are configured in OEM firmware.
	 */
	if (rate == 11025)
		fs_code = AK5701_FS_11025;
	else if (rate == 16000)
		fs_code = AK5701_FS_16000;
	else
		return -EINVAL;

	mutex_lock(&ak->lock);
	ret = ak5701_configure_capture(ak, fs_code);
	mutex_unlock(&ak->lock);
	return ret;
}

static const struct snd_soc_dai_ops ak5701_dai_ops = {
	.hw_params = ak5701_hw_params,
};

static struct snd_soc_dai_driver ak5701_dai = {
	.name = "ak5701-capture",
	.capture = {
		.stream_name = "Mic Capture",
		.channels_min = 1,
		.channels_max = 2,
		.rates = SNDRV_PCM_RATE_11025 | SNDRV_PCM_RATE_16000,
		.formats = SNDRV_PCM_FMTBIT_S16_LE,
	},
	.ops = &ak5701_dai_ops,
};

static const struct snd_soc_component_driver ak5701_component_drv = {
	.controls = ak5701_controls,
	.num_controls = ARRAY_SIZE(ak5701_controls),
};

static int ak5701_spi_probe(struct spi_device *spi)
{
	struct ak5701_priv *ak;
	int ret;

	ak = devm_kzalloc(&spi->dev, sizeof(*ak), GFP_KERNEL);
	if (!ak)
		return -ENOMEM;

	ak->spi = spi;
	ak->mic_boost_idx = 1; /* Default 15 dB (VERIFIED @ 0xC087B134 = 0x0F) */
	ak->fs_code = AK5701_FS_16000;
	memcpy(ak->shadow, ak5701_init_defaults, sizeof(ak->shadow));
	mutex_init(&ak->lock);

	spi->mode = SPI_MODE_0;
	spi->bits_per_word = 16;
	spi->max_speed_hz = 3000000;
	ret = spi_setup(spi);
	if (ret)
		return ret;

	/* Optional until full DT GPIO binding is validated on physical bench */
	ak->pdn_gpio = devm_gpiod_get_optional(&spi->dev, "pdn", GPIOD_OUT_LOW);
	if (IS_ERR(ak->pdn_gpio))
		return PTR_ERR(ak->pdn_gpio);

	spi_set_drvdata(spi, ak);
	return devm_snd_soc_register_component(&spi->dev, &ak5701_component_drv,
					       &ak5701_dai, 1);
}

static const struct of_device_id ak5701_of_match[] = {
	{ .compatible = "hyundai,azera-hg-ak5701" },
	{ .compatible = "hyundai,azera-ak5701" },
	{ }
};
MODULE_DEVICE_TABLE(of, ak5701_of_match);

static const struct spi_device_id ak5701_spi_id[] = {
	{ "azera-hg-ak5701", 0 },
	{ "azera-ak5701", 0 },
	{ }
};
MODULE_DEVICE_TABLE(spi, ak5701_spi_id);

static struct spi_driver ak5701_spi_driver = {
	.driver = {
		.name = "azera-ak5701",
		.of_match_table = ak5701_of_match,
	},
	.id_table = ak5701_spi_id,
	.probe = ak5701_spi_probe,
};

/* =========================================================================
 * Section 3: NXP SAF7730 I2S Sink ASoC Codec (Micom-Controlled DSP)
 * =========================================================================
 * VERIFIED FROM saf7730wav.dll:
 *  - SAF7730 is NOT wired to an OMAP3530 I2C bus touched by saf7730wav.dll.
 *  - All DSP volume (0..63), mute, and source routing are commanded through
 *    the Hyundai Micom MCU over UART1 (0xD0 packets).
 *  - Therefore, on the OMAP3530 side SAF7730 presents two passive I2S-slave
 *    playback endpoints receiving PCM from McBSP1 TX and McBSP2 TX.
 */

static struct snd_soc_dai_driver saf7730_dais[] = {
	{
		.name = "saf7730-main",
		.playback = {
			.stream_name = "SAF7730 Main Playback",
			.channels_min = 2,
			.channels_max = 2,
			/* VERIFIED: McBSP1 TX derives BCLK from 11.2896 MHz ext CLKS */
			.rates = SNDRV_PCM_RATE_44100 | SNDRV_PCM_RATE_22050 |
				 SNDRV_PCM_RATE_11025,
			.formats = SNDRV_PCM_FMTBIT_S16_LE,
		},
	},
	{
		.name = "saf7730-nav",
		.playback = {
			.stream_name = "SAF7730 Nav Playback",
			.channels_min = 2,
			.channels_max = 2,
			/* VERIFIED @ 0xC0878DA8: McBSP2 TX fixed CLKGDV=67 -> 44.118 kHz */
			.rates = SNDRV_PCM_RATE_44100,
			.formats = SNDRV_PCM_FMTBIT_S16_LE,
		},
	},
};

static const struct snd_soc_component_driver saf7730_component_drv = {
	.idle_bias_on = 1,
	.use_pmdown_time = 1,
	.endianness = 1,
};

static int saf7730_codec_probe(struct platform_device *pdev)
{
	return devm_snd_soc_register_component(&pdev->dev, &saf7730_component_drv,
					       saf7730_dais,
					       ARRAY_SIZE(saf7730_dais));
}

static const struct of_device_id saf7730_codec_of_match[] = {
	{ .compatible = "hyundai,azera-hg-saf7730" },
	{ }
};
MODULE_DEVICE_TABLE(of, saf7730_codec_of_match);

static struct platform_driver saf7730_codec_driver = {
	.driver = {
		.name = "azera-saf7730-codec",
		.of_match_table = saf7730_codec_of_match,
	},
	.probe = saf7730_codec_probe,
};

/* =========================================================================
 * Section 4: Azera HG ASoC Machine Driver (OMAP3530 McBSP1/2 Glue)
 * ========================================================================= */

struct azera_audio_card {
	struct snd_soc_card card;
	struct regmap *scm_regmap;
};

static int azera_main_hw_params(struct snd_pcm_substream *substream,
				struct snd_pcm_hw_params *params)
{
	struct snd_soc_pcm_runtime *rtd = snd_soc_substream_to_rtd(substream);
	struct snd_soc_dai *cpu_dai = snd_soc_rtd_to_cpu(rtd, 0);
	unsigned int rate = params_rate(params);
	unsigned int div;
	int ret;

	/*
	 * VERIFIED FROM saf7730wav.dll @ 0xC0878D7C..0xC0878DA0:
	 * McBSP1 TX is I2S Master using external MCBSP_CLKS = 11.2896 MHz,
	 * 32 BCLKs per stereo 16-bit frame (FPER=31, FWID=15, XDATDLY=1).
	 */
	ret = snd_soc_dai_set_fmt(cpu_dai,
				  SND_SOC_DAIFMT_I2S |
				  SND_SOC_DAIFMT_NB_NF |
				  SND_SOC_DAIFMT_CBS_CFS);
	if (ret)
		return ret;

	ret = snd_soc_dai_set_sysclk(cpu_dai, 0, AZERA_MCBSP1_CLKS_HZ,
				     SND_SOC_CLOCK_IN);
	if (ret)
		return ret;

	div = AZERA_MCBSP1_CLKS_HZ / (rate * 32U);
	if (!div)
		return -EINVAL;

	/* TODO: hardware test McBSP1_DX pin-mux pop suppression (0x48002190) if clicks occur */
	return snd_soc_dai_set_clkdiv(cpu_dai, 0, (int)div);
}

static const struct snd_soc_ops azera_main_ops = {
	.hw_params = azera_main_hw_params,
};

static int azera_nav_hw_params(struct snd_pcm_substream *substream,
			       struct snd_pcm_hw_params *params)
{
	struct snd_soc_pcm_runtime *rtd = snd_soc_substream_to_rtd(substream);
	struct snd_soc_dai *cpu_dai = snd_soc_rtd_to_cpu(rtd, 0);
	int ret;

	/*
	 * VERIFIED FROM saf7730wav.dll @ 0xC0878DA4..0xC0878DF8:
	 * McBSP2 TX is I2S Master clocked from internal PER_96M_FCLK (96 MHz)
	 * with fixed CLKGDV = 0x43 (div = 68 -> 44,117.65 Hz).
	 */
	ret = snd_soc_dai_set_fmt(cpu_dai,
				  SND_SOC_DAIFMT_I2S |
				  SND_SOC_DAIFMT_NB_NF |
				  SND_SOC_DAIFMT_CBS_CFS);
	if (ret)
		return ret;

	ret = snd_soc_dai_set_sysclk(cpu_dai, 0, AZERA_MCBSP2_FCLK_HZ,
				     SND_SOC_CLOCK_IN);
	if (ret)
		return ret;

	return snd_soc_dai_set_clkdiv(cpu_dai, 0, 68);
}

static const struct snd_soc_ops azera_nav_ops = {
	.hw_params = azera_nav_hw_params,
};

static int azera_mic_hw_params(struct snd_pcm_substream *substream,
			       struct snd_pcm_hw_params *params)
{
	struct snd_soc_pcm_runtime *rtd = snd_soc_substream_to_rtd(substream);
	struct snd_soc_dai *cpu_dai = snd_soc_rtd_to_cpu(rtd, 0);

	/*
	 * VERIFIED FROM saf7730wav.dll @ 0xC0878F10..0xC0878FB8:
	 * McBSP1 RX is I2S SLAVE (CLKRM=0, FSRM=0), clocked by AK5701 ADC Master.
	 * TODO: hardware test simultaneous McBSP1 TX Master + RX Slave on mainline omap-mcbsp.
	 */
	return snd_soc_dai_set_fmt(cpu_dai,
				   SND_SOC_DAIFMT_I2S |
				   SND_SOC_DAIFMT_NB_NF |
				   SND_SOC_DAIFMT_CBM_CFM);
}

static const struct snd_soc_ops azera_mic_ops = {
	.hw_params = azera_mic_hw_params,
};

SND_SOC_DAILINK_DEFS(main_play,
	DAILINK_COMP_ARRAY(COMP_EMPTY()),
	DAILINK_COMP_ARRAY(COMP_CODEC(NULL, "saf7730-main")),
	DAILINK_COMP_ARRAY(COMP_EMPTY()));

SND_SOC_DAILINK_DEFS(nav_play,
	DAILINK_COMP_ARRAY(COMP_EMPTY()),
	DAILINK_COMP_ARRAY(COMP_CODEC(NULL, "saf7730-nav")),
	DAILINK_COMP_ARRAY(COMP_EMPTY()));

SND_SOC_DAILINK_DEFS(mic_cap,
	DAILINK_COMP_ARRAY(COMP_EMPTY()),
	DAILINK_COMP_ARRAY(COMP_CODEC(NULL, "ak5701-capture")),
	DAILINK_COMP_ARRAY(COMP_EMPTY()));

static struct snd_soc_dai_link azera_dai_links[] = {
	{
		.name = "SAF7730-Main",
		.stream_name = "Main Media I2S",
		.playback_only = true,
		.ops = &azera_main_ops,
		SND_SOC_DAILINK_REG(main_play),
	},
	{
		.name = "SAF7730-Nav",
		.stream_name = "Nav/System I2S",
		.playback_only = true,
		.ops = &azera_nav_ops,
		SND_SOC_DAILINK_REG(nav_play),
	},
	{
		.name = "AK5701-Mic",
		.stream_name = "Voice Mic I2S",
		.capture_only = true,
		.ops = &azera_mic_ops,
		SND_SOC_DAILINK_REG(mic_cap),
	},
};

static int azera_audio_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct device_node *np = dev->of_node;
	struct azera_audio_card *priv;
	struct device_node *mcbsp1_np, *mcbsp2_np, *saf_np, *ak_np;
	int ret;

	priv = devm_kzalloc(dev, sizeof(*priv), GFP_KERNEL);
	if (!priv)
		return -ENOMEM;

	/* Select external 11.2896 MHz MCBSP_CLKS for McBSP1 (VERIFIED @ 0xC0878C68) */
	priv->scm_regmap = syscon_regmap_lookup_by_phandle(np, "ti,scm");
	if (!IS_ERR(priv->scm_regmap)) {
		ret = regmap_update_bits(priv->scm_regmap,
					 OMAP3_CONTROL_DEVCONF0,
					 OMAP3_MCBSP1_CLKS_EXT,
					 OMAP3_MCBSP1_CLKS_EXT);
		if (ret)
			dev_warn(dev, "Failed to set CONTROL_DEVCONF0.MCBSP1_CLKS: %d\n", ret);
	} else {
		dev_warn(dev, "ti,scm syscon phandle absent; external MCBSP1_CLKS not configured\n");
	}

	mcbsp1_np = of_parse_phandle(np, "hyundai,mcbsp-main", 0);
	mcbsp2_np = of_parse_phandle(np, "hyundai,mcbsp-nav", 0);
	saf_np = of_parse_phandle(np, "hyundai,saf7730-codec", 0);
	ak_np = of_parse_phandle(np, "hyundai,ak5701-codec", 0);
	if (!mcbsp1_np || !mcbsp2_np || !saf_np || !ak_np) {
		dev_err(dev, "Missing required audio DT phandles\n");
		ret = -EINVAL;
		goto put_nodes;
	}

	azera_dai_links[0].cpus->of_node = mcbsp1_np;
	azera_dai_links[0].platforms->of_node = mcbsp1_np;
	azera_dai_links[0].codecs->of_node = saf_np;

	azera_dai_links[1].cpus->of_node = mcbsp2_np;
	azera_dai_links[1].platforms->of_node = mcbsp2_np;
	azera_dai_links[1].codecs->of_node = saf_np;

	azera_dai_links[2].cpus->of_node = mcbsp1_np;
	azera_dai_links[2].platforms->of_node = mcbsp1_np;
	azera_dai_links[2].codecs->of_node = ak_np;

	priv->card.name = "azera-hg-audio";
	priv->card.owner = THIS_MODULE;
	priv->card.dev = dev;
	priv->card.dai_link = azera_dai_links;
	priv->card.num_links = ARRAY_SIZE(azera_dai_links);

	ret = devm_snd_soc_register_card(dev, &priv->card);

put_nodes:
	of_node_put(mcbsp1_np);
	of_node_put(mcbsp2_np);
	of_node_put(saf_np);
	of_node_put(ak_np);
	return ret;
}

static const struct of_device_id azera_audio_of_match[] = {
	{ .compatible = "hyundai,azera-hg-audio" },
	{ }
};
MODULE_DEVICE_TABLE(of, azera_audio_of_match);

static struct platform_driver azera_audio_driver = {
	.driver = {
		.name = "azera-hg-audio",
		.of_match_table = azera_audio_of_match,
	},
	.probe = azera_audio_probe,
};

static int __init azera_saf7730_init(void)
{
	int ret;

	ret = spi_register_driver(&ak5701_spi_driver);
	if (ret)
		return ret;

	ret = platform_driver_register(&saf7730_codec_driver);
	if (ret)
		goto err_spi;

	ret = platform_driver_register(&azera_audio_driver);
	if (ret)
		goto err_codec;

	pr_info("azera_saf7730: Hyundai Azera HG SAF7730 + AK5701 audio drivers registered\n");
	return 0;

err_codec:
	platform_driver_unregister(&saf7730_codec_driver);
err_spi:
	spi_unregister_driver(&ak5701_spi_driver);
	return ret;
}

static void __exit azera_saf7730_exit(void)
{
	platform_driver_unregister(&azera_audio_driver);
	platform_driver_unregister(&saf7730_codec_driver);
	spi_unregister_driver(&ak5701_spi_driver);
}

module_init(azera_saf7730_init);
module_exit(azera_saf7730_exit);

MODULE_DESCRIPTION("Hyundai Azera HG SAF7730 + AK5701 OMAP3530 ASoC Audio Driver");
MODULE_LICENSE("GPL");
