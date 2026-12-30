// SPDX-License-Identifier: GPL-2.0-only
/*
 * Clean-room Linux serdev Driver for 2013 Hyundai Azera HG Micom (MIM1:/MIM2:)
 * Hardware: TI OMAP3530 UART1 (0x4806A000, IRQ 72), 38400 bps 8N1, no flow control.
 *
 * Clean-room specification derived from static hardware interface analysis of
 * omap2430_micommgr_cdp.dll (see linux-bsp/specs/MICOM-MIM-SPEC.md).
 *
 * Wire protocol summary (VERIFIED FROM omap2430_micommgr_cdp.dll):
 *  - Sync byte:   0x16 (ASCII SYN)
 *  - Checksum:    8-bit XOR of all bytes AFTER 0x16 and BEFORE checksum
 *  - Data frame:  [0x16] [FN] [DEV_ID] [DATA_L] [PAYLOAD (DATA_L bytes)] [XOR]
 *                 Userspace sees [DEV_ID, DATA_L, PAYLOAD...] (DATA_L + 2 bytes;
 *                 valid userspace write length 3..257 bytes).
 *  - ACK frame:   [0x16] [FN] [0x06] [FN ^ 0x06]
 *                 On RX, driver queues a 4-byte RST frame [0x16, tx_fn, 0x01, tx_fn ^ 0x01].
 *  - RST frame:   [0x16] [FN] [0x01] [FN ^ 0x01]
 *                 On RX, synchronizes expected rx_fn = FN.
 *  - TX pacing:   Minimum 6 ms inter-frame gap between UART TX bursts.
 *  - Demuxing:    DEV_ID == 0xA1 -> /dev/azera-micom-cd (MIM2:)
 *                 Exact 60 02 61 03 -> Force Update event (not queued to MIM1:)
 *                 All other frames -> /dev/azera-micom (MIM1:) + Linux input/sysfs hooks.
 */

#include <linux/delay.h>
#include <linux/fs.h>
#include <linux/input.h>
#include <linux/kfifo.h>
#include <linux/ktime.h>
#include <linux/miscdevice.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/poll.h>
#include <linux/serdev.h>
#include <linux/slab.h>
#include <linux/spinlock.h>
#include <linux/uaccess.h>
#include <linux/wait.h>
#include <linux/workqueue.h>

/* VERIFIED FROM omap2430_micommgr_cdp.dll */
#define MIM_BAUDRATE			38400U /* MIM_Open @ 0xC0934C78 (0x9600) */
#define MIM_SYN				0x16U  /* sub_c093320c @ 0xC0933220 */
#define MIM_FRAME_RST			0x01U  /* sub_c093320c @ 0xC09332A0 */
#define MIM_FRAME_ACK			0x06U  /* sub_c093320c @ 0xC0933268 */
#define MIM_MIN_APP_LEN			3U     /* MIM_Write @ 0xC0934EF0 */
#define MIM_MAX_APP_LEN			257U   /* MIM_Write @ 0xC0934EF4 (3 + 0xFE) */
#define MIM_MAX_WIRE_LEN		260U   /* 0x104: SYN + FN + 257 + XOR */
#define MIM_TX_GAP_MS			6U     /* MIM_Write @ 0xC0934F84 & TransThread @ 0xC09333D0 */
#define MIM_RX_RING_SLOTS		20U    /* Init_MicomManager @ 0xC09354B0 (20 slots) */
#define MIM_RAW_BUF_SIZE		2048U  /* Init_MicomManager @ 0xC0935448 (0x800) */

/* Known application device IDs (VERIFIED FROM omap2430_micommgr_cdp.dll & runtime C sources) */
#define MIM_DEV_FORCE_UPDATE		0x60U
#define MIM_DEV_CD_DECK			0xA1U  /* Demuxed to MIM2: @ 0xC09336E8 */
#define MIM_DEV_MEDIA_KEYS		0xADU
#define MIM_DEV_SOUND_DSP		0xD0U
#define MIM_DEV_SYSTEM			0xE0U

