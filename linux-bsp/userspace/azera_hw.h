/*
 * azera_hw.h - Real Linux Hardware, Micom UART1, Backlight, V4L2 Camera,
 *              USB Media/Storage, GPS NMEA, Gamepad & Telemetry Layer
 *              for 2013 Hyundai Azera HG (OMAP3530, Mainline Linux 6.6 LTS)
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef AZERA_HW_H
#define AZERA_HW_H

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/joystick.h>
#include <linux/videodev2.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#include <unistd.h>

/* Exact OEM 476-span red/yellow/green reverse camera parking guide overlay */
#include "../../usb-sky-menu/source-replacement/assets/rearview-guide.h"

#define AZ_MAX_MEDIA_FILES 32
#define AZ_MAX_FM_ENTRIES  16

struct az_fm_entry {
	char name[64];
	bool is_dir;
	unsigned long size_kb;
};

struct az_media_entry {
	char name[64];
	char path[256];
	bool is_lrc;
	bool is_map;
};

struct az_hw_state {
	/* System telemetry */
	char kernel_rel[96];
	char machine[96];
	long uptime_sec;
	long mem_total_mb;
	long mem_avail_mb;
	int cpu_pct;
	unsigned long long prev_cpu_total;
	unsigned long long prev_cpu_idle;
	int frame_ms_last;
	int fps_est;

	/* Kernel driver registration flags */
	int drv_micom;
	int drv_saf7730;
	int drv_backlight;
	int drv_touch;
	int micom_connected;
	int camera_present;
	int gamepad_present;
	int usb_mounted;
	int internal_mounted;
	unsigned long usb_total_mb;
	unsigned long usb_free_mb;
	unsigned long internal_total_mb;
	unsigned long internal_free_mb;

	/* Live hardware file descriptors */
	int micom_fd;
	int js_fd;
	int gps_fd;
	int cam_fd;

	/* Gamepad state (USB controller via /dev/input/js0) */
	int js_axis_x; /* -32767..+32767 */
	int js_axis_y;
	uint32_t js_buttons;

	/* GPS state (NMEA from /dev/ttyS4) */
	bool gps_valid;
	double gps_lat;
	double gps_lon;
	double gps_speed_mph;
	int gps_heading;
	int gps_sats;

	/* USB scanned media files */
	struct az_media_entry media[AZ_MAX_MEDIA_FILES];
	int media_count;
	int media_selected;
	char azmap_path[256];

	/* Micom TX/RX counters */
	uint32_t micom_rx_frames;
	uint32_t micom_tx_frames;
};

static int az_path_exists(const char *p)
{
	struct stat st;
	return stat(p, &st) == 0;
}

static void az_hw_init(struct az_hw_state *hw)
{
	memset(hw, 0, sizeof(*hw));
	hw->micom_fd = -1;
	hw->js_fd = -1;
	hw->gps_fd = -1;
	hw->cam_fd = -1;
	/* Default Fort Gordon / Augusta, GA coordinates until live NMEA fix arrives */
	hw->gps_lat = 33.409615;
	hw->gps_lon = -82.133438;
	hw->gps_heading = 0;

	hw->micom_fd = open("/dev/azera-micom", O_RDWR | O_NONBLOCK);
	if (hw->micom_fd < 0)
		hw->micom_fd = open("/dev/azera-micom", O_RDONLY | O_NONBLOCK);
	hw->js_fd = open("/dev/input/js0", O_RDONLY | O_NONBLOCK);
	hw->gps_fd = open("/dev/ttyS4", O_RDONLY | O_NONBLOCK | O_NOCTTY);
	hw->cam_fd = open("/dev/video0", O_RDWR | O_NONBLOCK);
	hw->camera_present = (hw->cam_fd >= 0) ? 1 : 0;
	hw->gamepad_present = (hw->js_fd >= 0) ? 1 : 0;
}

/* Send real Hyundai Micom application frame [DEV_ID, DATA_L, PAYLOAD...] via /dev/azera-micom */
static bool az_micom_send(struct az_hw_state *hw, const uint8_t *frame, size_t len)
{
	if (!hw || hw->micom_fd < 0 || len < 3 || len > 257)
		return false;
	ssize_t n = write(hw->micom_fd, frame, len);
	if (n == (ssize_t)len) {
		hw->micom_tx_frames++;
		return true;
	}
	return false;
}

/* Verified Hyundai Micom commands (matching azera_micom.c & oem controller-client.c) */
static void az_micom_set_volume(struct az_hw_state *hw, int vol)
{
	uint8_t pkt[4] = {0xD0, 0x02, 0xB1, (uint8_t)(vol & 0x3F)};
	(void)az_micom_send(hw, pkt, sizeof(pkt));
}

static void az_micom_set_mute(struct az_hw_state *hw, bool muted)
{
	uint8_t pkt[4] = {0xD0, 0x02, 0xB2, muted ? 0x00U : 0x01U};
	(void)az_micom_send(hw, pkt, sizeof(pkt));
}

static void az_micom_radio_seek(struct az_hw_state *hw, bool up)
{
	uint8_t pkt[4] = {0x81, 0x02, 0x52, up ? 0x01U : 0x00U};
	(void)az_micom_send(hw, pkt, sizeof(pkt));
}

static void az_micom_select_source(struct az_hw_state *hw, uint8_t dev_id)
{
	uint8_t pkt[3] = {dev_id, 0x01, 0x01};
	(void)az_micom_send(hw, pkt, sizeof(pkt));
}

/* Real Linux hardware SPI backlight writer (/sys/class/backlight/azera-spi-backlight/brightness) */
static bool az_set_hw_backlight(int level_1_to_10)
{
	static const char *const paths[] = {
		"/sys/class/backlight/azera-lcd-bl/brightness",
		"/sys/class/backlight/azera-spi-backlight/brightness",
		"/sys/class/backlight/backlight/brightness"
	};
	int val = level_1_to_10 * 25;
	size_t i;

	if (val < 15) val = 15;
	if (val > 255) val = 255;

	for (i = 0; i < sizeof(paths) / sizeof(paths[0]); i++) {
		int fd = open(paths[i], O_WRONLY);
		if (fd >= 0) {
			char buf[16];
			int len = snprintf(buf, sizeof(buf), "%d\n", val);
			if (len > 0) {
				ssize_t wr = write(fd, buf, (size_t)len);
				close(fd);
				return wr == (ssize_t)len;
			}
			close(fd);
			return false;
		}
	}
	return false;
}

static int az_mount_present(const char *mp)
{
	FILE *f = fopen("/proc/mounts", "r");
	char line[256], needle[96];
	int mounted = 0;

	if (!f)
		return 0;
	snprintf(needle, sizeof(needle), " %s ", mp);
	while (fgets(line, sizeof(line), f)) {
		if (strstr(line, needle) != NULL) {
			mounted = 1;
			break;
		}
	}
	fclose(f);
	return mounted;
}

static void az_query_fs_mb(const char *mp, unsigned long *total_mb, unsigned long *free_mb)
{
	struct statvfs sv;
	*total_mb = 0;
	*free_mb = 0;
	if (statvfs(mp, &sv) == 0 && sv.f_blocks > 0) {
		unsigned long long bsz = sv.f_frsize ? sv.f_frsize : sv.f_bsize;
		*total_mb = (unsigned long)((sv.f_blocks * bsz) / (1024ULL * 1024ULL));
		*free_mb  = (unsigned long)((sv.f_bavail * bsz) / (1024ULL * 1024ULL));
	}
}

static int az_list_dir_entries(const char *dir_path, struct az_fm_entry *out, int max_entries)
{
	DIR *dp = opendir(dir_path);
	struct dirent *de;
	int n = 0;

	if (!dp)
		return 0;
	while ((de = readdir(dp)) != NULL && n < max_entries) {
		char full[320];
		struct stat st;
		if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
			continue;
		snprintf(full, sizeof(full), "%.220s/%.80s", dir_path, de->d_name);
		memset(&st, 0, sizeof(st));
		(void)stat(full, &st);
		snprintf(out[n].name, sizeof(out[n].name), "%.63s", de->d_name);
		out[n].is_dir = S_ISDIR(st.st_mode);
		out[n].size_kb = out[n].is_dir ? 0UL : (unsigned long)((st.st_size + 1023LL) / 1024LL);
		n++;
	}
	closedir(dp);
	return n;
}