static bool permissive_checksum;
module_param(permissive_checksum, bool, 0644);
MODULE_PARM_DESC(permissive_checksum,
		 "Deliver data frames even on XOR checksum mismatch (matches OEM WinCE quirk)");

struct mim_pkt {
	u16 len;
	u8 data[MIM_MAX_APP_LEN];
};

struct mim_channel {
	struct miscdevice miscdev;
	struct azera_micom *parent;
	spinlock_t rx_lock;
	wait_queue_head_t rx_wait;
	struct mim_pkt ring[MIM_RX_RING_SLOTS];
	u32 head;
	u32 tail;
	u32 dropped;
	bool is_cd_channel;
};

struct azera_micom {
	struct serdev_device *serdev;
	struct input_dev *input;
	struct mim_channel ch_main; /* /dev/azera-micom    (MIM1:) */
	struct mim_channel ch_cd;   /* /dev/azera-micom-cd (MIM2:, 0xA1) */

	/* Raw UART RX parser buffer */
	spinlock_t parse_lock;
	u8 raw_buf[MIM_RAW_BUF_SIZE];
	size_t raw_len;

	/* Serialized TX state with 6 ms inter-frame guard */
	struct mutex tx_lock;
	ktime_t last_tx_time;
	u8 tx_fn;
	u8 rx_fn;

	/* Pending 4-byte RST reply triggered by incoming 0x06 ACK frame */
	struct work_struct rst_work;
	atomic_t rst_pending;

	/* Pending E0 01 08 watchdog pong triggered by incoming E0 xx 18 (UComH @ 0x1e6f8) */
	struct work_struct wdt_work;
	atomic_t wdt_pending;
	u32 wdt_pongs;

	/* Vehicle state telemetry exposed via sysfs */
	u32 rx_chksum_errors;
	u32 rx_sync_errors;
	u32 force_update_count;
	u8 desktop_seq_state;   /* OEM UComH @ 0x1af58: MAP,ROUTE*2,DEST*2,MAP,ROUTE*2,DEST*2,MAP */
	u8 calib_seq_state;     /* OEM UComH @ 0x1ae68: MAP,DEST*2,ROUTE*2,MAP,DEST*2,ROUTE*2,MAP */
	int acc_state;     /* -1 unknown, 0 off (E0:11), >=1 raw E0:12 value */
	int reverse_gear;  /* -1 unknown, 0 forward/neutral, 1 reverse (E0:95 bit 2) */
};

/* VERIFIED FROM sub_c09331d4 @ 0xC09331D4 */
static u8 mim_xor_checksum(const u8 *buf, size_t len)
{
	u8 x = 0;
	size_t i;

	for (i = 0; i < len; i++)
		x ^= buf[i];
	return x;
}

static void mim_channel_push(struct mim_channel *ch, const u8 *app, u16 len)
{
	unsigned long flags;
	u32 next_head;

	if (len < MIM_MIN_APP_LEN || len > MIM_MAX_APP_LEN)
		return;

	spin_lock_irqsave(&ch->rx_lock, flags);
	next_head = (ch->head + 1U) % MIM_RX_RING_SLOTS;
	if (next_head == ch->tail) {
		ch->dropped++;
	} else {
		ch->ring[ch->head].len = len;
		memcpy(ch->ring[ch->head].data, app, len);
		ch->head = next_head;
	}
	spin_unlock_irqrestore(&ch->rx_lock, flags);

	wake_up_interruptible(&ch->rx_wait);
}

static int mim_send_raw_locked(struct azera_micom *m, const u8 *wire, size_t wire_len)
{
	s64 elapsed_us;
	int ret;

	/* Enforce verified 6 ms inter-frame TX gap (0xC0934F78 & 0xC09333C4) */
	if (m->last_tx_time) {
		elapsed_us = ktime_us_delta(ktime_get(), m->last_tx_time);
		if (elapsed_us >= 0 && elapsed_us < (s64)(MIM_TX_GAP_MS * 1000U)) {
			u32 rem_us = (u32)(MIM_TX_GAP_MS * 1000U - elapsed_us);
			usleep_range(rem_us, rem_us + 500U);
		}
	}

	ret = serdev_device_write(m->serdev, wire, wire_len, msecs_to_jiffies(250));
	serdev_device_wait_until_sent(m->serdev, msecs_to_jiffies(250));
	m->last_tx_time = ktime_get();

	if (ret < 0)
		return ret;
	if ((size_t)ret != wire_len)
		return -EIO;
	return 0;
}

/*
 * Send a userspace/in-kernel application packet [DEV_ID, DATA_L, PAYLOAD...]
 * wrapped in [0x16, tx_fn, app..., xor].
 */
int azera_micom_send_frame(struct azera_micom *m, const u8 *app, size_t app_len)
{
	u8 wire[MIM_MAX_WIRE_LEN];
	int ret;

	if (!m || !app || app_len < MIM_MIN_APP_LEN || app_len > MIM_MAX_APP_LEN)
		return -EINVAL;
	if (app[1] == 0 || (size_t)app[1] + 2U != app_len)
		return -EINVAL;

	mutex_lock(&m->tx_lock);
	wire[0] = MIM_SYN;
	wire[1] = m->tx_fn;
	memcpy(&wire[2], app, app_len);
	wire[2 + app_len] = mim_xor_checksum(&wire[1], app_len + 1U);
	m->tx_fn = (u8)((m->tx_fn + 1U) & 0xFFU);

	ret = mim_send_raw_locked(m, wire, app_len + 3U);
	mutex_unlock(&m->tx_lock);
	return ret;
}
EXPORT_SYMBOL_GPL(azera_micom_send_frame);

/*
 * VERIFIED FROM MIM_RcvThread @ 0xC0933688..0xC09336C0 & MIM_TransThread @ 0xC0933388:
 * Incoming 0x06 ACK frame triggers an AP -> Micom 4-byte RST frame
 * [0x16, tx_fn, 0x01, tx_fn ^ 0x01].
 */
static void mim_rst_work_fn(struct work_struct *work)
{
	struct azera_micom *m = container_of(work, struct azera_micom, rst_work);
	u8 rst[4];

	mutex_lock(&m->tx_lock);
	rst[0] = MIM_SYN;
	rst[1] = m->tx_fn;
	rst[2] = MIM_FRAME_RST;
	rst[3] = rst[1] ^ MIM_FRAME_RST;
	atomic_set(&m->rst_pending, 0);
	mim_send_raw_locked(m, rst, sizeof(rst));
	mutex_unlock(&m->tx_lock);
}

/*
 * VERIFIED FROM OEM UComH_New.exe @ 0x44408[7] -> 0x1e6f8..0x1e748:
 * Micom sends periodic E0 xx 18 watchdog poll; AP must reply E0 01 08 or Micom
 * hardware-resets the OMAP3530 headunit after ~2 minutes.
 */
static void mim_wdt_work_fn(struct work_struct *work)
{
	struct azera_micom *m = container_of(work, struct azera_micom, wdt_work);
	static const u8 wdt_pong[3] = { 0xE0, 0x01, 0x08 };

	atomic_set(&m->wdt_pending, 0);
	if (azera_micom_send_frame(m, wdt_pong, sizeof(wdt_pong)) == 0)
		m->wdt_pongs++;
}

static void mim_report_key(struct input_dev *input, unsigned int code)
{
	if (!input)
		return;
	input_report_key(input, code, 1);
	input_sync(input);
	input_report_key(input, code, 0);
	input_sync(input);
}