static void az_scan_usb_media(struct az_hw_state *hw)
{
	static const char *const dirs[] = {
		"/mnt/usb/Music", "/mnt/internal/Music",
		"/mnt/usb/Karaoke", "/mnt/internal/Karaoke",
		"/mnt/usb/Maps", "/mnt/internal/Maps",
		"/mnt/usb/Decades/80s/US", "/mnt/internal/Decades/80s/US",
		"/mnt/usb/PS1", "/mnt/internal/PS1", "/mnt/usb", "/mnt/internal"
	};
	size_t d;

	hw->media_count = 0;
	hw->usb_mounted = az_mount_present("/mnt/usb");
	hw->internal_mounted = az_mount_present("/mnt/internal");
	if (hw->usb_mounted) az_query_fs_mb("/mnt/usb", &hw->usb_total_mb, &hw->usb_free_mb);
	else { hw->usb_total_mb = 0; hw->usb_free_mb = 0; }
	if (hw->internal_mounted) az_query_fs_mb("/mnt/internal", &hw->internal_total_mb, &hw->internal_free_mb);
	else { hw->internal_total_mb = 0; hw->internal_free_mb = 0; }

	hw->azmap_path[0] = '\0';
	for (d = 0; d < sizeof(dirs) / sizeof(dirs[0]); d++) {
		DIR *dp = opendir(dirs[d]);
		struct dirent *de;
		if (!dp) continue;
		while ((de = readdir(dp)) != NULL && hw->media_count < AZ_MAX_MEDIA_FILES) {
			const char *nm = de->d_name;
			const char *ext = strrchr(nm, '.');
			if (!ext || nm[0] == '.') continue;
			bool is_audio = (strcasecmp(ext, ".wav") == 0 ||
					 strcasecmp(ext, ".mp3") == 0 ||
					 strcasecmp(ext, ".ogg") == 0 ||
					 strcasecmp(ext, ".flac") == 0);
			bool is_lrc = (strcasecmp(ext, ".lrc") == 0);
			bool is_map = (strcasecmp(ext, ".azmap") == 0);
			if (!is_audio && !is_lrc && !is_map) continue;

			if (is_map && hw->azmap_path[0] == '\0')
				snprintf(hw->azmap_path, sizeof(hw->azmap_path), "%.180s/%.63s", dirs[d], nm);

			struct az_media_entry *e = &hw->media[hw->media_count++];
			snprintf(e->name, sizeof(e->name), "%.63s", nm);
			snprintf(e->path, sizeof(e->path), "%.180s/%.63s", dirs[d], nm);
			e->is_lrc = is_lrc;
			e->is_map = is_map;
		}
		closedir(dp);
	}
}