/*
 * Exact OEM Hyundai Azera HG UComH_New.exe desktop shortcut state machines:
 *   - 0x1af58 ("Exit to explor shell"):
 *       DEV_ID=0x60: MAP(0x1F) -> ROUTE(0x1E)x2 -> DEST(0x38)x2 ->
 *                    MAP(0x1F) -> ROUTE(0x1E)x2 -> DEST(0x38)x2 -> MAP(0x1F)
 *   - 0x1ae68 ("Exit to Calibration shell"):
 *       DEV_ID=0x60: MAP(0x1F) -> DEST(0x38)x2 -> ROUTE(0x1E)x2 ->
 *                    MAP(0x1F) -> DEST(0x38)x2 -> ROUTE(0x1E)x2 -> MAP(0x1F)
 */
static bool mim_step_oem_seq(u8 *st, u8 fun, u8 mid1, u8 mid2)
{
	u8 s = *st;

	if (fun == 0x1F) {
		if (s == 0 || s == 1)
			s = 1;
		else if (s == 5)
			s = 6;
		else if (s == 10)
			s = 11;
		else
			s = 0;
	} else if (fun == mid1) {
		if (s == 1)
			s = 2;
		else if (s == 2)
			s = 3;
		else if (s == 6)
			s = 7;
		else if (s == 7)
			s = 8;
		else
			s = 0;
	} else if (fun == mid2) {
		if (s == 3)
			s = 4;
		else if (s == 4)
			s = 5;
		else if (s == 8)
			s = 9;
		else if (s == 9)
			s = 10;
		else
			s = 0;
	} else {
		return false;
	}

	if (s == 11) {
		*st = 0;
		return true;
	}
	*st = s;
	return false;
}

static void mim_observe_events(struct azera_micom *m, const u8 *app, u16 len)
{
	u8 dev_id = app[0];
	u8 fun = app[2];

	/* VERIFIED FROM lifecycle.c / ucomh-media.c / UComH_New.exe @ 0x1af58 */
	if (dev_id == MIM_DEV_FORCE_UPDATE) {
		/* Physical dash buttons: 0x1F=MAP/VOICE, 0x1E=ROUTE, 0x38=DEST */
		if (mim_step_oem_seq(&m->desktop_seq_state, fun, 0x1E, 0x38) ||
		    mim_step_oem_seq(&m->calib_seq_state, fun, 0x38, 0x1E)) {
			dev_notice(&m->serdev->dev,
				   "Received OEM MAP/ROUTE/DEST desktop shortcut -> KEY_ESC\n");
			mim_report_key(m->input, KEY_ESC);
		}
	} else if (dev_id == MIM_DEV_SYSTEM) {
		if (fun == 0x11) {
			m->acc_state = 0;
			mim_report_key(m->input, KEY_POWER);
		} else if (fun == 0x12 && len >= 4) {
			m->acc_state = app[3];
		} else if (fun == 0x18) {
			if (atomic_cmpxchg(&m->wdt_pending, 0, 1) == 0)
				schedule_work(&m->wdt_work);
		} else if (fun == 0x95 && len >= 5) {
			/* Bit 2 = reverse gear (ucomh-media.c L92) */
			int rev = (app[3] >> 2) & 1;
			if (m->reverse_gear != rev) {
				m->reverse_gear = rev;
				sysfs_notify(&m->serdev->dev.kobj, NULL, "reverse_gear");
			}
		}
	} else if (dev_id == MIM_DEV_MEDIA_KEYS && len >= 4) {
		/* VERIFIED FROM ucomh-media.c L96..L97 */
		if (fun == 0x52) {
			if (app[3] == 1)
				mim_report_key(m->input, KEY_NEXTSONG);
			else if (app[3] == 0)
				mim_report_key(m->input, KEY_PREVIOUSSONG);
		} else if (fun == 0x58) {
			mim_report_key(m->input, KEY_SHUFFLE);
		}
	}
	/* TODO: hardware test additional steering-wheel keys (Vol+/-, Mode, Voice, BT) on live car */
}

static void mim_dispatch_data_frame(struct azera_micom *m, const u8 *app, u16 len)
{
	/*
	 * VERIFIED FROM MIM_RcvThread @ 0xC093375C..0xC09337B8:
	 * Exact 4-byte frame 60 02 61 03 is Force Update / Admin shortcut (AVN_Force_Update).
	 * Emit KEY_ESC and forward to /dev/azera-micom so Linux UI can open Desktop immediately.
	 */
	if (len == 4 && app[0] == MIM_DEV_FORCE_UPDATE && app[1] == 0x02 &&
	    app[2] == 0x61 && app[3] == 0x03) {
		m->force_update_count++;
		dev_notice(&m->serdev->dev, "Received Micom force-update frame (60 02 61 03) -> KEY_ESC\n");
		mim_report_key(m->input, KEY_ESC);
		sysfs_notify(&m->serdev->dev.kobj, NULL, "force_update");
		mim_channel_push(&m->ch_main, app, len);
		return;
	}

	/* VERIFIED @ 0xC09336E8: DEV_ID 0xA1 routes exclusively to MIM2: */
	if (app[0] == MIM_DEV_CD_DECK) {
		mim_channel_push(&m->ch_cd, app, len);
		return;
	}

	mim_observe_events(m, app, len);
	mim_channel_push(&m->ch_main, app, len);
}

/*
 * Consume as many complete frames as possible from m->raw_buf[0..m->raw_len-1].
 * Caller holds m->parse_lock.
 */
static void mim_parse_raw_locked(struct azera_micom *m)
{
	while (m->raw_len >= 4) {
		u8 *b = m->raw_buf;
		size_t consume = 0;

		/* 1. Sync hunt for 0x16 (VERIFIED @ 0xC093321C..0xC093325C) */
		if (b[0] != MIM_SYN) {
			size_t i;
			for (i = 1; i < m->raw_len; i++) {
				if (b[i] == MIM_SYN)
					break;
			}
			m->rx_sync_errors++;
			consume = i;
			goto shift;
		}

		/* 2. 4-byte ACK frame (0x06) -> trigger RST reply */
		if (b[2] == MIM_FRAME_ACK) {
			u8 expect = b[1] ^ MIM_FRAME_ACK;
			if (b[3] != expect) {
				m->rx_chksum_errors++;
				dev_warn_ratelimited(&m->serdev->dev,
						     "ACK checksum error: got 0x%02x expected 0x%02x\n",
						     b[3], expect);
			}
			if (b[3] == expect || permissive_checksum) {
				if (atomic_cmpxchg(&m->rst_pending, 0, 1) == 0)
					schedule_work(&m->rst_work);
			}
			consume = 4;
			goto shift;
		}

		/* 3. 4-byte RST frame (0x01) -> resync rx_fn */
		if (b[2] == MIM_FRAME_RST) {
			u8 expect = b[1] ^ MIM_FRAME_RST;
			if (b[3] != expect) {
				m->rx_chksum_errors++;
				dev_warn_ratelimited(&m->serdev->dev,
						     "RST checksum error: got 0x%02x expected 0x%02x\n",
						     b[3], expect);
			}
			if (b[3] == expect || permissive_checksum)
				m->rx_fn = b[1];
			consume = 4;
			goto shift;
		}

		/* 4. Variable-length Data frame: total wire length = b[3] + 5 */
		{
			size_t data_l = b[3];
			size_t wire_len = data_l + 5U;
			u8 calc;

			if (wire_len > MIM_MAX_WIRE_LEN || data_l == 0) {
				/* Invalid length byte: drop SYN and resync */
				m->rx_sync_errors++;
				consume = 1;
				goto shift;
			}
			if (m->raw_len < wire_len)
				break; /* Incomplete frame: wait for more UART bytes */

			calc = mim_xor_checksum(&b[1], data_l + 3U);
			if (calc != b[data_l + 4U]) {
				m->rx_chksum_errors++;
				dev_warn_ratelimited(&m->serdev->dev,
						     "Data frame checksum error: calc 0x%02x != 0x%02x\n",
						     calc, b[data_l + 4U]);
				if (!permissive_checksum) {
					consume = wire_len;
					goto shift;
				}
			}

			m->rx_fn = (u8)((m->rx_fn + 1U) & 0xFFU);
			mim_dispatch_data_frame(m, &b[2], (u16)(data_l + 2U));
			consume = wire_len;
		}

shift:
		if (consume < m->raw_len)
			memmove(m->raw_buf, m->raw_buf + consume, m->raw_len - consume);
		m->raw_len -= consume;
	}
}