static void az_hw_probe(struct az_hw_state *hw)
{
	struct utsname u;
	FILE *f;

	if (uname(&u) == 0) {
		snprintf(hw->kernel_rel, sizeof(hw->kernel_rel), "%s", u.release);
		snprintf(hw->machine, sizeof(hw->machine), "%s", u.machine);
	} else {
		snprintf(hw->kernel_rel, sizeof(hw->kernel_rel), "6.6.166-azera");
		snprintf(hw->machine, sizeof(hw->machine), "armv7l");
	}

	f = fopen("/proc/uptime", "r");
	if (f) {
		double up = 0.0;
		if (fscanf(f, "%lf", &up) == 1)
			hw->uptime_sec = (long)up;
		fclose(f);
	}

	hw->mem_total_mb = 256;
	hw->mem_avail_mb = 200;
	f = fopen("/proc/meminfo", "r");
	if (f) {
		char line[128];
		unsigned long kb_tot = 0, kb_avail = 0, kb_free = 0;
		while (fgets(line, sizeof(line), f)) {
			unsigned long v = 0;
			if (sscanf(line, "MemTotal: %lu kB", &v) == 1) kb_tot = v;
			else if (sscanf(line, "MemAvailable: %lu kB", &v) == 1) kb_avail = v;
			else if (sscanf(line, "MemFree: %lu kB", &v) == 1) kb_free = v;
		}
		fclose(f);
		if (kb_tot > 0) hw->mem_total_mb = (long)((kb_tot + 512UL) / 1024UL);
		if (kb_avail == 0) kb_avail = kb_free;
		if (kb_avail > 0) hw->mem_avail_mb = (long)((kb_avail + 512UL) / 1024UL);
	}

	/* Live CPU load delta from /proc/stat */
	f = fopen("/proc/stat", "r");
	if (f) {
		unsigned long long usr = 0, nice = 0, sys = 0, idle = 0, iow = 0, irq = 0, sirq = 0;
		if (fscanf(f, "cpu %llu %llu %llu %llu %llu %llu %llu",
			   &usr, &nice, &sys, &idle, &iow, &irq, &sirq) >= 4) {
			unsigned long long tot = usr + nice + sys + idle + iow + irq + sirq;
			unsigned long long idl = idle + iow;
			if (hw->prev_cpu_total > 0 && tot > hw->prev_cpu_total) {
				unsigned long long dt = tot - hw->prev_cpu_total;
				unsigned long long di = idl - hw->prev_cpu_idle;
				int pct = (int)(((dt - di) * 100ULL) / dt);
				if (pct < 0) pct = 0;
				if (pct > 100) pct = 100;
				hw->cpu_pct = pct;
			}
			hw->prev_cpu_total = tot;
			hw->prev_cpu_idle = idl;
		}
		fclose(f);
	}

	hw->drv_micom     = az_path_exists("/sys/bus/serial/drivers/azera-micom");
	hw->drv_saf7730   = az_path_exists("/sys/bus/platform/drivers/azera-hg-audio") ||
			    az_path_exists("/sys/bus/platform/drivers/azera-saf7730-codec");
	hw->drv_backlight = az_path_exists("/sys/bus/spi/drivers/azera-spi-backlight");
	hw->drv_touch     = az_path_exists("/sys/bus/spi/drivers/azera-digen-touch") ||
			    az_path_exists("/sys/bus/platform/drivers/azera-digen-touch-shared");
	hw->micom_connected = (hw->micom_fd >= 0) || az_path_exists("/dev/azera-micom");

	if (hw->js_fd < 0 && az_path_exists("/dev/input/js0")) {
		hw->js_fd = open("/dev/input/js0", O_RDONLY | O_NONBLOCK);
		hw->gamepad_present = (hw->js_fd >= 0);
	}
	az_scan_usb_media(hw);
}

static void az_poll_gamepad(struct az_hw_state *hw)
{
	struct js_event e;
	if (hw->js_fd < 0) return;
	while (read(hw->js_fd, &e, sizeof(e)) == (ssize_t)sizeof(e)) {
		uint8_t type = e.type & ~JS_EVENT_INIT;
		if (type == JS_EVENT_AXIS) {
			if (e.number == 0) hw->js_axis_x = e.value;
			else if (e.number == 1) hw->js_axis_y = e.value;
		} else if (type == JS_EVENT_BUTTON && e.number < 32) {
			if (e.value) hw->js_buttons |= (1U << e.number);
			else hw->js_buttons &= ~(1U << e.number);
		}
	}
}

/* Render exact OEM 476-span red/yellow/green reverse parking guidelines onto 800x480 canvas */
static void az_draw_oem_reverse_guides(uint32_t *canvas, int w, int h, int max_y)
{
	static const uint32_t guide_cols[3] = {
		0xFF2020U, /* 0 = Red */
		0xFFF418U, /* 1 = Yellow */
		0x18F438U  /* 2 = Green */
	};
	int i;

	for (i = 0; i < GM_REAR_GUIDE_SPANS; i++) {
		int y = GM_REAR_GUIDE_Y0 + (int)gm_rear_guide_spans[i].dy;
		int x0 = (int)gm_rear_guide_spans[i].x;
		int sw = (int)gm_rear_guide_spans[i].w;
		uint32_t col = guide_cols[gm_rear_guide_spans[i].color % 3];
		int x;
		if (y < 0 || y >= h || y >= max_y) continue;
		if (x0 < 0) { sw += x0; x0 = 0; }
		if (x0 + sw > w) sw = w - x0;
		for (x = x0; x < x0 + sw; x++)
			canvas[y * w + x] = col;
	}
}

#endif /* AZERA_HW_H */