static int azera_micom_receive_buf(struct serdev_device *serdev,
				   const unsigned char *buf, size_t count)
{
	struct azera_micom *m = serdev_device_get_drvdata(serdev);
	unsigned long flags;
	size_t copied = 0;

	spin_lock_irqsave(&m->parse_lock, flags);
	while (copied < count) {
		size_t space = MIM_RAW_BUF_SIZE - m->raw_len;
		size_t chunk;

		if (space == 0) {
			/* Overflow protection: drop oldest byte and resync */
			memmove(m->raw_buf, m->raw_buf + 1, MIM_RAW_BUF_SIZE - 1);
			m->raw_len = MIM_RAW_BUF_SIZE - 1;
			space = 1;
		}
		chunk = min(count - copied, space);
		memcpy(m->raw_buf + m->raw_len, buf + copied, chunk);
		m->raw_len += chunk;
		copied += chunk;

		mim_parse_raw_locked(m);
	}
	spin_unlock_irqrestore(&m->parse_lock, flags);

	return (int)copied;
}

static const struct serdev_device_ops azera_micom_serdev_ops = {
	.receive_buf = azera_micom_receive_buf,
	.write_wakeup = serdev_device_write_wakeup,
};

/* =========================================================================
 * Character Device Interface (/dev/azera-micom & /dev/azera-micom-cd)
 * ========================================================================= */

static struct mim_channel *file_to_mim_channel(struct file *filp)
{
	return container_of(filp->private_data, struct mim_channel, miscdev);
}

static bool mim_channel_has_data(struct mim_channel *ch)
{
	unsigned long flags;
	bool ready;

	spin_lock_irqsave(&ch->rx_lock, flags);
	ready = (ch->head != ch->tail);
	spin_unlock_irqrestore(&ch->rx_lock, flags);
	return ready;
}

static ssize_t mim_chr_read(struct file *filp, char __user *ubuf,
			    size_t count, loff_t *ppos)
{
	struct mim_channel *ch = file_to_mim_channel(filp);
	struct mim_pkt pkt;
	unsigned long flags;
	int ret;

	if (!mim_channel_has_data(ch)) {
		if (filp->f_flags & O_NONBLOCK)
			return -EAGAIN;
		ret = wait_event_interruptible(ch->rx_wait, mim_channel_has_data(ch));
		if (ret)
			return ret;
	}

	spin_lock_irqsave(&ch->rx_lock, flags);
	if (ch->head == ch->tail) {
		spin_unlock_irqrestore(&ch->rx_lock, flags);
		return -EAGAIN;
	}
	pkt = ch->ring[ch->tail];
	if (count < pkt.len) {
		spin_unlock_irqrestore(&ch->rx_lock, flags);
		return -EMSGSIZE;
	}
	ch->tail = (ch->tail + 1U) % MIM_RX_RING_SLOTS;
	spin_unlock_irqrestore(&ch->rx_lock, flags);

	if (copy_to_user(ubuf, pkt.data, pkt.len))
		return -EFAULT;
	return pkt.len;
}

static ssize_t mim_chr_write(struct file *filp, const char __user *ubuf,
			     size_t count, loff_t *ppos)
{
	struct mim_channel *ch = file_to_mim_channel(filp);
	u8 kbuf[MIM_MAX_APP_LEN];
	int ret;

	if (count < MIM_MIN_APP_LEN || count > MIM_MAX_APP_LEN)
		return -EINVAL;
	if (copy_from_user(kbuf, ubuf, count))
		return -EFAULT;

	ret = azera_micom_send_frame(ch->parent, kbuf, count);
	if (ret)
		return ret;
	return (ssize_t)count;
}

static __poll_t mim_chr_poll(struct file *filp, poll_table *wait)
{
	struct mim_channel *ch = file_to_mim_channel(filp);
	__poll_t mask = EPOLLOUT | EPOLLWRNORM;

	poll_wait(filp, &ch->rx_wait, wait);
	if (mim_channel_has_data(ch))
		mask |= EPOLLIN | EPOLLRDNORM;
	return mask;
}

static const struct file_operations mim_chr_fops = {
	.owner = THIS_MODULE,
	.read = mim_chr_read,
	.write = mim_chr_write,
	.poll = mim_chr_poll,
};

/* =========================================================================
 * Sysfs Telemetry Attributes
 * ========================================================================= */

static ssize_t acc_state_show(struct device *dev,
			      struct device_attribute *attr, char *buf)
{
	struct azera_micom *m = dev_get_drvdata(dev);
	return sysfs_emit(buf, "%d\n", m->acc_state);
}
static DEVICE_ATTR_RO(acc_state);

static ssize_t reverse_gear_show(struct device *dev,
				 struct device_attribute *attr, char *buf)
{
	struct azera_micom *m = dev_get_drvdata(dev);
	return sysfs_emit(buf, "%d\n", m->reverse_gear);
}
static DEVICE_ATTR_RO(reverse_gear);

static ssize_t force_update_show(struct device *dev,
				 struct device_attribute *attr, char *buf)
{
	struct azera_micom *m = dev_get_drvdata(dev);
	return sysfs_emit(buf, "%u\n", m->force_update_count);
}
static DEVICE_ATTR_RO(force_update);

static struct attribute *azera_micom_attrs[] = {
	&dev_attr_acc_state.attr,
	&dev_attr_reverse_gear.attr,
	&dev_attr_force_update.attr,
	NULL,
};
ATTRIBUTE_GROUPS(azera_micom);

static int mim_channel_register(struct azera_micom *m, struct mim_channel *ch,
				const char *name, bool is_cd)
{
	ch->parent = m;
	ch->is_cd_channel = is_cd;
	spin_lock_init(&ch->rx_lock);
	init_waitqueue_head(&ch->rx_wait);
	ch->miscdev.minor = MISC_DYNAMIC_MINOR;
	ch->miscdev.name = name;
	ch->miscdev.fops = &mim_chr_fops;
	ch->miscdev.parent = &m->serdev->dev;
	return misc_register(&ch->miscdev);
}

static int azera_micom_probe(struct serdev_device *serdev)
{
	struct azera_micom *m;
	int ret;

	m = devm_kzalloc(&serdev->dev, sizeof(*m), GFP_KERNEL);
	if (!m)
		return -ENOMEM;

	m->serdev = serdev;
	m->acc_state = -1;
	m->reverse_gear = -1;
	spin_lock_init(&m->parse_lock);
	mutex_init(&m->tx_lock);
	INIT_WORK(&m->rst_work, mim_rst_work_fn);
	INIT_WORK(&m->wdt_work, mim_wdt_work_fn);
	serdev_device_set_drvdata(serdev, m);
	serdev_device_set_client_ops(serdev, &azera_micom_serdev_ops);

	m->input = devm_input_allocate_device(&serdev->dev);
	if (!m->input)
		return -ENOMEM;

	m->input->name = "Hyundai Azera HG Micom Keys";
	m->input->phys = "azera-micom/input0";
	m->input->id.bustype = BUS_RS232;
	input_set_capability(m->input, EV_KEY, KEY_POWER);
	input_set_capability(m->input, EV_KEY, KEY_NEXTSONG);
	input_set_capability(m->input, EV_KEY, KEY_PREVIOUSSONG);
	input_set_capability(m->input, EV_KEY, KEY_SHUFFLE);
	input_set_capability(m->input, EV_KEY, KEY_ESC);
	input_set_capability(m->input, EV_KEY, KEY_HOMEPAGE);

	ret = input_register_device(m->input);
	if (ret)
		return ret;

	ret = serdev_device_open(serdev);
	if (ret)
		return ret;

	/* VERIFIED FROM omap2430_micommgr_cdp.dll MIM_Open @ 0xC0934C78..0xC0934CD8 */
	serdev_device_set_baudrate(serdev, MIM_BAUDRATE);
	serdev_device_set_flow_control(serdev, false);
	serdev_device_set_parity(serdev, SERDEV_PARITY_NONE);

	ret = mim_channel_register(m, &m->ch_main, "azera-micom", false);
	if (ret)
		goto err_close;

	ret = mim_channel_register(m, &m->ch_cd, "azera-micom-cd", true);
	if (ret)
		goto err_unreg_main;

	/*
	 * Send verified Hyundai AP Boot-Alive (E0 01 03) + ACC_ON (E0 01 02) +
	 * System Status (E0 01 85) + Sound Query (D0 01 49) immediately on probe
	 * so the vehicle Micom keeps AP power alive and never watchdog-resets
	 * the headunit during Linux startup.
	 */
	{
		static const u8 alive_frame[] = { 0xE0, 0x01, 0x03 };
		static const u8 acc_frame[]   = { 0xE0, 0x01, 0x02 };
		static const u8 sys_query[]   = { 0xE0, 0x01, 0x85 };
		static const u8 snd_query[]   = { 0xD0, 0x01, 0x49 };

		(void)azera_micom_send_frame(m, alive_frame, sizeof(alive_frame));
		(void)azera_micom_send_frame(m, acc_frame, sizeof(acc_frame));
		(void)azera_micom_send_frame(m, sys_query, sizeof(sys_query));
		(void)azera_micom_send_frame(m, snd_query, sizeof(snd_query));
	}
	dev_info(&serdev->dev, "Hyundai Azera HG Micom UART1 driver ready (38400 8N1, E0:03+E0:02 alive + E0:18->08 wdt)\n");
	return 0;

err_unreg_main:
	misc_deregister(&m->ch_main.miscdev);
err_close:
	serdev_device_close(serdev);
	return ret;
}

static void azera_micom_remove(struct serdev_device *serdev)
{
	struct azera_micom *m = serdev_device_get_drvdata(serdev);

	cancel_work_sync(&m->wdt_work);
	cancel_work_sync(&m->rst_work);
	misc_deregister(&m->ch_cd.miscdev);
	misc_deregister(&m->ch_main.miscdev);
	serdev_device_close(serdev);
}

static const struct of_device_id azera_micom_of_match[] = {
	{ .compatible = "hyundai,azera-hg-micom" },
	{ }
};
MODULE_DEVICE_TABLE(of, azera_micom_of_match);

static struct serdev_device_driver azera_micom_driver = {
	.probe = azera_micom_probe,
	.remove = azera_micom_remove,
	.driver = {
		.name = "azera-micom",
		.of_match_table = azera_micom_of_match,
		.dev_groups = azera_micom_groups,
	},
};
static int __init azera_micom_init(void)
{
	int ret;

	ret = serdev_device_driver_register(&azera_micom_driver);
	if (!ret)
		pr_info("azera_micom: Hyundai Azera HG UART1 Micom driver registered\n");
	return ret;
}

static void __exit azera_micom_exit(void)
{
	serdev_device_driver_unregister(&azera_micom_driver);
}

module_init(azera_micom_init);
module_exit(azera_micom_exit);

MODULE_DESCRIPTION("Hyundai Azera HG Micom UART1 (MIM1/MIM2) Serdev Driver");
MODULE_LICENSE("GPL");
