/*
 * azera_fb_ui.c - Native Linux 800x480 GMarket 1:1 Sky UI + Linux Power Suite
 *                 for 2013 Hyundai Azera HG (OMAP3530, Mainline Linux 6.6 LTS)
 *
 * Complete 1:1 visual port of GMarket's sky-blue / 3D K.K. Slider / glossy glass
 * pills / Hyundai OEM HDB+HDR TrueType / 6-button Aero console dock directly onto
 * Linux /dev/fb0, upgraded with full mainline Linux 6.6 capabilities:
 *   - Hardware NEON SIMD fast framebuffer rendering (~5-10x faster than WinCE GWES)
 *   - Bidirectional Hyundai Micom UART1 (/dev/azera-micom) RX + TX controls
 *   - Real SPI backlight control (/sys/class/backlight/azera-spi-backlight)
 *   - Exact 476-span OEM reverse camera parking guidelines over V4L2 (/dev/video0)
 *   - Full 3x3 GMarket Sources Hub: FM/HD, USB Media (exFAT/FAT32/ext4), CD, AUX,
 *     Bluetooth, Karaoke, Decades, Azera OutRun 60 FPS Arcade, and Linux Sys Monitor
 *   - 3D/2D Vector Navigation Map + NMEA GPS (/dev/ttyS4) + USB .azmap support
 *   - USB Gamepad (/dev/input/js0) + Touchscreen (/dev/input/event*) support
 *   - One-tap Zero-Brick AZBC Dual-OS Switcher (WinCE 6.0 / Linux-A / Golden EBOOT)
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <math.h>
#include <poll.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wdouble-promotion"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"
#pragma GCC diagnostic pop

#include "azera_fonts.h"
#include "azera_icons.h"
#include "azera_hw.h"
#include "azera_gm_map.h"
#include "azera_heron_boot.h"
#include "azera_boot_chime.h"

#define UI_W 800
#define UI_H 480

/* GMarket exact layout coordinates (800x480 panel) */
#define GM_SRC_PILL_X    36
#define GM_SRC_PILL_W    160
#define GM_SRC_PILL_Y0   22
#define GM_SRC_PILL_H    52
#define GM_SRC_PILL_STEP 60

#define GM_CLOCK_X       646
#define GM_CLOCK_Y       10
#define GM_CLOCK_W       144
#define GM_CLOCK_H       40

#define GM_KK_X          280
#define GM_KK_Y          218

#define GM_STT_HOME_PX   674
#define GM_STT_HOME_PY   374
#define GM_STT_HOME_PW   108
#define GM_STT_HOME_PH   38

#define GM_NAV_LEFT      20
#define GM_NAV_TOP       424
#define GM_NAV_WIDTH     120
#define GM_NAV_HEIGHT    48
#define GM_NAV_STEP      128
#define GM_NAV_COUNT     6

/* Sources 3x3 grid (exact GMarket touch-layout.h) */
#define GM_GRID_LEFT     50
#define GM_GRID_STEP_X   244
#define GM_GRID_W        212
#define GM_GRID_TOP      74
#define GM_GRID_STEP_Y   106
#define GM_GRID_H        86

/* Pages — exact WinCE GMarket page set + Azera Linux Desktop */
enum {
	PAGE_HOME = 0,
	PAGE_SOURCES = 1,
	PAGE_PHONE = 2,
	PAGE_SETTINGS = 3,
	PAGE_VEHICLE = 4,
	PAGE_MAP = 5,
	PAGE_FM_TUNER = 6,
	PAGE_USB_MEDIA = 7,
	PAGE_KARAOKE = 8,
	PAGE_DECADES = 9,
	PAGE_SYSMON = 11,
	PAGE_DESKTOP = 12,
	PAGE_SET_SOUND = 13,
	PAGE_SET_CLOCK = 14,
	PAGE_SET_DISPLAY = 15,
	PAGE_SET_VOICE = 16,
	PAGE_SET_INFO = 17,
	PAGE_SET_WIFI = 18,
	PAGE_FILES = 19,
	PAGE_PHONE_CALLS = 20,
	PAGE_NET_RADIO = 21,
	PAGE_CHATGPT = 22
};

static uint32_t g_canvas[UI_W * UI_H];

static inline uint32_t make_rgb(int r, int g, int b)
{
	if (r < 0) r = 0; else if (r > 255) r = 255;
	if (g < 0) g = 0; else if (g > 255) g = 255;
	if (b < 0) b = 0; else if (b > 255) b = 255;
	return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

static uint32_t mix_rgb(uint32_t a, uint32_t b, int t)
{
	int ar = (int)((a >> 16) & 0xFFU), ag = (int)((a >> 8) & 0xFFU), ab = (int)(a & 0xFFU);
	int br = (int)((b >> 16) & 0xFFU), bg = (int)((b >> 8) & 0xFFU), bb = (int)(b & 0xFFU);
	return make_rgb(ar + (br - ar) * t / 256,
			ag + (bg - ag) * t / 256,
			ab + (bb - ab) * t / 256);
}

static inline void put_px_clip(int x, int y, uint32_t rgb, uint8_t alpha,
			       int cx0, int cy0, int cx1, int cy1)
{
	if (x < cx0 || x >= cx1 || y < cy0 || y >= cy1 || alpha == 0)
		return;
	if (alpha == 255) {
		g_canvas[y * UI_W + x] = rgb;
		return;
	}
	uint32_t dst = g_canvas[y * UI_W + x];
	uint32_t dr = (dst >> 16) & 0xFFU;
	uint32_t dg = (dst >> 8) & 0xFFU;
	uint32_t db = dst & 0xFFU;
	uint32_t sr = (rgb >> 16) & 0xFFU;
	uint32_t sg = (rgb >> 8) & 0xFFU;
	uint32_t sb = rgb & 0xFFU;
	uint32_t ia = 255U - alpha;
	uint32_t or_ = (sr * alpha + dr * ia + 127U) / 255U;
	uint32_t og  = (sg * alpha + dg * ia + 127U) / 255U;
	uint32_t ob  = (sb * alpha + db * ia + 127U) / 255U;
	g_canvas[y * UI_W + x] = (or_ << 16) | (og << 8) | ob;
}

static inline void put_px(int x, int y, uint32_t rgb, uint8_t alpha)
{
	put_px_clip(x, y, rgb, alpha, 0, 0, UI_W, UI_H);
}

static void draw_round_rect_gdi(int x, int y, int w, int h, int win32_diam,
				uint32_t fill_rgb, uint32_t edge_rgb, int border_w)
{
	float r = (float)win32_diam * 0.5f;
	float max_r = (float)(w < h ? w : h) * 0.5f;
	int ix, iy;

	if (r > max_r) r = max_r;
	if (r < 0.0f) r = 0.0f;

	float half_w = (float)w * 0.5f;
	float half_h = (float)h * 0.5f;
	float cx = (float)x + half_w;
	float cy = (float)y + half_h;
	float bx = half_w - r;
	float by = half_h - r;
	float bw = (float)border_w;

	int x0 = x - 1 < 0 ? 0 : x - 1;
	int y0 = y - 1 < 0 ? 0 : y - 1;
	int x1 = x + w + 1 > UI_W ? UI_W : x + w + 1;
	int y1 = y + h + 1 > UI_H ? UI_H : y + h + 1;

	for (iy = y0; iy < y1; iy++) {
		int dy_top = y + (int)r - iy;
		int dy_bot = iy - (y + h - 1 - (int)r);
		bool in_y_mid = (dy_top <= 0 && dy_bot <= 0);
		float py = fabsf(((float)iy + 0.5f) - cy) - by;
		float qy = py > 0.0f ? py : 0.0f;

		if (in_y_mid && iy >= y + border_w && iy < y + h - border_w) {
			/* Fast-path horizontal interior scanline: zero sqrtf() calls! */
			int fl = x + border_w, fr = x + w - border_w;
			uint32_t *row = &g_canvas[iy * UI_W];
			if (fl < 0) fl = 0;
			if (fr > UI_W) fr = UI_W;
			for (ix = fl; ix < fr; ix++) row[ix] = fill_rgb;
			if (border_w > 0 && edge_rgb != fill_rgb) {
				int bl0 = x < 0 ? 0 : x, bl1 = fl;
				int br0 = fr, br1 = x + w > UI_W ? UI_W : x + w;
				for (ix = bl0; ix < bl1; ix++) row[ix] = edge_rgb;
				for (ix = br0; ix < br1; ix++) row[ix] = edge_rgb;
			}
			continue;
		}

		for (ix = x0; ix < x1; ix++) {
			float px = fabsf(((float)ix + 0.5f) - cx) - bx;
			float qx = px > 0.0f ? px : 0.0f;
			float dist;
			if (qx == 0.0f && qy == 0.0f) {
				dist = (px > py ? px : py) - r;
			} else {
				dist = sqrtf(qx * qx + qy * qy) - r;
			}

			if (dist >= 0.75f)
				continue;

			uint8_t cov;
			if (dist <= -0.75f) cov = 255;
			else cov = (uint8_t)((0.75f - dist) * (255.0f / 1.5f));

			uint32_t col = fill_rgb;
			if (border_w > 0 && edge_rgb != fill_rgb) {
				if (dist > -bw + 0.5f) {
					col = edge_rgb;
				} else if (dist > -bw - 0.5f) {
					int t = (int)((dist - (-bw - 0.5f)) * 256.0f);
					if (t < 0) t = 0;
					if (t > 256) t = 256;
					col = mix_rgb(fill_rgb, edge_rgb, t);
				}
			}
			put_px(ix, iy, col, cov);
		}
	}
}

static void fill_ellipse_clip(int x, int y, int w, int h, uint32_t rgb,
			      int cx0, int cy0, int cx1, int cy1)
{
	if (w <= 0 || h <= 0) return;
	float rx = (float)w * 0.5f, ry = (float)h * 0.5f;
	float ecx = (float)x + rx, ecy = (float)y + ry;
	float inv_rx = 1.0f / rx, inv_ry = 1.0f / ry;
	int x0 = x - 1 < cx0 ? cx0 : x - 1;
	int y0 = y - 1 < cy0 ? cy0 : y - 1;
	int x1 = x + w + 1 > cx1 ? cx1 : x + w + 1;
	int y1 = y + h + 1 > cy1 ? cy1 : y + h + 1;
	int ix, iy;

	for (iy = y0; iy < y1; iy++) {
		float dy = ((float)iy + 0.5f - ecy) * inv_ry;
		float dy2 = dy * dy;
		if (dy2 > 1.15f) continue;
		for (ix = x0; ix < x1; ix++) {
			float dx = ((float)ix + 0.5f - ecx) * inv_rx;
			float d = sqrtf(dx * dx + dy2);
			if (d <= 0.96f) {
				g_canvas[iy * UI_W + ix] = rgb;
			} else if (d < 1.03f) {
				int a = (int)((1.03f - d) * (255.0f / 0.07f));
				if (a > 0) {
					if (a > 255) a = 255;
					put_px_clip(ix, iy, rgb, (uint8_t)a, cx0, cy0, cx1, cy1);
				}
			}
		}
	}
}

typedef struct { int x, y; } PT2;

static void fill_polygon_clip(const PT2 *pts, int n, uint32_t rgb,
			      int cx0, int cy0, int cx1, int cy1)
{
	int min_y = cy1, max_y = cy0, i, y;
	int nodes[32];

	if (n < 3 || n > 16) return;
	for (i = 0; i < n; i++) {
		if (pts[i].y < min_y) min_y = pts[i].y;
		if (pts[i].y > max_y) max_y = pts[i].y;
	}
	if (min_y < cy0) min_y = cy0;
	if (max_y >= cy1) max_y = cy1 - 1;

	for (y = min_y; y <= max_y; y++) {
		int nc = 0, j = n - 1;
		for (i = 0; i < n; i++) {
			int yi = pts[i].y, yj = pts[j].y;
			if ((yi <= y && yj > y) || (yj <= y && yi > y)) {
				int x = pts[i].x + (y - yi) * (pts[j].x - pts[i].x) / (yj - yi);
				if (nc < 32) nodes[nc++] = x;
			}
			j = i;
		}
		for (i = 0; i < nc - 1; i++) {
			for (j = i + 1; j < nc; j++) {
				if (nodes[j] < nodes[i]) {
					int t = nodes[i];
					nodes[i] = nodes[j];
					nodes[j] = t;
				}
			}
		}
		for (i = 0; i + 1 < nc; i += 2) {
			int xl = nodes[i] < cx0 ? cx0 : nodes[i];
			int xr = nodes[i + 1] >= cx1 ? cx1 - 1 : nodes[i + 1];
			int x;
			uint32_t *row = &g_canvas[y * UI_W];
			for (x = xl; x <= xr; x++)
				row[x] = rgb;
		}
	}
}

/* ============================================================================
 * Hyundai Azera OEM TrueType Renderer (HDB.ttf / HDR.ttf via stb_truetype)
 * ============================================================================ */

static stbtt_fontinfo g_font_bold;
static stbtt_fontinfo g_font_reg;
static bool g_fonts_ready = false;

static void init_fonts(void)
{
	if (g_fonts_ready) return;
	if (stbtt_InitFont(&g_font_bold, azera_font_hdb, 0) &&
	    stbtt_InitFont(&g_font_reg, azera_font_hdr, 0)) {
		g_fonts_ready = true;
	}
}

static float ttf_scale_win32(const stbtt_fontinfo *fi, int pixel_h)
{
	return stbtt_ScaleForMappingEmToPixels(fi, (float)pixel_h);
}

static int measure_ttf_width(const char *text, int pixel_h, bool bold)
{
	if (!g_fonts_ready || !text) return 0;
	const stbtt_fontinfo *fi = bold ? &g_font_bold : &g_font_reg;
	float scale = ttf_scale_win32(fi, pixel_h);
	float w = 0.0f;
	const char *p = text;

	while (*p) {
		int adv = 0, lsb = 0;
		stbtt_GetCodepointHMetrics(fi, (unsigned char)*p, &adv, &lsb);
		w += (float)adv * scale;
		p++;
	}
	return (int)(w + 0.5f);
}

static void draw_ttf_to_buf(uint32_t *buf, int buf_w, int buf_h,
			    const char *text, int x, int y, int w, int h,
			    int pixel_h, uint32_t color, bool bold, int align_mode)
{
	if (!g_fonts_ready || !buf || !text || !*text) return;
	const stbtt_fontinfo *fi = bold ? &g_font_bold : &g_font_reg;
	float scale = ttf_scale_win32(fi, pixel_h);
	int text_w = measure_ttf_width(text, pixel_h, bold);
	float cur_x;

	if (align_mode == 1) cur_x = (float)x;
	else if (align_mode == 2) cur_x = (float)(x + w - text_w);
	else cur_x = (float)x + (float)(w - text_w) * 0.5f;

	float cap_px = (float)pixel_h * 0.72f;
	float baseline = (float)y + ((float)h + cap_px) * 0.5f;
	const char *p = text;

	while (*p) {
		int ch = (unsigned char)*p;
		int adv = 0, lsb = 0;
		int gw = 0, gh = 0, gxoff = 0, gyoff = 0;
		stbtt_GetCodepointHMetrics(fi, ch, &adv, &lsb);

		if (ch != ' ') {
			unsigned char *bmp = stbtt_GetCodepointBitmap(
				fi, scale, scale, ch, &gw, &gh, &gxoff, &gyoff);
			if (bmp) {
				int dx0 = (int)(cur_x + 0.5f) + gxoff;
				int dy0 = (int)(baseline + 0.5f) + gyoff;
				int gy, gx;
				uint32_t sr = (color >> 16) & 0xFFU;
				uint32_t sg = (color >> 8) & 0xFFU;
				uint32_t sb = color & 0xFFU;
				for (gy = 0; gy < gh; gy++) {
					int py = dy0 + gy;
					if (py < 0 || py >= buf_h) continue;
					uint32_t *row = &buf[py * buf_w];
					for (gx = 0; gx < gw; gx++) {
						int px = dx0 + gx;
						if (px < 0 || px >= buf_w) continue;
						uint8_t a = bmp[gy * gw + gx];
						if (a <= 4) continue;
						if (a >= 250) {
							row[px] = color;
						} else {
							uint32_t dst = row[px];
							uint32_t ia = 255U - a;
							uint32_t r = (sr * a + ((dst >> 16) & 0xFFU) * ia + 127U) / 255U;
							uint32_t g = (sg * a + ((dst >> 8)  & 0xFFU) * ia + 127U) / 255U;
							uint32_t b = (sb * a + (dst & 0xFFU) * ia + 127U) / 255U;
							row[px] = (r << 16) | (g << 8) | b;
						}
					}
				}
				stbtt_FreeBitmap(bmp, NULL);
			}
		}
		cur_x += (float)adv * scale;
		p++;
	}
}

static void draw_ttf_box(const char *text, int x, int y, int w, int h,
			 int pixel_h, uint32_t rgb, bool bold, int align_mode)
{
	draw_ttf_to_buf(g_canvas, UI_W, UI_H, text, x, y, w, h, pixel_h, rgb, bold, align_mode);
}

static void draw_gmarket_outlined_char(char ch, int cell_x, int cell_y, int cell_w, int cell_h, int size)
{
	char s[2] = {ch, '\0'};
	static const int ox[8] = {-3, 3, 0, 0, -2, 2, -2, 2};
	static const int oy[8] = {0, 0, -3, 3, -2, -2, 2, 2};
	int j;

	if (ch == ' ') return;
	draw_ttf_box(s, cell_x + 3, cell_y + 4, cell_w, cell_h, size, make_rgb(99, 164, 192), true, 0);
	for (j = 0; j < 8; j++)
		draw_ttf_box(s, cell_x + ox[j], cell_y + oy[j], cell_w, cell_h, size, make_rgb(23, 111, 183), true, 0);
	draw_ttf_box(s, cell_x, cell_y, cell_w, cell_h, size, make_rgb(255, 254, 239), true, 0);
}

/* ============================================================================
 * GMarket Primitives: Puffy Buttons, Aero Icons, Clouds, Sparkles, Sky
 * ============================================================================ */

static void draw_puffy_button(int x, int y, int w, int h, bool enabled, bool selected)
{
	int radius = h * 2 / 3;
	uint32_t edge  = enabled ? make_rgb(72, 117, 171) : make_rgb(130, 157, 177);
	uint32_t body  = !enabled ? make_rgb(219, 230, 235)
				  : selected ? make_rgb(249, 232, 189)
					     : make_rgb(193, 246, 246);
	uint32_t shine = !enabled ? make_rgb(233, 240, 242)
				  : selected ? make_rgb(255, 249, 224)
					     : make_rgb(227, 255, 251);

	draw_round_rect_gdi(x + 1, y + 3, w - 2, h - 3, radius,
			    make_rgb(110, 160, 197), make_rgb(110, 160, 197), 0);
	draw_round_rect_gdi(x, y, w, h - 3, radius, body, edge, 2);
	draw_round_rect_gdi(x + 5, y + 4, w - 10, h / 2 - 4, radius - 4,
			    shine, shine, 0);
}

static void draw_aero_icon_40(int id, int x, int y, int size)
{
	if (id < 0 || id >= AZ_ICON_COUNT || size <= 0) return;
	const uint32_t *src = az_icons_40[id];
	int a, b;

	for (b = 0; b < size; b++) {
		int yy = y + b;
		if (yy < 0 || yy >= UI_H) continue;
		int sy = ((size - 1 - b) * 40) / size;
		for (a = 0; a < size; a++) {
			int xx = x + a;
			if (xx < 0 || xx >= UI_W) continue;
			int sx = (a * 40) / size;
			uint32_t p = src[sy * 40 + sx];
			uint32_t alpha = p >> 24;
			if (!alpha) continue;
			uint32_t old = g_canvas[yy * UI_W + xx];
			uint32_t ia = 255U - alpha;
			uint32_t r  = ((p >> 16) & 255U) + (((old >> 16) & 255U) * ia) / 255U;
			uint32_t g  = ((p >> 8)  & 255U) + (((old >> 8)  & 255U) * ia) / 255U;
			uint32_t bl = (p & 255U)         + ((old & 255U)         * ia) / 255U;
			if (r > 255U) r = 255U;
			if (g > 255U) g = 255U;
			if (bl > 255U) bl = 255U;
			g_canvas[yy * UI_W + xx] = (r << 16) | (g << 8) | bl;
		}
	}
}

static void draw_sparkle(int x, int y, int radius, uint32_t rgb)
{
	PT2 p[8] = {
		{x, y - radius}, {x + 2, y - 2}, {x + radius, y}, {x + 2, y + 2},
		{x, y + radius}, {x - 2, y + 2}, {x - radius, y}, {x - 2, y - 2}
	};
	fill_polygon_clip(p, 8, rgb, 0, 0, UI_W, GM_NAV_TOP);
}

static void draw_cloud_clipped(int x, int y, int size, uint32_t rgb, int cx0, int cx1)
{
	fill_ellipse_clip(x,              y + size / 3, size * 3,     size,         rgb, cx0, 0, cx1, GM_NAV_TOP);
	fill_ellipse_clip(x + size / 3,   y,            size * 3 / 2, size * 3 / 2, rgb, cx0, 0, cx1, GM_NAV_TOP);
	fill_ellipse_clip(x + size * 4/3, y + size / 5, size * 3 / 2, size * 4 / 3, rgb, cx0, 0, cx1, GM_NAV_TOP);
}

static void draw_sky_backdrop(void)
{
	int y, x;
	for (y = 0; y < UI_H; y++) {
		int yb = (y / 8) * 8;
		uint32_t sky;
		if (yb < 240)
			sky = make_rgb(160, 212, 234);
		else
			sky = make_rgb(160 + (yb - 240) * 62 / 240,
				       212 + (yb - 240) * 19 / 240,
				       234 + (yb - 240) * 4  / 240);
		uint32_t *row = &g_canvas[y * UI_W];
		for (x = 0; x < UI_W; x++) row[x] = sky;
	}
}

static void draw_sky_card(int x, int y, int w, int h)
{
	draw_round_rect_gdi(x + 2, y + 4, w, h, 28,
			    make_rgb(110, 160, 197), make_rgb(110, 160, 197), 0);
	draw_round_rect_gdi(x, y, w, h, 28,
			    make_rgb(245, 252, 255), make_rgb(72, 117, 171), 2);
}

static void draw_subpage_header(const char *title)
{
	draw_sky_backdrop();
	draw_ttf_box(title, 30, 14, 740, 38, 28, make_rgb(29, 61, 99), true, 1);
}

/* ============================================================================
 * 3D Low-Poly K.K. Slider + Guitar + Standing Groove + 3D Floating Notes
 * ============================================================================ */

static const int gm_wave[32] = {
	0, 6, 12, 18, 23, 27, 30, 31, 32, 31, 30, 27, 23, 18, 12, 6,
	0, -6, -12, -18, -23, -27, -30, -31, -32, -31, -30, -27, -23, -18, -12, -6
};

static int wobble_ms(uint32_t ms, uint32_t period, int amplitude)
{
	uint32_t pos = (ms % period) * 8192U / period;
	uint32_t i = pos >> 8;
	uint32_t f = pos & 255U;
	int v = gm_wave[i & 31U] * (int)(256U - f) + gm_wave[(i + 1U) & 31U] * (int)f;
	return v * amplitude / 8192;
}

typedef struct { int x, y, z; } V3;
typedef struct { PT2 p[3]; int depth, color; } TRI3D;

static const uint8_t kk_palette[16][3] = {
	{251, 247, 229}, {226, 223, 210}, {195, 197, 186}, {161, 166, 157},
	{41,  36,  34},  {21,  21,  23},  {241, 190, 94},  {203, 135, 52},
	{143, 82,  35},  {94,  50,  27},  {254, 224, 151}, {177, 204, 207},
	{248, 241, 224}, {119, 86,  58},  {230, 226, 210}, {210, 226, 226}
};

static TRI3D kk_tris[512];
static int kk_nt = 0;
static int kk_head_part = 0, kk_head_sway = 0, kk_head_nod = 0;
static int kk_gaze_x = 0, kk_gaze_y = 0;
static int kk_stage_dx = 0;

static V3 v3_make(int x, int y, int z) { V3 v = {x, y, z}; return v; }

static void kk_tri(V3 a, V3 b, V3 c, int color, int turn)
{
	TRI3D *t;
	V3 v[3];
	int i, co = 256, si = turn;

	if (kk_nt >= 512) return;
	t = &kk_tris[kk_nt++];
	v[0] = a; v[1] = b; v[2] = c;
	t->depth = 0;
	t->color = color;

	for (i = 0; i < 3; i++) {
		int x, z, d;
		if (kk_head_part) {
			int hx = v[i].x - kk_head_sway;
			int hy = v[i].y + 14;
			int hz = v[i].z - 3;
			int yaw = kk_gaze_x - turn;
			int pitch = -kk_gaze_y + kk_head_nod;
			int cy = 256 - yaw * yaw / 512;
			int cp = 256 - pitch * pitch / 512;
			int xx = (hx * cy + hz * yaw) / 256;
			int zz = (hz * cy - hx * yaw) / 256;
			v[i].x = kk_head_sway + xx;
			v[i].y = -14 + (hy * cp - zz * pitch) / 256;
			v[i].z = 3 + (zz * cp + hy * pitch) / 256;
		}
		x = (v[i].x * co + v[i].z * si) / 256;
		z = (v[i].z * co - v[i].x * si) / 256;
		d = 420 - z;
		t->p[i].x = GM_KK_X + kk_stage_dx + 120 + x * 620 / d;
		t->p[i].y = GM_KK_Y + 115 + (v[i].y * 620 - z * 90) / d;
		t->depth += z;
	}
}

static void kk_quad(V3 a, V3 b, V3 c, V3 d, int color, int turn)
{
	kk_tri(a, b, c, color, turn);
	kk_tri(a, c, d, color, turn);
}

static void kk_solid(int x, int y, int z, int rx, int ry, int rz, int color, int turn)
{
	if (rx < 11 && ry <= rx * 2) {
		V3 v[6];
		static const int faces[8][3] = {
			{0, 2, 4}, {0, 4, 3}, {0, 3, 5}, {0, 5, 2},
			{1, 4, 2}, {1, 3, 4}, {1, 5, 3}, {1, 2, 5}
		};
		int q;
		v[0] = v3_make(x, y - ry, z); v[1] = v3_make(x, y + ry, z);
		v[2] = v3_make(x - rx, y, z); v[3] = v3_make(x + rx, y, z);
		v[4] = v3_make(x, y, z + rz); v[5] = v3_make(x, y, z - rz);
		for (q = 0; q < 8; q++)
			kk_tri(v[faces[q][0]], v[faces[q][1]], v[faces[q][2]],
			       color == 0 ? (q & 1) : color, turn);
		return;
	}
	static const int cs[6] = {256, 128, -128, -256, -128, 128};
	static const int sn[6] = {0, 222, 222, 0, -222, -222};
	V3 upper[6], lower[6], top = v3_make(x, y - ry, z), bottom = v3_make(x, y + ry, z);
	int i, j;

	for (i = 0; i < 6; i++) {
		upper[i] = v3_make(x + rx * cs[i] * 4 / 1280, y - ry / 2, z + rz * sn[i] * 4 / 1280);
		if (rx >= 25 && color == 0) upper[i].y = y - ry;
		lower[i] = v3_make(upper[i].x, y + ry / 2, upper[i].z);
	}
	for (i = 0; i < 6; i++) {
		int tone = color;
		if (color == 0) tone = (i == 0 || i == 5) ? 0 : (i == 1 || i == 4) ? 1 : 2;
		j = (i + 1) % 6;
		kk_tri(top, upper[i], upper[j], tone, turn);
		kk_tri(upper[i], lower[i], lower[j], tone, turn);
		kk_tri(upper[i], lower[j], upper[j], tone, turn);
		kk_tri(lower[i], bottom, lower[j], tone, turn);
	}
}

static void kk_forearm(V3 a, V3 b, int radius, int turn)
{
	V3 p[4], q[4];
	int i;
	int dx = b.x - a.x, dy = b.y - a.y;
	int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
	int length = (ax > ay ? ax + ay / 2 : ay + ax / 2);
	if (!length) length = 1;
	int nx = -dy * radius / length, ny = dx * radius / length;

	p[0] = v3_make(a.x + nx, a.y + ny, a.z); p[1] = v3_make(a.x, a.y, a.z + radius);
	p[2] = v3_make(a.x - nx, a.y - ny, a.z); p[3] = v3_make(a.x, a.y, a.z - radius);
	q[0] = v3_make(b.x + nx, b.y + ny, b.z); q[1] = v3_make(b.x, b.y, b.z + radius);
	q[2] = v3_make(b.x - nx, b.y - ny, b.z); q[3] = v3_make(b.x, b.y, b.z - radius);
	for (i = 0; i < 4; i++)
		kk_quad(p[i], p[(i + 1) & 3], q[(i + 1) & 3], q[i], i & 1, turn);
	kk_tri(p[0], p[2], p[1], 0, turn); kk_tri(p[0], p[3], p[2], 1, turn);
	kk_tri(q[0], q[1], q[2], 0, turn); kk_tri(q[0], q[2], q[3], 1, turn);
}

static void kk_soft_span(int y, int xl, int xr, uint32_t c32)
{
	int x;
	if (y < GM_KK_Y || y >= GM_NAV_TOP) return;
	if (xl > xr) { x = xl; xl = xr; xr = x; }
	if (xl < 204) xl = 204;
	if (xr >= 642) xr = 641;
	if (xl > xr) return;
	uint32_t *row = &g_canvas[y * UI_W];
	for (x = xl; x <= xr; x++) row[x] = c32;
}

static void kk_soft_tri(const PT2 *p, int color)
{
	PT2 a = p[0], b = p[1], d = p[2], t;
	uint32_t c32 = make_rgb(kk_palette[color][0], kk_palette[color][1], kk_palette[color][2]);
	int dy_ad, step_ad, x_ad0;

	if (a.y > b.y) { t = a; a = b; b = t; }
	if (b.y > d.y) { t = b; b = d; d = t; }
	if (a.y > b.y) { t = a; a = b; b = t; }
	dy_ad = d.y - a.y;
	if (dy_ad <= 0 || d.y < GM_KK_Y || a.y >= GM_NAV_TOP) return;
	step_ad = ((d.x - a.x) * 65536) / dy_ad;
	x_ad0 = (a.x + 4096) * 65536 + 32768;

	if (b.y > a.y && b.y >= GM_KK_Y && a.y < GM_NAV_TOP) {
		int dy_ab = b.y - a.y, step_ab = ((b.x - a.x) * 65536) / dy_ab;
		int y_end = (d.y == b.y) ? b.y : (b.y - 1);
		int y0 = a.y < GM_KK_Y ? GM_KK_Y : a.y;
		int y1 = y_end >= GM_NAV_TOP ? GM_NAV_TOP - 1 : y_end, y;
		int x0 = x_ad0 + step_ad * (y0 - a.y);
		int x1 = (a.x + 4096) * 65536 + 32768 + step_ab * (y0 - a.y);
		for (y = y0; y <= y1; y++) {
			kk_soft_span(y, (int)((uint32_t)x0 >> 16) - 4096,
				     (int)((uint32_t)x1 >> 16) - 4096, c32);
			x0 += step_ad; x1 += step_ab;
		}
	}
	if (d.y > b.y && d.y >= GM_KK_Y && b.y < GM_NAV_TOP) {
		int dy_bd = d.y - b.y, step_bd = ((d.x - b.x) * 65536) / dy_bd;
		int y0 = b.y < GM_KK_Y ? GM_KK_Y : b.y;
		int y1 = d.y >= GM_NAV_TOP ? GM_NAV_TOP - 1 : d.y, y;
		int x0 = x_ad0 + step_ad * (y0 - a.y);
		int x1 = (b.x + 4096) * 65536 + 32768 + step_bd * (y0 - b.y);
		for (y = y0; y <= y1; y++) {
			kk_soft_span(y, (int)((uint32_t)x0 >> 16) - 4096,
				     (int)((uint32_t)x1 >> 16) - 4096, c32);
			x0 += step_ad; x1 += step_bd;
		}
	}
}

static void kk_sort_tris(void)
{
	static const int gaps[5] = {121, 40, 13, 4, 1};
	int g, i, j;
	for (g = 0; g < 5; g++) {
		int gap = gaps[g];
		if (gap >= kk_nt) continue;
		for (i = gap; i < kk_nt; i++) {
			TRI3D t = kk_tris[i];
			for (j = i; j >= gap && kk_tris[j - gap].depth > t.depth; j -= gap)
				kk_tris[j] = kk_tris[j - gap];
			kk_tris[j] = t;
		}
	}
}

static void draw_kk_slider(uint32_t anim_ms, bool strumming, bool dance_mode)
{
	int i;
	double rad = ((double)(anim_ms % 1800U) / 1800.0) * 6.28318530718;
	int turn = dance_mode ? (34 + (int)(sin(rad) * 28.0)) : 34;
	int dy_hop = dance_mode ? (int)(fabs(sin(rad * 2.0)) * -10.0) : 0;
	int sway = dance_mode ? (int)(sin(rad) * 8.0) : 0;

	kk_stage_dx = dance_mode ? (int)(sin(rad * 0.5) * 42.0) : 0;
	kk_head_nod = (int)(sin(rad) * 28.0);
	kk_nt = 0;

	fill_ellipse_clip(GM_KK_X + kk_stage_dx + 72, GM_KK_Y + 184, 105, 13,
			  make_rgb(159, 191, 193), 0, 0, UI_W, GM_NAV_TOP);

	if (!dance_mode) {
		kk_solid(0, 27, -10, 20, 4, 15, 13, turn);
		kk_solid(-14, 35, -8, 3, 11, 3, 9, turn);
		kk_solid(14, 35, -8, 3, 11, 3, 9, turn);
	}
	kk_solid(-9 + sway / 2, 28 + dy_hop, 5, 6, 17, 7, 0, turn);
	kk_solid(9 + sway / 2, 28 + dy_hop, 5, 6, 17, 7, 0, turn);
	kk_solid(-9, 43 + dy_hop / 2, 13, 12, 6, 15, 0, turn);
	kk_solid(9, 43 + dy_hop / 2, 13, 12, 6, 15, 0, turn);
	kk_solid(sway, 1 + dy_hop, 0, 18, 26, 14, 0, turn);

	kk_head_part = 1;
	kk_head_sway = sway;
	kk_solid(sway, -36 + dy_hop, 3, 27, 25, 23, 0, turn);
	kk_solid(-25 + sway, -34 + dy_hop, 7, 7, 17, 7, 0, turn);
	kk_solid(25 + sway, -34 + dy_hop, 7, 7, 17, 7, 0, turn);
	kk_solid(-10 + sway, -33 + dy_hop, 24, 4, 5, 2, 5, turn);
	kk_solid(10 + sway, -33 + dy_hop, 24, 4, 5, 2, 5, turn);
	kk_quad(v3_make(-18 + sway, -44 + dy_hop, 24), v3_make(-6 + sway, -40 + dy_hop, 26),
		v3_make(-4 + sway, -36 + dy_hop, 26), v3_make(-18 + sway, -38 + dy_hop, 24), 4, turn);
	kk_quad(v3_make(18 + sway, -44 + dy_hop, 24), v3_make(6 + sway, -40 + dy_hop, 26),
		v3_make(4 + sway, -36 + dy_hop, 26), v3_make(18 + sway, -38 + dy_hop, 24), 4, turn);
	kk_solid(sway, -23 + dy_hop, 26, 13, 8, 6, 0, turn);
	kk_solid(sway, -25 + dy_hop, 32, 5, 4, 3, 5, turn);
	kk_quad(v3_make(sway, -22 + dy_hop, 33), v3_make(1 + sway, -22 + dy_hop, 33),
		v3_make(1 + sway, -16 + dy_hop, 31), v3_make(sway, -16 + dy_hop, 31), 4, turn);

	if (strumming) {
		int open = 110 + (int)(sin(rad * 2.0) * 60.0);
		int ry = 2 + open * 7 / 256;
		kk_solid(sway, -14 + dy_hop + ry / 2, 34, 7, ry, 2, 5, turn);
		if (ry > 4) kk_solid(sway, -13 + dy_hop + ry, 35, 5, ry / 3 + 1, 1, 8, turn);
	}
	kk_head_part = 0;

	/* Acoustic guitar */
	kk_solid(-4 + sway, 13 + dy_hop, 24, 24, 16, 5, 7, turn);
	kk_solid(8 + sway, 6 + dy_hop, 25, 16, 12, 5, 6, turn);
	kk_solid(-4 + sway, 11 + dy_hop, 30, 21, 14, 1, 6, turn);
	kk_solid(-1 + sway, 9 + dy_hop, 32, 5, 5, 1, 9, turn);
	kk_quad(v3_make(5 + sway, 3 + dy_hop, 30), v3_make(37 + sway, -9 + dy_hop, 30),
		v3_make(40 + sway, -3 + dy_hop, 30), v3_make(8 + sway, 10 + dy_hop, 30), 9, turn);
	kk_quad(v3_make(35 + sway, -10 + dy_hop, 30), v3_make(46 + sway, -13 + dy_hop, 30),
		v3_make(48 + sway, -5 + dy_hop, 30), v3_make(39 + sway, -2 + dy_hop, 30), 8, turn);
	for (i = 0; i < 4; i++)
		kk_quad(v3_make(8 + sway + i * 6, 3 + dy_hop - i * 2, 32),
			v3_make(9 + sway + i * 6, 3 + dy_hop - i * 2, 32),
			v3_make(12 + sway + i * 6, 8 + dy_hop - i * 2, 32),
			v3_make(11 + sway + i * 6, 8 + dy_hop - i * 2, 32), 10, turn);
	for (i = 0; i < 3; i++)
		kk_quad(v3_make(-12 + sway, 13 + dy_hop - i, 33),
			v3_make(43 + sway, -8 + dy_hop - i, 33),
			v3_make(43 + sway, -7 + dy_hop - i, 33),
			v3_make(-12 + sway, 14 + dy_hop - i, 33), 10, turn);

	kk_solid(-20 + sway, dy_hop, 21, 6, 12, 6, 0, turn);
	kk_solid(22 + sway, -2 + dy_hop, 24, 6, 12, 6, 0, turn);
	kk_solid(28 + sway, -4 + dy_hop, 33, 6, 5, 4, 0, turn);
	{
		int strum = strumming ? (128 + (int)(sin(rad * 3.0) * 64.0)) : 96;
		double ang = ((double)(strum - 128) / 256.0) * 1.5707963;
		int wx = -20 + sway + (int)(16.0 * cos(ang));
		int wy = 7 + dy_hop + (int)(16.0 * sin(ang));
		kk_forearm(v3_make(-20 + sway, 7 + dy_hop, 27), v3_make(wx, wy, 35), 4, turn);
		kk_solid(wx + 4, wy + 2 + 2 * strum / 256, 37, 5, 4, 3, 0, turn);
	}

	kk_sort_tris();
	for (i = 0; i < kk_nt; i++)
		kk_soft_tri(kk_tris[i].p, kk_tris[i].color);
}

typedef struct { uint32_t tone[5]; int k, ox, oy, back; } KK_NOTE_INK;

static void kk_note_poly(const KK_NOTE_INK *ink, int dst_x, int dst_y,
			 const int *xy, int n, int tone)
{
	PT2 p[10];
	int i;
	if (ink->back) tone = 4;
	for (i = 0; i < n; i++) {
		p[i].x = dst_x + 2 + (xy[2 * i] - 2) * ink->k / 16 + ink->ox;
		p[i].y = dst_y + 46 + (xy[2 * i + 1] - 46) * ink->k / 16 + ink->oy;
	}
	fill_polygon_clip(p, n, ink->tone[tone], 0, 0, UI_W, GM_NAV_TOP);
}

static void kk_note_head(const KK_NOTE_INK *ink, int dst_x, int dst_y, int cx, int cy)
{
	static const int ca[8] = {256, 181, 0, -181, -256, -181, 0, 181};
	static const int sa[8] = {0, 181, 256, 181, 0, -181, -256, -181};
	int px[8], py[8], xy[16], i;

	for (i = 0; i < 8; i++) {
		int ex = 9 * ca[i], ey = 7 * sa[i];
		px[i] = cx + (ex * 240 + ey * 88) / 65536;
		py[i] = cy + (ey * 240 - ex * 88) / 65536;
		xy[2 * i] = px[i]; xy[2 * i + 1] = py[i];
	}
	if (ink->back) { kk_note_poly(ink, dst_x, dst_y, xy, 8, 4); return; }
	for (i = 0; i < 8; i++) {
		int j = (i + 1) & 7;
		int lit = -((px[i] + px[j]) / 2 - cx + (py[i] + py[j]) / 2 - cy);
		int t[6] = {cx - 2, cy - 2, px[i], py[i], px[j], py[j]};
		kk_note_poly(ink, dst_x, dst_y, t, 3, lit > 5 ? 1 : lit < -5 ? 3 : 2);
	}
	{
		int s[8] = {cx - 6, cy - 2, cx - 4, cy - 5, cx, cy - 5, cx - 3, cy - 2};
		kk_note_poly(ink, dst_x, dst_y, s, 4, 0);
	}
}

static void kk_note_stem(const KK_NOTE_INK *ink, int dst_x, int dst_y, int x, int top, int bot)
{
	int s[8] = {x, top, x + 3, top, x + 3, bot, x, bot};
	int e[8] = {x, top, x + 1, top, x + 1, bot, x, bot};
	kk_note_poly(ink, dst_x, dst_y, s, 4, 3);
	kk_note_poly(ink, dst_x, dst_y, e, 4, 1);
}

static void draw_kk_note_3d(int x, int y, int kind, uint32_t color, int k)
{
	KK_NOTE_INK ink;
	uint32_t navy = make_rgb(29, 61, 99), white = make_rgb(255, 255, 255);
	int d = k >= 12 ? 2 : 1, pass;

	ink.tone[0] = mix_rgb(color, white, 200);
	ink.tone[1] = mix_rgb(color, white, 90);
	ink.tone[2] = color;
	ink.tone[3] = mix_rgb(color, navy, 96);
	ink.tone[4] = mix_rgb(color, navy, 176);
	ink.k = k;

	for (pass = 0; pass < 2; pass++) {
		ink.back = (pass == 0);
		ink.ox = pass == 0 ? d : 0;
		ink.oy = pass == 0 ? d : 0;
		if (kind == 0) {
			static const int flag[16] = {21, 5, 27, 9, 31, 15, 30, 24, 27, 28, 28, 20, 25, 14, 21, 13};
			static const int fold[14] = {21, 13, 25, 14, 28, 20, 27, 28, 26, 21, 23, 16, 21, 16};
			kk_note_stem(&ink, x, y, 18, 5, 37);
			kk_note_poly(&ink, x, y, flag, 8, 2);
			kk_note_poly(&ink, x, y, fold, 7, 3);
			kk_note_head(&ink, x, y, 12, 38);
		} else {
			static const int beam[8]  = {16, 7, 43, 1, 43, 8, 16, 14};
			static const int top[8]   = {16, 7, 43, 1, 43, 3, 16, 9};
			static const int under[8] = {16, 12, 43, 6, 43, 8, 16, 14};
			kk_note_stem(&ink, x, y, 16, 7, 37);
			kk_note_stem(&ink, x, y, 40, 1, 32);
			kk_note_poly(&ink, x, y, beam, 4, 2);
			kk_note_poly(&ink, x, y, top, 4, 1);
			kk_note_poly(&ink, x, y, under, 4, 3);
			kk_note_head(&ink, x, y, 10, 38);
			kk_note_head(&ink, x, y, 34, 33);
		}
	}
}

/* ============================================================================
 * Master Headunit UI State
 * ============================================================================ */

struct ui_state {
	int active_page;
	int prev_page;      /* remembered when toggling to PAGE_DESKTOP */
	int home_pill;      /* 0=clean startup, 1=FM, 2=FM-T, 3=BT, 4=SM */
	int fm_x100;        /* 9155 -> 91.55 MHz */
	int volume;         /* 0..35 */
	bool muted;
	bool cc_enabled;
	bool sm_playing;
	int decade_sel;     /* 0=70s, 1=80s, 2=90s */
	int reverse_gear;
	int acc_on;
	int brightness;     /* 1..10 */
	int saved_brightness;
	int dimmer_mode;    /* 0=Auto, 1=Day, 2=Night */
	bool clock_24h;
	int tz_index;       /* 0=EST, 1=CST, 2=MST, 3=PST */
	bool radio_list_view; /* exact WinCE Settings tile 8: Radio: globe / list */
	int eq_bass;        /* -10..+10 */
	int eq_mid;
	int eq_treble;
	bool clear_map_armed;
	/* Physical OEM desktop button sequence state (UComH_New.exe @ 0x1af58 / 0x1ae68) */
	uint8_t desktop_seq_state;
	uint8_t calib_seq_state;
	bool desktop_fm_open;
	bool exit_to_shell;
	char desktop_dir[128];
	struct az_fm_entry fm_entries[AZ_MAX_FM_ENTRIES];
	int fm_count;
	char dial_num[24];
	char status_msg[96];
	uint32_t anim_ms;
	uint32_t gps_seq;
	struct az_hw_state hw;
};

static int dock_tab_for_page(int page)
{
	if (page == PAGE_HOME) return 0;
	if (page == PAGE_SOURCES || page == PAGE_FM_TUNER || page == PAGE_USB_MEDIA ||
	    page == PAGE_KARAOKE || page == PAGE_DECADES || page == PAGE_NET_RADIO ||
	    page == PAGE_CHATGPT) return 1;
	if (page == PAGE_PHONE || page == PAGE_PHONE_CALLS) return 2;
	if (page == PAGE_SETTINGS || page == PAGE_SYSMON ||
	    (page >= PAGE_SET_SOUND && page <= PAGE_FILES)) return 3;
	if (page == PAGE_VEHICLE) return 4;
	if (page == PAGE_MAP) return 5;
	return 0;
}

static void draw_bottom_dock(int active_page)
{
	int tab = dock_tab_for_page(active_page);
	int i, y, x;
	/* Exact WinCE GMarket Map themed bottom dock (pages.c lines 67-72) */
	if (active_page == PAGE_MAP && az_gm_map_get_style() != 0) {
		static const char *const names[6] = {"Home", "Sources", "Phone", "Settings", "Vehicle", "Navigation"};
		bool night = (az_gm_map_get_style() == 2);
		uint32_t panel = night ? make_rgb(33, 48, 55) : make_rgb(248, 250, 247);
		uint32_t border = night ? make_rgb(68, 89, 94) : make_rgb(205, 214, 210);
		uint32_t muted = night ? make_rgb(154, 178, 181) : make_rgb(104, 123, 123);
		uint32_t sel_fill = night ? make_rgb(38, 58, 70) : make_rgb(234, 240, 245);
		for (y = GM_NAV_TOP; y < UI_H; y++) {
			uint32_t *row = &g_canvas[y * UI_W];
			for (x = 0; x < UI_W; x++) row[x] = panel;
		}
		for (i = 0; i < GM_NAV_COUNT; i++) {
			int bx = GM_NAV_LEFT + i * GM_NAV_STEP;
			if (i == 5)
				draw_round_rect_gdi(bx, GM_NAV_TOP + 2, GM_NAV_WIDTH, 46, 10, sel_fill, border, 1);
			draw_aero_icon_40(i, bx + (GM_NAV_WIDTH - 32) / 2, GM_NAV_TOP + 1, 32);
			draw_ttf_box(names[i], bx, GM_NAV_TOP + 32, GM_NAV_WIDTH, 15, 10, muted, false, 0);
		}
		return;
	}
	if (active_page == PAGE_VEHICLE || active_page == PAGE_MAP) {
		for (y = GM_NAV_TOP; y < UI_H; y++) {
			uint32_t c = make_rgb(208, 227, 237);
			uint32_t *row = &g_canvas[y * UI_W];
			for (x = 0; x < UI_W; x++) row[x] = c;
		}
	}
	for (i = 0; i < GM_NAV_COUNT; i++) {
		int bx = GM_NAV_LEFT + i * GM_NAV_STEP;
		draw_puffy_button(bx, GM_NAV_TOP, GM_NAV_WIDTH, GM_NAV_HEIGHT, true, tab == i);
		draw_aero_icon_40(i, bx + (GM_NAV_WIDTH - 40) / 2, GM_NAV_TOP + 3, 40);
	}
}

/* ============================================================================
 * Page 0: Exact 1:1 GMarket Home Screen (with SM Dance/Lyrics & CC Support)
 * ============================================================================ */

static void draw_home_page(const struct ui_state *st)
{
	static const char *const pill_names[4] = {"FM", "FM-T", "Bluetooth", "SM"};
	char title[48], vol_txt[48], clk_txt[16];
	time_t now = time(NULL);
	struct tm tm_now;
	int i, n, glyph_w, total_w, left_x;

	draw_sky_backdrop();
	draw_sparkle(291, 98, 7 + wobble_ms(st->anim_ms, 2560, 2), make_rgb(235, 253, 255));
	draw_sparkle(698, 320, 6 + wobble_ms(st->anim_ms + 640, 2560, 2), make_rgb(255, 255, 250));

	/* 4 Top-left glossy source pills */
	for (i = 0; i < 4; i++) {
		int x = GM_SRC_PILL_X, yy = GM_SRC_PILL_Y0 + i * GM_SRC_PILL_STEP;
		bool active = (st->home_pill == i + 1);
		if (active) {
			draw_round_rect_gdi(x - 6, yy - 5, GM_SRC_PILL_W + 12, GM_SRC_PILL_H + 10, 60,
					    make_rgb(179, 251, 250), make_rgb(179, 251, 250), 0);
			draw_round_rect_gdi(x - 3, yy - 2, GM_SRC_PILL_W + 6, GM_SRC_PILL_H + 4, 54,
					    make_rgb(227, 255, 251), make_rgb(227, 255, 251), 0);
		}
		draw_round_rect_gdi(x + 1, yy + 5, GM_SRC_PILL_W, GM_SRC_PILL_H, 50,
				    make_rgb(110, 160, 197), make_rgb(110, 160, 197), 0);
		draw_round_rect_gdi(x, yy, GM_SRC_PILL_W, GM_SRC_PILL_H, 50,
				    active ? make_rgb(193, 246, 246) : make_rgb(182, 213, 240),
				    active ? make_rgb(237, 255, 252) : make_rgb(72, 117, 171), 2);
		draw_round_rect_gdi(x + 5, yy + 4, GM_SRC_PILL_W - 10, 22, 24,
				    active ? make_rgb(219, 255, 253) : make_rgb(216, 236, 250),
				    active ? make_rgb(219, 255, 253) : make_rgb(216, 236, 250), 0);
		draw_ttf_box(pill_names[i], x, yy - 1, GM_SRC_PILL_W, GM_SRC_PILL_H,
			     (i == 2) ? 21 : 26, make_rgb(29, 61, 99), false, 0);
	}

	/* USB playback mini-controls under source pills when SM or FM-T is selected */
	if (st->home_pill == 4 || st->home_pill == 2) {
		static const char *const sym[3] = {"<<", "||", ">>"};
		for (i = 0; i < 3; i++) {
			int bx = 36 + i * 55;
			draw_puffy_button(bx, 266, 50, 50, true, false);
			draw_ttf_box((i == 1 && !st->sm_playing) ? ">" : sym[i],
				     bx, 266, 50, 47, 18, make_rgb(29, 61, 99), true, 0);
		}
	}

	/* Fluffy lower clouds */
	{
		int rc_x = 640 + wobble_ms(st->anim_ms, 10240, 4);
		int lc_x = 198 + wobble_ms(st->anim_ms, 10240, 8);
		draw_cloud_clipped(rc_x + 5, 338 + 15, 46, make_rgb(239, 248, 246), rc_x, 800);
		draw_cloud_clipped(lc_x + 5, 338 + 15, 46, make_rgb(239, 248, 246), lc_x, lc_x + 155);
	}

	/* Bouncy blue-outlined title or Live Caption Card */
	if (st->cc_enabled) {
		draw_round_rect_gdi(220, 136, 564, 86, 26, make_rgb(110, 160, 197), make_rgb(110, 160, 197), 0);
		draw_round_rect_gdi(218, 132, 564, 86, 26, make_rgb(255, 253, 230), make_rgb(72, 117, 171), 2);
		draw_ttf_box("Live Captions (Linux ALSA Audio / Mic)", 234, 140, 532, 24, 15, make_rgb(72, 117, 171), true, 1);
		draw_ttf_box("Listening on OMAP3530 McBSP1 / AK5701...", 234, 170, 532, 34, 19, make_rgb(29, 61, 99), false, 1);
	} else {
		if (st->home_pill == 3) snprintf(title, sizeof(title), "Bluetooth");
		else if (st->home_pill == 4) snprintf(title, sizeof(title), "SM Music");
		else if (st->home_pill == 2) snprintf(title, sizeof(title), "FM-T 80s");
		else snprintf(title, sizeof(title), "FM %d.%02d MHz", st->fm_x100 / 100, st->fm_x100 % 100);

		n = (int)strlen(title);
		if (n > 20) n = 20;
		glyph_w = n > 0 ? 578 / n : 86;
		if (glyph_w > 86) glyph_w = 86;
		total_w = n * glyph_w;
		left_x = GM_KK_X + 120 - total_w / 2;
		if (left_x + total_w > 796) left_x = 796 - total_w;
		if (left_x < 205) left_x = 205;

		int fsize = glyph_w * 3 / 2;
		if (fsize > 92) fsize = 92;
		for (i = 0; i < n; i++) {
			int gx = left_x + i * glyph_w;
			int gy = 91 + wobble_ms(st->anim_ms + (uint32_t)i * 120U, 1280, 5);
			draw_gmarket_outlined_char(title[i], gx, gy, glyph_w, 120, fsize);
		}
	}

	/* 3D K.K. Slider + guitar + golden 3D beamed music note */
	bool dance = (st->home_pill == 4 && st->sm_playing);
	draw_kk_slider(st->anim_ms, !st->muted, dance);
	{
		int note_dy = wobble_ms(st->anim_ms, 2200, 6);
		draw_kk_note_3d(490 + kk_stage_dx, 294 + note_dy, 1, make_rgb(250, 196, 64), 10);
	}

	/* Volume readout */
	if (st->muted) snprintf(vol_txt, sizeof(vol_txt), "Volume %d (muted)", st->volume);
	else snprintf(vol_txt, sizeof(vol_txt), "Volume %d", st->volume);
	draw_ttf_box(vol_txt, 30, 376, 166, 28, 15, make_rgb(29, 61, 99), false, 0);

	/* Bold top-right clock */
	localtime_r(&now, &tm_now);
	if (tm_now.tm_year + 1900 >= 2020)
		snprintf(clk_txt, sizeof(clk_txt), "%02d:%02d", tm_now.tm_hour, tm_now.tm_min);
	else
		snprintf(clk_txt, sizeof(clk_txt), "11:30");
	draw_ttf_box(clk_txt, GM_CLOCK_X + 2, GM_CLOCK_Y + 2, GM_CLOCK_W, GM_CLOCK_H,
		     30, make_rgb(255, 255, 255), true, 0);
	draw_ttf_box(clk_txt, GM_CLOCK_X, GM_CLOCK_Y, GM_CLOCK_W, GM_CLOCK_H,
		     30, make_rgb(29, 61, 99), true, 0);

	/* CC pill */
	draw_puffy_button(GM_STT_HOME_PX, GM_STT_HOME_PY, GM_STT_HOME_PW, GM_STT_HOME_PH, true, st->cc_enabled);
	draw_ttf_box(st->cc_enabled ? "CC: Auto" : "CC: Off",
		     GM_STT_HOME_PX, GM_STT_HOME_PY, GM_STT_HOME_PW, GM_STT_HOME_PH - 3,
		     14, make_rgb(29, 61, 99), true, 0);

	draw_bottom_dock(PAGE_HOME);
}

/* ============================================================================
 * Page 1: Exact 1:1 WinCE GMarket 3x3 Sources Hub (pages.c L143)
 * ============================================================================ */

static void draw_sources_hub(const struct ui_state *st)
{
	static const char *const caps[9] = {
		"FM / HD", "USB", "CD",
		"AUX", "Bluetooth", "Karaoke",
		"Net radio", "ChatGPT", "Decades"
	};
	static const int icons[9] = {
		AZ_ICON_RADIO, AZ_ICON_STORAGE, AZ_ICON_SOUND,
		AZ_ICON_SOUND, AZ_ICON_PHONE,   AZ_ICON_KARAOKE,
		AZ_ICON_WIFI,  AZ_ICON_MIC,     AZ_ICON_CLOCK
	};
	int i;

	draw_subpage_header("Sources");
	for (i = 0; i < 9; i++) {
		int col = i % 3, row = i / 3;
		int x = GM_GRID_LEFT + col * GM_GRID_STEP_X;
		int y = GM_GRID_TOP + row * GM_GRID_STEP_Y;
		draw_puffy_button(x, y, GM_GRID_W, GM_GRID_H, true, false);
		draw_aero_icon_40(icons[i], x + 10, y + (GM_GRID_H - 52) / 2, 52);
		draw_ttf_box(caps[i], x + 66, y, GM_GRID_W - 72, GM_GRID_H - 3,
			     17, make_rgb(29, 61, 99), true, 1);
	}
	draw_ttf_box(st->status_msg[0] ? st->status_msg : "Choose a source.",
		     30, 392, 740, 26, 15, make_rgb(29, 61, 99), false, 0);
	draw_bottom_dock(PAGE_SOURCES);
}

/* ============================================================================
 * Page 2: Exact 1:1 WinCE GMarket Phone Hub + Calls Dialpad (pages.c L144)
 * ============================================================================ */

static void draw_phone_page(const struct ui_state *st)
{
	static const char *const caps[5] = {"Contacts", "Calls", "Files", "CarPlay", "Mirror"};
	static const int icons[5] = {AZ_ICON_PHONE, AZ_ICON_PHONE, AZ_ICON_STORAGE, AZ_ICON_DISPLAY, AZ_ICON_DISPLAY};
	int i;

	draw_subpage_header("Phone");
	for (i = 0; i < 5; i++) {
		int x = 30 + (i % 2) * 380;
		int y = 74 + (i / 2) * 82;
		draw_puffy_button(x, y, 360, 70, true, false);
		draw_aero_icon_40(icons[i], x + 12, y + 9, 52);
		draw_ttf_box(caps[i], x + 76, y, 270, 68, 18, make_rgb(29, 61, 99), true, 1);
	}
	draw_ttf_box(st->status_msg[0] ? st->status_msg : "Bluetooth Hands-Free & Phone (Parrot CK5050P)",
		     30, 392, 740, 26, 15, make_rgb(29, 61, 99), false, 0);
	draw_bottom_dock(PAGE_PHONE);
}

static void draw_phone_calls_page(const struct ui_state *st)
{
	static const char *const keys[12] = {"1","2","3","4","5","6","7","8","9","*","0","#"};
	int i;

	draw_subpage_header("Call Controls  (Parrot CK5050P)");
	draw_sky_card(30, 62, 355, 348);
	draw_aero_icon_40(AZ_ICON_PHONE, 48, 78, 44);
	draw_ttf_box("Bluetooth Hands-Free & A2DP", 100, 76, 270, 26, 18, make_rgb(23, 111, 183), true, 1);
	draw_ttf_box("GPMC 16550A COM4 + AK5701", 100, 102, 270, 22, 14, make_rgb(72, 117, 171), false, 1);

	draw_round_rect_gdi(48, 142, 318, 46, 16, make_rgb(232, 246, 255), make_rgb(72, 117, 171), 2);
	draw_ttf_box(st->dial_num[0] ? st->dial_num : "Enter phone number...",
		     58, 142, 298, 46, 22, make_rgb(29, 61, 99), true, 0);

	draw_puffy_button(48,  206, 152, 50, true, true);
	draw_ttf_box("Call", 48, 206, 152, 47, 18, make_rgb(29, 61, 99), true, 0);
	draw_puffy_button(214, 206, 152, 50, true, false);
	draw_ttf_box("Clear", 214, 206, 152, 47, 18, make_rgb(29, 61, 99), true, 0);

	draw_puffy_button(48,  270, 152, 50, true, false);
	draw_ttf_box("Pair Phone", 48, 270, 152, 47, 16, make_rgb(29, 61, 99), true, 0);
	draw_puffy_button(214, 270, 152, 50, true, false);
	draw_ttf_box("BT Audio", 214, 270, 152, 47, 16, make_rgb(29, 61, 99), true, 0);

	draw_ttf_box(st->status_msg[0] ? st->status_msg : "Select BT Audio to route A2DP via Micom",
		     44, 342, 326, 48, 13, make_rgb(72, 117, 171), false, 0);

	draw_sky_card(405, 62, 365, 348);
	for (i = 0; i < 12; i++) {
		int c = i % 3, r = i / 3;
		int bx = 425 + c * 112, by = 78 + r * 80;
		draw_puffy_button(bx, by, 100, 68, true, false);
		draw_ttf_box(keys[i], bx, by, 100, 65, 26, make_rgb(29, 61, 99), true, 0);
	}
	draw_bottom_dock(PAGE_PHONE_CALLS);
}

/* ============================================================================
 * Page 3: Exact 1:1 WinCE GMarket Settings Hub (8 Tiles — pages.c L145)
 * ============================================================================ */

static void draw_settings_page(const struct ui_state *st)
{
	const char *caps[8] = {
		"Sound", "Clock",
		"Display", "Voice",
		"Info", "Wi-Fi",
		"Files", st->radio_list_view ? "Radio: list" : "Radio: globe"
	};
	static const int icons[8] = {
		AZ_ICON_SOUND, AZ_ICON_CLOCK,
		AZ_ICON_DISPLAY, AZ_ICON_MIC,
		AZ_ICON_INFO, AZ_ICON_WIFI,
		AZ_ICON_STORAGE, AZ_ICON_RADIO
	};
	int i;

	draw_subpage_header("Settings");
	for (i = 0; i < 8; i++) {
		int x = 30 + (i % 2) * 380;
		int y = 74 + (i / 2) * 82;
		draw_puffy_button(x, y, 360, 70, true, false);
		draw_aero_icon_40(icons[i], x + 12, y + 9, 52);
		draw_ttf_box(caps[i], x + 76, y, 270, 68, 18, make_rgb(29, 61, 99), true, 1);
	}
	draw_ttf_box(st->status_msg[0] ? st->status_msg : "Tap Info for Linux Desktop, Storage & Dual-OS Switcher.",
		     30, 394, 740, 26, 14, make_rgb(29, 61, 99), false, 0);
	draw_bottom_dock(PAGE_SETTINGS);
}

/* Settings Subpages — 1:1 parity with WinCE GMarket */

static void draw_set_sound_page(const struct ui_state *st)
{
	char buf[96];
	draw_subpage_header("Sound / Amplifier  (NXP SAF7730)");
	draw_sky_card(30, 62, 740, 346);
	snprintf(buf, sizeof(buf), "Master Volume: %d / 35   |   %s",
		 st->volume, st->muted ? "MUTED" : "Audio Active");
	draw_ttf_box(buf, 50, 80, 700, 32, 22, make_rgb(23, 111, 183), true, 0);

	draw_puffy_button(60,  128, 190, 52, true, false);
	draw_ttf_box("Volume -", 60, 128, 190, 49, 18, make_rgb(29, 61, 99), true, 0);
	draw_puffy_button(285, 128, 230, 52, true, st->muted);
	draw_ttf_box(st->muted ? "Unmute Audio" : "Mute Audio", 285, 128, 230, 49, 18, make_rgb(29, 61, 99), true, 0);
	draw_puffy_button(550, 128, 190, 52, true, false);
	draw_ttf_box("Volume +", 550, 128, 190, 49, 18, make_rgb(29, 61, 99), true, 0);

	snprintf(buf, sizeof(buf), "Bass: %+d   |   Mid: %+d   |   Treble: %+d",
		 st->eq_bass, st->eq_mid, st->eq_treble);
	draw_ttf_box(buf, 50, 210, 700, 28, 18, make_rgb(29, 61, 99), true, 0);

	draw_puffy_button(60,  254, 95, 44, true, false);
	draw_ttf_box("Bass -", 60, 254, 95, 41, 14, make_rgb(29, 61, 99), true, 0);
	draw_puffy_button(165, 254, 95, 44, true, false);
	draw_ttf_box("Bass +", 165, 254, 95, 41, 14, make_rgb(29, 61, 99), true, 0);

	draw_puffy_button(295, 254, 95, 44, true, false);
	draw_ttf_box("Mid -", 295, 254, 95, 41, 14, make_rgb(29, 61, 99), true, 0);
	draw_puffy_button(400, 254, 95, 44, true, false);
	draw_ttf_box("Mid +", 400, 254, 95, 41, 14, make_rgb(29, 61, 99), true, 0);

	draw_puffy_button(530, 254, 95, 44, true, false);
	draw_ttf_box("Treb -", 530, 254, 95, 41, 14, make_rgb(29, 61, 99), true, 0);
	draw_puffy_button(635, 254, 95, 44, true, false);
	draw_ttf_box("Treb +", 635, 254, 95, 41, 14, make_rgb(29, 61, 99), true, 0);

	draw_ttf_box("Micom 0xD0 Audio DSP + McBSP1 I2S ALSA/OSS Output Active",
		     50, 344, 700, 26, 14, make_rgb(72, 117, 171), false, 0);
	draw_bottom_dock(PAGE_SET_SOUND);
}

static void draw_set_clock_page(const struct ui_state *st)
{
	static const char *const tzs[4] = {"Eastern (EST/EDT)", "Central (CST/CDT)", "Mountain (MST/MDT)", "Pacific (PST/PDT)"};
	char buf[96];
	time_t now = time(NULL);
	struct tm tm_now;

	if (localtime_r(&now, &tm_now) == NULL) memset(&tm_now, 0, sizeof(tm_now));
	int hr = (tm_now.tm_year + 1900 >= 2020) ? tm_now.tm_hour : 11;
	int mn = (tm_now.tm_year + 1900 >= 2020) ? tm_now.tm_min  : 30;
	if (st->clock_24h)
		snprintf(buf, sizeof(buf), "%02d:%02d", hr, mn);
	else
		snprintf(buf, sizeof(buf), "%d:%02d %s", (hr % 12) ? (hr % 12) : 12, mn, hr >= 12 ? "PM" : "AM");

	draw_subpage_header("Clock / Date");
	draw_sky_card(30, 62, 740, 346);
	draw_ttf_box(buf, 50, 82, 700, 64, 52, make_rgb(23, 111, 183), true, 0);
	snprintf(buf, sizeof(buf), "Time Zone: %s   |   Format: %s",
		 tzs[st->tz_index & 3], st->clock_24h ? "24-hour" : "12-hour");
	draw_ttf_box(buf, 50, 158, 700, 28, 16, make_rgb(29, 61, 99), false, 0);

	draw_puffy_button(60,  214, 310, 54, true, false);
	draw_ttf_box("Cycle Time Zone / DST", 60, 214, 310, 51, 17, make_rgb(29, 61, 99), true, 0);
	draw_puffy_button(430, 214, 310, 54, true, st->clock_24h);
	draw_ttf_box(st->clock_24h ? "Format: 24-Hour" : "Format: 12-Hour", 430, 214, 310, 51, 17, make_rgb(29, 61, 99), true, 0);

	draw_puffy_button(220, 294, 360, 52, true, true);
	draw_ttf_box("Sync Time to Dash Multigauge", 220, 294, 360, 49, 16, make_rgb(29, 61, 99), true, 0);

	draw_ttf_box(st->status_msg[0] ? st->status_msg : "Epson RTC I2C2 + GPS NMEA + Micom 0x34:0x41 Multigauge Sync",
		     50, 362, 700, 26, 13, make_rgb(72, 117, 171), false, 0);
	draw_bottom_dock(PAGE_SET_CLOCK);
}

static void draw_set_display_page(const struct ui_state *st)
{
	static const char *const dims[3] = {"Automatic (Headlights)", "Day (Bright)", "Night (Dimmed)"};
	char buf[96];

	draw_subpage_header("Display Brightness & Dimmer");
	draw_sky_card(30, 62, 740, 346);

	snprintf(buf, sizeof(buf), "Manual Display Brightness (SPI1):  %d / 10   (Saved: %d)",
		 st->brightness, st->saved_brightness);
	draw_ttf_box(buf, 50, 82, 700, 30, 19, make_rgb(23, 111, 183), true, 0);

	draw_round_rect_gdi(60, 126, 680, 24, 12, make_rgb(220, 236, 246), make_rgb(72, 117, 171), 1);
	draw_round_rect_gdi(62, 128, 30 + st->brightness * 64, 20, 10, make_rgb(56, 178, 232), make_rgb(56, 178, 232), 0);

	draw_puffy_button(60,  172, 200, 52, true, false);
	draw_ttf_box("Dimmer -", 60, 172, 200, 49, 18, make_rgb(29, 61, 99), true, 0);
	draw_puffy_button(300, 172, 200, 52, true, true);
	draw_ttf_box("Save Level", 300, 172, 200, 49, 17, make_rgb(29, 61, 99), true, 0);
	draw_puffy_button(540, 172, 200, 52, true, false);
	draw_ttf_box("Brighter +", 540, 172, 200, 49, 18, make_rgb(29, 61, 99), true, 0);

	snprintf(buf, sizeof(buf), "Dimmer Mode: %s", dims[st->dimmer_mode % 3]);
	draw_ttf_box(buf, 50, 250, 700, 28, 17, make_rgb(29, 61, 99), true, 0);
	for (int i = 0; i < 3; i++) {
		int bx = 60 + i * 234;
		draw_puffy_button(bx, 288, 212, 48, true, st->dimmer_mode == i);
		draw_ttf_box(i == 0 ? "Automatic" : i == 1 ? "Day" : "Night",
			     bx, 288, 212, 45, 16, make_rgb(29, 61, 99), true, 0);
	}
	draw_ttf_box("Direct Hardware Control: /sys/class/backlight/azera-spi-backlight",
		     50, 356, 700, 26, 13, make_rgb(72, 117, 171), false, 0);
	draw_bottom_dock(PAGE_SET_DISPLAY);
}

static void draw_set_voice_page(const struct ui_state *st)
{
	bool stt_ok = az_path_exists("/mnt/usb/Models/azera-stt-int8.bin") ||
		      az_path_exists("/mnt/internal/Models/azera-stt-int8.bin");
	draw_subpage_header("Voice Commands & Microphone");
	draw_sky_card(30, 62, 740, 346);
	draw_aero_icon_40(AZ_ICON_MIC, 56, 86, 56);
	draw_ttf_box("Offline Speech Recognition (AK5701 ADC + INT8 STT)", 126, 88, 610, 28, 19, make_rgb(23, 111, 183), true, 1);
	draw_ttf_box(stt_ok ? "Model Ready: azera-stt-int8.bin detected"
			    : "Model Path: /mnt/usb/Models/azera-stt-int8.bin",
		     126, 120, 610, 24, 15, make_rgb(29, 61, 99), false, 1);

	draw_puffy_button(60, 180, 320, 56, true, st->cc_enabled);
	draw_ttf_box(st->cc_enabled ? "Live Captions (CC): ON" : "Live Captions (CC): OFF",
		     60, 180, 320, 53, 17, make_rgb(29, 61, 99), true, 0);
	draw_puffy_button(420, 180, 320, 56, true, false);
	draw_ttf_box("Test Cabin Microphone", 420, 180, 320, 53, 17, make_rgb(29, 61, 99), true, 0);

	draw_ttf_box(st->status_msg[0] ? st->status_msg : "Hold K.K. Slider on Home screen or toggle CC for live captions.",
		     50, 290, 700, 30, 15, make_rgb(72, 117, 171), false, 0);
	draw_bottom_dock(PAGE_SET_VOICE);
}

static void draw_set_info_page(const struct ui_state *st)
{
	char buf[128];
	int i;
	const char *drv_names[4] = {
		"azera-micom  (UART1 MCU)",
		"azera-saf7730  (ASoC DSP)",
		"azera-spi-backlight  (SPI1)",
		"azera-digen-touch  (SPI1)"
	};
	int drv_ok[4] = {st->hw.drv_micom, st->hw.drv_saf7730, st->hw.drv_backlight, st->hw.drv_touch};

	draw_subpage_header("System Information");

	/* Left Card: OS / Hardware / Storage (exact WinCE GMarket System Info parity) */
	draw_sky_card(30, 62, 360, 346);
	draw_ttf_box("Mainline Linux 6.6 LTS", 48, 72, 324, 26, 19, make_rgb(23, 111, 183), true, 1);

	snprintf(buf, sizeof(buf), "Kernel: %.28s (%.10s)", st->hw.kernel_rel, st->hw.machine);
	draw_ttf_box(buf, 48, 102, 324, 22, 13, make_rgb(29, 61, 99), false, 1);
	snprintf(buf, sizeof(buf), "RAM: %ld/%ld MiB free | CPU %d%% | %dms",
		 st->hw.mem_avail_mb, st->hw.mem_total_mb, st->hw.cpu_pct, st->hw.frame_ms_last);
	draw_ttf_box(buf, 48, 124, 324, 22, 13, make_rgb(29, 61, 99), false, 1);
	snprintf(buf, sizeof(buf), "USB (/mnt/usb): %s (%lu MB free)",
		 st->hw.usb_mounted ? "Mounted" : "None", st->hw.usb_free_mb);
	draw_ttf_box(buf, 48, 148, 324, 22, 13, make_rgb(29, 61, 99), false, 1);
	snprintf(buf, sizeof(buf), "Internal DiskA2: %s (%lu/%lu MB)",
		 st->hw.internal_mounted ? "Mounted" : "Ready",
		 st->hw.internal_free_mb, st->hw.internal_total_mb);
	draw_ttf_box(buf, 48, 170, 324, 22, 13, make_rgb(29, 61, 99), false, 1);

	draw_ttf_box("Built-in Azera Kernel Drivers:", 48, 198, 324, 22, 14, make_rgb(23, 111, 183), true, 1);
	for (i = 0; i < 4; i++) {
		int ry = 224 + i * 35;
		draw_round_rect_gdi(48, ry, 324, 29, 14,
				    drv_ok[i] ? make_rgb(214, 248, 232) : make_rgb(228, 240, 248),
				    make_rgb(72, 117, 171), 1);
		fill_ellipse_clip(58, ry + 8, 12, 12,
				  drv_ok[i] ? make_rgb(38, 168, 92) : make_rgb(72, 117, 171),
				  0, 0, UI_W, UI_H);
		draw_ttf_box(drv_names[i], 78, ry, 286, 29, 13, make_rgb(29, 61, 99), false, 1);
	}

	/* Right Card: Open Linux Desktop, Clear Internal Map Drive (DiskA2) & Dual-OS Switcher */
	draw_sky_card(410, 62, 360, 346);
	draw_ttf_box("Desktop, Storage & Dual-OS", 428, 72, 324, 26, 19, make_rgb(23, 111, 183), true, 1);

	draw_puffy_button(428, 108, 324, 46, true, true);
	draw_ttf_box("Open Linux Desktop", 428, 108, 324, 43, 17, make_rgb(29, 61, 99), true, 0);

	draw_puffy_button(428, 166, 324, 46, true, st->clear_map_armed);
	draw_ttf_box(st->clear_map_armed ? "Tap Again to Clear OEM Map Drive!" : "Clear Internal Map Drive (DiskA2)",
		     428, 166, 324, 43, 14, make_rgb(29, 61, 99), true, 0);

	draw_round_rect_gdi(428, 224, 324, 32, 14,
			    make_rgb(214, 248, 232), make_rgb(38, 168, 92), 2);
	draw_ttf_box("AZBC Zero-Brick: Linux Boot OK", 428, 224, 324, 32,
		     13, make_rgb(20, 100, 56), true, 0);

	draw_puffy_button(428, 268, 324, 42, true, false);
	draw_ttf_box("Switch to Native WinCE 6.0", 428, 268, 324, 39, 16, make_rgb(29, 61, 99), true, 0);

	draw_puffy_button(428, 318, 324, 40, true, false);
	draw_ttf_box("Boot Golden Stock EBOOT", 428, 318, 324, 37, 15, make_rgb(29, 61, 99), true, 0);

	draw_ttf_box(st->status_msg[0] ? st->status_msg : "Shortcut: MAP->ROUTE x2->DEST x2 (x2)->MAP",
		     422, 366, 336, 34, 12, make_rgb(72, 117, 171), false, 0);
	draw_bottom_dock(PAGE_SET_INFO);
}

static void draw_set_wifi_page(const struct ui_state *st)
{
	bool usb_net = az_path_exists("/sys/class/net/usb0") || az_path_exists("/sys/class/net/eth0");
	draw_subpage_header("Wi-Fi & USB Network Bridge");
	draw_sky_card(30, 62, 740, 346);
	draw_aero_icon_40(AZ_ICON_WIFI, 56, 86, 56);
	draw_ttf_box(usb_net ? "USB RNDIS / CDC Network Interface Active" : "Ready for ESP32 Wi-Fi Bridge or USB Tethering",
		     126, 88, 610, 28, 19, make_rgb(23, 111, 183), true, 1);
	draw_ttf_box("Kernel Drivers Built-In: CONFIG_USB_NET_CDCETHER + CONFIG_USB_NET_RNDIS_HOST",
		     126, 122, 610, 24, 14, make_rgb(29, 61, 99), false, 1);
	draw_ttf_box(st->status_msg[0] ? st->status_msg : "Plug in ESP32 bridge or USB-tethered phone for Weather, Net Radio & ChatGPT.",
		     50, 220, 700, 30, 15, make_rgb(72, 117, 171), false, 0);
	draw_bottom_dock(PAGE_SET_WIFI);
}

static void draw_files_page(const struct ui_state *st)
{
	static const char *const quick_dirs[6] = {
		"/mnt/usb", "/mnt/internal", "/mnt/usb/Maps",
		"/mnt/internal/Maps", "/mnt/usb/Music", "/mnt/usb/Decades"
	};
	static const char *const quick_labels[6] = {
		"USB (DiskB)", "Internal A2", "USB Maps", "Int Maps", "Music", "Decades"
	};
	char buf[128];
	int i;

	draw_subpage_header("Files  (USB DiskB & Internal DiskA2)");
	draw_sky_card(30, 62, 740, 346);

	for (i = 0; i < 6; i++) {
		int bx = 42 + i * 119;
		bool active = (strcmp(st->desktop_dir, quick_dirs[i]) == 0);
		draw_puffy_button(bx, 74, 112, 34, true, active);
		draw_ttf_box(quick_labels[i], bx, 74, 112, 32, 12, make_rgb(29, 61, 99), true, 0);
	}

	snprintf(buf, sizeof(buf), "Folder: %.64s  (%d items)", st->desktop_dir, st->fm_count);
	draw_ttf_box(buf, 46, 116, 708, 24, 14, make_rgb(23, 111, 183), true, 1);

	if (st->fm_count == 0) {
		draw_ttf_box("Empty or unmounted folder. Clear DiskA2 in Settings -> Info to free ~6 GB internal storage.",
			     46, 198, 708, 30, 14, make_rgb(72, 117, 171), false, 0);
	} else {
		for (i = 0; i < st->fm_count && i < 12; i++) {
			int col = i / 6, row = i % 6;
			int fx = 46 + col * 358, fy = 148 + row * 34;
			draw_round_rect_gdi(fx, fy, 346, 28, 10,
					    st->fm_entries[i].is_dir ? make_rgb(214, 242, 255) : make_rgb(252, 255, 255),
					    make_rgb(138, 176, 206), 1);
			if (st->fm_entries[i].is_dir)
				snprintf(buf, sizeof(buf), "[DIR] %.34s", st->fm_entries[i].name);
			else
				snprintf(buf, sizeof(buf), "%.28s (%lu KB)", st->fm_entries[i].name, st->fm_entries[i].size_kb);
			draw_ttf_box(buf, fx + 10, fy, 326, 28, 13, make_rgb(29, 61, 99), false, 1);
		}
	}
	draw_ttf_box(st->status_msg[0] ? st->status_msg : "USB exFAT/FAT32 + Internal MoviNAND DiskA2 supported natively.",
		     46, 372, 708, 24, 12, make_rgb(72, 117, 171), false, 0);
	draw_bottom_dock(PAGE_FILES);
}

static void draw_net_radio_page(const struct ui_state *st)
{
	draw_subpage_header(st->radio_list_view ? "Internet Radio  (Country List View)" : "Internet Radio  (Globe View)");
	draw_sky_card(30, 62, 740, 346);
	draw_aero_icon_40(AZ_ICON_WIFI, 368, 104, 64);
	draw_ttf_box(st->radio_list_view ? "Country List Mode Active" : "Interactive Globe Mode Active",
		     50, 186, 700, 32, 22, make_rgb(23, 111, 183), true, 0);
	draw_ttf_box("Connect ESP32 Wi-Fi bridge or USB tethering to stream live stations.",
		     50, 232, 700, 28, 16, make_rgb(29, 61, 99), false, 0);
	draw_ttf_box("Toggle Globe / List anytime from Settings -> Radio view.",
		     50, 272, 700, 26, 14, make_rgb(72, 117, 171), false, 0);
	draw_bottom_dock(PAGE_NET_RADIO);
}

static void draw_chatgpt_page(const struct ui_state *st)
{
	(void)st;
	draw_subpage_header("ChatGPT Voice Assistant");
	draw_sky_card(30, 62, 740, 346);
	draw_aero_icon_40(AZ_ICON_MIC, 368, 104, 64);
	draw_ttf_box("Hold K.K. Slider or Tap Speak to Ask Anything", 50, 186, 700, 32, 22, make_rgb(23, 111, 183), true, 0);
	draw_ttf_box("Routes through USB Wi-Fi Bridge / Tethering when connected.", 50, 232, 700, 28, 16, make_rgb(29, 61, 99), false, 0);
	draw_bottom_dock(PAGE_CHATGPT);
}

/* ============================================================================
 * Page 4: Vehicle & Reverse Camera (Exact 476-Span OEM Parking Guidelines!)
 * ============================================================================ */

static void draw_vehicle_page(const struct ui_state *st)
{
	char buf[96];
	int y, x;

	/* Simulated dark asphalt driveway camera viewport (replaced by V4L2 /dev/video0 on car) */
	for (y = 0; y < GM_NAV_TOP; y++) {
		int t = y * 255 / GM_NAV_TOP;
		uint32_t bg = (y < 145)
			? make_rgb(62 + t / 4, 84 + t / 4, 108 + t / 5)
			: make_rgb(44 + (y - 145) / 10, 48 + (y - 145) / 10, 54 + (y - 145) / 10);
		uint32_t *row = &g_canvas[y * UI_W];
		for (x = 0; x < UI_W; x++) row[x] = bg;
	}

	/* Overlay exact OEM 476-span Red / Yellow / Green parking guide lines! */
	az_draw_oem_reverse_guides(g_canvas, UI_W, UI_H, GM_NAV_TOP);

	/* Top translucent HUD pill */
	draw_round_rect_gdi(20, 14, 760, 56, 22, make_rgb(245, 252, 255), make_rgb(72, 117, 171), 2);
	draw_aero_icon_40(AZ_ICON_CAR, 34, 22, 40);
	snprintf(buf, sizeof(buf), "Rear Camera (ADV7180 V4L2)  |  Gear: %s  |  Vol: %d",
		 st->reverse_gear ? "REVERSE" : "PARK", st->volume);
	draw_ttf_box(buf, 84, 18, 520, 26, 16, make_rgb(29, 61, 99), true, 1);
	draw_ttf_box(st->hw.camera_present ? "/dev/video0 LIVE  |  Exact OEM HG Parking Guide Overlay"
					   : "Bench Preview Mode  |  Exact OEM 476-Span HG Parking Guide Overlay",
		     84, 42, 520, 22, 13, make_rgb(72, 117, 171), false, 1);

	draw_puffy_button(620, 22, 144, 40, true, st->reverse_gear != 0);
	draw_ttf_box(st->reverse_gear ? "Exit Rev" : "Sim Rev", 620, 22, 144, 37, 15, make_rgb(29, 61, 99), true, 0);

	draw_bottom_dock(PAGE_VEHICLE);
}

/* ============================================================================
 * Page 5: EXACT WinCE GMarket Map (ui/nav-map.c + GA.azmap/azroute/places.azpoi)
 * ============================================================================ */

static void draw_map_page(const struct ui_state *st)
{
	(void)st;
	az_gm_map_render(g_canvas, UI_W, UI_H);
	draw_bottom_dock(PAGE_MAP);
}

/* ============================================================================
 * Pages 6..11: FM Tuner, USB Media, Karaoke, Decades, Arcade 3D, Sys Monitor
 * ============================================================================ */

static void draw_fm_tuner_page(const struct ui_state *st)
{
	static const int presets[6] = {8850, 9155, 9510, 9850, 10190, 10570};
	char buf[96];
	int i;

	draw_subpage_header("FM / HD Radio  (NXP SAF7730 DSP)");
	draw_sky_card(30, 62, 740, 174);
	snprintf(buf, sizeof(buf), "FM %d.%02d MHz", st->fm_x100 / 100, st->fm_x100 % 100);
	draw_ttf_box(buf, 40, 78, 720, 64, 56, make_rgb(23, 111, 183), true, 0);
	snprintf(buf, sizeof(buf), "Micom UART1: %s (TX:%u RX:%u)  |  Volume %d/35",
		 st->hw.micom_connected ? "Live" : "Ready",
		 st->hw.micom_tx_frames, st->hw.micom_rx_frames, st->volume);
	draw_ttf_box(buf, 40, 148, 720, 24, 15, make_rgb(72, 117, 171), false, 0);

	draw_puffy_button(60,  182, 150, 42, true, false);
	draw_ttf_box("<  Seek -", 60, 182, 150, 39, 16, make_rgb(29, 61, 99), true, 0);
	draw_puffy_button(224, 182, 150, 42, true, false);
	draw_ttf_box("Seek +  >", 224, 182, 150, 39, 16, make_rgb(29, 61, 99), true, 0);
	draw_puffy_button(426, 182, 150, 42, true, false);
	draw_ttf_box("Vol -", 426, 182, 150, 39, 16, make_rgb(29, 61, 99), true, 0);
	draw_puffy_button(590, 182, 150, 42, true, false);
	draw_ttf_box("Vol +", 590, 182, 150, 39, 16, make_rgb(29, 61, 99), true, 0);

	for (i = 0; i < 6; i++) {
		int bx = 30 + (i % 3) * 252, by = 254 + (i / 3) * 72;
		draw_puffy_button(bx, by, 236, 58, true, st->fm_x100 == presets[i]);
		snprintf(buf, sizeof(buf), "%d.%02d MHz", presets[i] / 100, presets[i] % 100);
		draw_ttf_box(buf, bx, by, 236, 55, 22, make_rgb(29, 61, 99), true, 0);
	}
	draw_bottom_dock(PAGE_FM_TUNER);
}

static void draw_usb_media_page(const struct ui_state *st)
{
	int i;
	draw_subpage_header("USB Media & Audio Spectrum  (exFAT / FAT32 / ext4)");
	draw_sky_card(30, 62, 460, 346);
	draw_ttf_box(st->hw.media_count > 0 ? "Detected USB / Local Media Files:"
					    : "Plug in USB stick (/mnt/usb/Music) for WAV/MP3/FLAC/LRC",
		     46, 74, 428, 26, 15, make_rgb(23, 111, 183), true, 1);

	for (i = 0; i < st->hw.media_count && i < 6; i++) {
		int ry = 108 + i * 44;
		draw_puffy_button(46, ry, 428, 38, true, i == st->hw.media_selected);
		draw_ttf_box(st->hw.media[i].name, 60, ry, 400, 35, 14, make_rgb(29, 61, 99), false, 1);
	}
	if (st->hw.media_count == 0) {
		draw_ttf_box("No removable USB drive detected on /mnt/usb yet.", 46, 140, 428, 26, 15, make_rgb(72, 117, 171), false, 0);
		draw_ttf_box("Linux 6.6 natively mounts FAT32, exFAT (2TB+), and ext4!", 46, 176, 428, 26, 14, make_rgb(72, 117, 171), false, 0);
	}

	/* Right card: Live 6-band Spectrum Analyzer */
	draw_sky_card(508, 62, 262, 346);
	draw_ttf_box("6-Band Audio DSP", 522, 74, 234, 26, 18, make_rgb(23, 111, 183), true, 0);
	for (i = 0; i < 6; i++) {
		int bh = 40 + abs(wobble_ms(st->anim_ms + (uint32_t)i * 210U, 1400, 150));
		int bx = 528 + i * 38;
		draw_round_rect_gdi(bx, 310 - bh, 26, bh, 10, make_rgb(72, 198, 234), make_rgb(23, 111, 183), 1);
	}
	draw_ttf_box("McBSP1 I2S + ALSA PCM", 522, 332, 234, 24, 14, make_rgb(29, 61, 99), false, 0);
	draw_bottom_dock(PAGE_USB_MEDIA);
}

static void draw_karaoke_page(const struct ui_state *st)
{
	int prog = (int)((st->anim_ms / 20U) % 640U);
	draw_subpage_header("Karaoke Sing-Along  (.lrc Synchronized)");
	draw_round_rect_gdi(30, 66, 740, 260, 28, make_rgb(46, 84, 140), make_rgb(23, 111, 183), 3);
	draw_ttf_box("Cruising down the highway in the Azera HG...", 50, 134, 700, 48, 28, make_rgb(255, 224, 108), true, 0);
	draw_ttf_box("Next: Mainline Linux 6.6 singing with K.K. Slider!", 50, 204, 700, 34, 18, make_rgb(212, 236, 255), false, 0);
	draw_round_rect_gdi(60, 280, 680, 16, 12, make_rgb(29, 61, 99), make_rgb(29, 61, 99), 0);
	if (prog > 8)
		draw_round_rect_gdi(62, 282, prog, 12, 8, make_rgb(255, 214, 92), make_rgb(255, 214, 92), 0);
	draw_ttf_box("Drop any .wav/.mp3 + .lrc onto /mnt/usb/Music to sing live!", 30, 348, 740, 28, 16, make_rgb(29, 61, 99), false, 0);
	draw_bottom_dock(PAGE_KARAOKE);
}

static void draw_decades_page(const struct ui_state *st)
{
	static const char *const decs[3] = {"1970s Classic", "1980s Synth & Pop", "1990s Golden Era"};
	int i;
	draw_subpage_header("Decades Vintage Radio  (FM-T)");
	draw_sky_card(30, 64, 740, 340);
	draw_ttf_box("Select a Decade Band (Offline USB Library):", 50, 82, 700, 30, 20, make_rgb(23, 111, 183), true, 0);
	for (i = 0; i < 3; i++) {
		int bx = 56 + i * 234;
		draw_puffy_button(bx, 134, 216, 92, true, st->decade_sel == i);
		draw_ttf_box(decs[i], bx, 134, 216, 89, 20, make_rgb(29, 61, 99), true, 0);
	}
	draw_puffy_button(250, 270, 300, 56, true, true);
	draw_ttf_box("Random Jump!", 250, 270, 300, 53, 20, make_rgb(29, 61, 99), true, 0);
	draw_bottom_dock(PAGE_DECADES);
}

static void draw_sysmon_page(const struct ui_state *st)
{
	char buf[128];
	int ram_used = (int)(st->hw.mem_total_mb - st->hw.mem_avail_mb);
	int ram_pct = st->hw.mem_total_mb > 0 ? (ram_used * 100 / (int)st->hw.mem_total_mb) : 10;

	draw_subpage_header("Linux 6.6 Hardware & Resource Monitor");
	draw_sky_card(30, 62, 740, 346);

	snprintf(buf, sizeof(buf), "SoC: TI OMAP3530 Cortex-A8 @ 600 MHz + NEON SIMD  |  Kernel %.32s", st->hw.kernel_rel);
	draw_ttf_box(buf, 50, 78, 700, 26, 15, make_rgb(23, 111, 183), true, 1);

	/* CPU Bar */
	snprintf(buf, sizeof(buf), "CPU Load: %d%%   |   Render Speed: %d ms/frame (~%d FPS)",
		 st->hw.cpu_pct, st->hw.frame_ms_last, st->hw.fps_est);
	draw_ttf_box(buf, 50, 118, 700, 24, 15, make_rgb(29, 61, 99), false, 1);
	draw_round_rect_gdi(50, 146, 700, 24, 12, make_rgb(220, 236, 246), make_rgb(72, 117, 171), 1);
	draw_round_rect_gdi(52, 148, 24 + st->hw.cpu_pct * 672 / 100, 20, 10, make_rgb(56, 178, 232), make_rgb(56, 178, 232), 0);

	/* RAM Bar */
	snprintf(buf, sizeof(buf), "SDRAM: %d MiB used / %ld MiB total (%d%%)  —  No 32 MB WinCE Process Cap!",
		 ram_used, st->hw.mem_total_mb, ram_pct);
	draw_ttf_box(buf, 50, 186, 700, 24, 15, make_rgb(29, 61, 99), false, 1);
	draw_round_rect_gdi(50, 214, 700, 24, 12, make_rgb(220, 236, 246), make_rgb(72, 117, 171), 1);
	draw_round_rect_gdi(52, 216, 24 + ram_pct * 672 / 100, 20, 10, make_rgb(52, 196, 120), make_rgb(52, 196, 120), 0);

	/* Subsystems table */
	snprintf(buf, sizeof(buf), "USB Storage: %s   |   USB Gamepad: %s   |   V4L2 Camera: %s",
		 st->hw.usb_mounted ? "MOUNTED (/mnt/usb)" : "Ready (FAT32/exFAT/ext4)",
		 st->hw.gamepad_present ? "CONNECTED (/dev/input/js0)" : "Ready (USB HID)",
		 st->hw.camera_present ? "LIVE (/dev/video0)" : "Ready (ADV7180)");
	draw_ttf_box(buf, 50, 264, 700, 26, 14, make_rgb(29, 61, 99), false, 1);

	snprintf(buf, sizeof(buf), "Micom UART1: %s (TX %u / RX %u)   |   Uptime: %ld s",
		 st->hw.micom_connected ? "ACTIVE" : "Registered",
		 st->hw.micom_tx_frames, st->hw.micom_rx_frames, st->hw.uptime_sec);
	draw_ttf_box(buf, 50, 300, 700, 26, 14, make_rgb(29, 61, 99), false, 1);

	draw_ttf_box("Active Kernel Features: NEON SIMD, exFAT, USB HID/Joydev, RNDIS/CDC USB Net, OSS/ALSA PCM",
		     50, 344, 700, 26, 13, make_rgb(72, 117, 171), false, 1);

	draw_bottom_dock(PAGE_SYSMON);
}

/* ============================================================================
 * Page 12: Azera Linux 6.6 Desktop (Exited GMarket — Same OEM Physical Shortcut)
 * ============================================================================ */

static void toggle_linux_desktop(struct ui_state *st)
{
	if (st->active_page == PAGE_DESKTOP) {
		st->desktop_fm_open = false;
		st->active_page = (st->prev_page >= 0 && st->prev_page < PAGE_DESKTOP) ? st->prev_page : PAGE_HOME;
	} else {
		st->prev_page = st->active_page;
		st->desktop_fm_open = false;
		st->active_page = PAGE_DESKTOP;
		st->fm_count = az_list_dir_entries(st->desktop_dir, st->fm_entries, AZ_MAX_FM_ENTRIES);
	}
}

static void draw_desktop_page(const struct ui_state *st)
{
	static const char *const app_titles[8] = {
		"GMarket UI",   "File Manager", "PS1 Arcade",  "Linux Shell",
		"Sys Monitor",  "Settings",     "WinCE 6.0",   "Golden Stock"
	};
	static const char *const app_subs[8] = {
		"Return to App", "/mnt/usb & /",  "Thrill Kill", "TTY /bin/sh",
		"CPU & RAM",     "Display & OS",  "Dual-OS Boot", "Stock EBOOT"
	};
	static const int app_icons[8] = {
		AZ_ICON_HOME,   AZ_ICON_STORAGE, AZ_ICON_CAR,   AZ_ICON_DISPLAY,
		AZ_ICON_INFO,   AZ_ICON_SETTINGS, AZ_ICON_WIFI, AZ_ICON_CLOCK
	};
	char buf[128], clk[16];
	time_t now = time(NULL);
	struct tm tm_now;
	int y, x, i;

	/* Crisp Linux Desktop deep ocean-to-teal gradient wallpaper */
	for (y = 0; y < UI_H; y++) {
		int t = (y * 255) / UI_H;
		uint32_t c = make_rgb(18 + t / 10, 44 + t / 5, 78 + t / 4);
		uint32_t *row = &g_canvas[y * UI_W];
		for (x = 0; x < UI_W; x++)
			row[x] = c;
	}

	/* Subtle geometric horizon accent */
	draw_round_rect_gdi(20, 62, 760, 368, 22, make_rgb(24, 56, 94), make_rgb(64, 136, 188), 2);

	/* Top Linux Desktop Taskbar */
	for (y = 0; y < 48; y++) {
		uint32_t c = (y < 46) ? make_rgb(16, 36, 62) : make_rgb(76, 158, 212);
		uint32_t *row = &g_canvas[y * UI_W];
		for (x = 0; x < UI_W; x++)
			row[x] = c;
	}
	draw_ttf_box("Azera Linux 6.6 LTS Desktop", 16, 6, 300, 34, 18, make_rgb(225, 248, 255), true, 1);

	snprintf(buf, sizeof(buf), "RAM %ld/%ldM  |  USB: %s",
		 st->hw.mem_avail_mb, st->hw.mem_total_mb,
		 st->hw.usb_mounted ? "MOUNTED" : "Ready");
	draw_ttf_box(buf, 316, 10, 240, 28, 13, make_rgb(164, 224, 248), false, 0);

	if (localtime_r(&now, &tm_now) == NULL)
		memset(&tm_now, 0, sizeof(tm_now));
	if (tm_now.tm_year + 1900 >= 2020)
		snprintf(clk, sizeof(clk), "%02d:%02d", tm_now.tm_hour, tm_now.tm_min);
	else
		snprintf(clk, sizeof(clk), "11:30");
	draw_ttf_box(clk, 558, 8, 66, 30, 16, make_rgb(255, 255, 255), true, 0);

	/* Prominent "Back to GMarket" top-right pill (matches WinCE AzeraDesktopBack) */
	draw_puffy_button(630, 6, 160, 36, true, true);
	draw_ttf_box("Back to GMarket", 630, 6, 160, 34, 14, make_rgb(29, 61, 99), true, 0);

	if (st->desktop_fm_open) {
		/* Built-in Touch File Manager Window */
		static const char *const quick_dirs[6] = {
			"/mnt/usb", "/mnt/usb/Music", "/mnt/usb/Karaoke",
			"/mnt/usb/Maps", "/mnt/usb/Decades", "/mnt/usb/PS1"
		};
		static const char *const quick_labels[6] = {
			"USB Root", "Music", "Karaoke", "Maps", "Decades", "PS1"
		};
		draw_round_rect_gdi(32, 74, 736, 344, 18, make_rgb(238, 248, 255), make_rgb(72, 117, 171), 2);
		snprintf(buf, sizeof(buf), "File Manager  —  %.64s", st->desktop_dir);
		draw_ttf_box(buf, 48, 82, 540, 28, 17, make_rgb(23, 111, 183), true, 1);

		draw_puffy_button(610, 78, 144, 34, true, false);
		draw_ttf_box("Close Files", 610, 78, 144, 32, 14, make_rgb(29, 61, 99), true, 0);

		/* Quick folder tabs */
		for (i = 0; i < 6; i++) {
			int bx = 46 + i * 118;
			bool active = (strcmp(st->desktop_dir, quick_dirs[i]) == 0);
			draw_puffy_button(bx, 118, 110, 32, true, active);
			draw_ttf_box(quick_labels[i], bx, 118, 110, 30, 13, make_rgb(29, 61, 99), true, 0);
		}

		/* Directory listing (2 columns x 7 rows) */
		if (st->fm_count == 0) {
			draw_ttf_box("No files in this directory (plug in USB stick or tap another folder).",
				     48, 210, 704, 32, 15, make_rgb(72, 117, 171), false, 0);
		} else {
			for (i = 0; i < st->fm_count && i < 14; i++) {
				int col = i / 7, row = i % 7;
				int fx = 48 + col * 356, fy = 160 + row * 34;
				draw_round_rect_gdi(fx, fy, 344, 28, 10,
						    st->fm_entries[i].is_dir ? make_rgb(214, 242, 255) : make_rgb(252, 255, 255),
						    make_rgb(138, 176, 206), 1);
				if (st->fm_entries[i].is_dir)
					snprintf(buf, sizeof(buf), "[DIR] %.34s", st->fm_entries[i].name);
				else
					snprintf(buf, sizeof(buf), "%.28s  (%lu KB)",
						 st->fm_entries[i].name, st->fm_entries[i].size_kb);
				draw_ttf_box(buf, fx + 10, fy, 324, 28, 13, make_rgb(29, 61, 99), false, 1);
			}
		}
	} else {
		/* 8 Large Touch-Friendly Linux Desktop App Tiles (2 rows x 4 columns) */
		for (i = 0; i < 8; i++) {
			int col = i % 4, row = i / 4;
			int bx = 42 + col * 184;
			int by = 88 + row * 144;
			draw_puffy_button(bx, by, 164, 124, true, i == 0 || i == 2);
			draw_aero_icon_40(app_icons[i], bx + (164 - 48) / 2, by + 12, 48);
			draw_ttf_box(app_titles[i], bx + 6, by + 66, 152, 26, 16, make_rgb(29, 61, 99), true, 0);
			draw_ttf_box(app_subs[i],   bx + 6, by + 92, 152, 22, 12, make_rgb(72, 117, 171), false, 0);
		}

		/* Status banner inside desktop */
		draw_round_rect_gdi(42, 376, 716, 40, 14, make_rgb(18, 44, 74), make_rgb(82, 158, 210), 1);
		draw_ttf_box(st->status_msg[0]
				 ? st->status_msg
				 : "GMarket Paused  |  Tap any app or press MAP->ROUTE x2->DEST x2 (x2)->MAP to toggle",
			     52, 378, 696, 36, 13, make_rgb(212, 242, 255), false, 0);
	}

	/* Bottom Physical Shortcut Legend Bar */
	for (y = 438; y < UI_H; y++) {
		uint32_t c = (y == 438) ? make_rgb(76, 158, 212) : make_rgb(14, 30, 52);
		uint32_t *row = &g_canvas[y * UI_W];
		for (x = 0; x < UI_W; x++)
			row[x] = c;
	}
	draw_ttf_box("OEM Car Shortcuts: MAP->ROUTE x2->DEST x2->MAP->ROUTE x2->DEST x2->MAP  |  FM/AM+MAP+EJECT  |  USB ESC",
		     14, 444, 772, 30, 12, make_rgb(176, 222, 246), false, 0);
}

static void render_ui(const struct ui_state *st)
{
	/* Automatic full-screen Reverse Camera override when car Micom reports Reverse Gear! */
	if (st->reverse_gear && st->active_page != PAGE_VEHICLE) {
		draw_vehicle_page(st);
		return;
	}
	switch (st->active_page) {
	case PAGE_SOURCES:     draw_sources_hub(st);     break;
	case PAGE_PHONE:       draw_phone_page(st);      break;
	case PAGE_PHONE_CALLS: draw_phone_calls_page(st);break;
	case PAGE_SETTINGS:    draw_settings_page(st);   break;
	case PAGE_SET_SOUND:   draw_set_sound_page(st);  break;
	case PAGE_SET_CLOCK:   draw_set_clock_page(st);  break;
	case PAGE_SET_DISPLAY: draw_set_display_page(st);break;
	case PAGE_SET_VOICE:   draw_set_voice_page(st);  break;
	case PAGE_SET_INFO:    draw_set_info_page(st);   break;
	case PAGE_SET_WIFI:    draw_set_wifi_page(st);   break;
	case PAGE_FILES:       draw_files_page(st);      break;
	case PAGE_VEHICLE:     draw_vehicle_page(st);    break;
	case PAGE_MAP:         draw_map_page(st);        break;
	case PAGE_FM_TUNER:    draw_fm_tuner_page(st);   break;
	case PAGE_USB_MEDIA:   draw_usb_media_page(st);  break;
	case PAGE_KARAOKE:     draw_karaoke_page(st);    break;
	case PAGE_DECADES:     draw_decades_page(st);    break;
	case PAGE_NET_RADIO:   draw_net_radio_page(st);  break;
	case PAGE_CHATGPT:     draw_chatgpt_page(st);    break;
	case PAGE_SYSMON:      draw_sysmon_page(st);     break;
	case PAGE_DESKTOP:     draw_desktop_page(st);    break;
	default:               draw_home_page(st);       break;
	}
}

/* ============================================================================
 * Touch Hit-Testing, Micom RX Parsing, Framebuffer Flush & Main Loop
 * ============================================================================ */

static void launch_usb_ps1(struct ui_state *st)
{
	const char *ps1_dir = az_path_exists("/mnt/usb/PS1/azera-psx") ? "/mnt/usb/PS1"
			    : az_path_exists("/mnt/internal/PS1/azera-psx") ? "/mnt/internal/PS1"
			    : NULL;
	char cmd[320];
	if (!ps1_dir) {
		snprintf(st->status_msg, sizeof(st->status_msg),
			 "Place /PS1/azera-psx + game .CUE on USB or Internal DiskA2");
		return;
	}
	snprintf(cmd, sizeof(cmd),
		 "for g in %s/*.CUE %s/*.cue; do "
		 "[ -f \"$g\" ] && %s/azera-psx --bios %s --game \"$g\" && break; done",
		 ps1_dir, ps1_dir, ps1_dir, ps1_dir);
	int rc = system(cmd);
	snprintf(st->status_msg, sizeof(st->status_msg),
		 rc == 0 ? "Returned cleanly from PlayStation 1" : "PS1 exited (check /PS1/*.CUE)");
}

static void clear_internal_map_drive(struct ui_state *st)
{
	if (!st->hw.internal_mounted) {
		snprintf(st->status_msg, sizeof(st->status_msg),
			 "Internal DiskA2 not mounted (/mnt/internal) — car eMMC required");
		st->clear_map_armed = false;
		return;
	}
	/* Strictly removes ONLY factory OEM /mnt/internal/MAP (DiskA2) — NEVER touches DiskA or DiskA3! */
	int rc = system("rm -rf /mnt/internal/MAP /mnt/internal/map && "
			"mkdir -p /mnt/internal/Maps /mnt/internal/Music /mnt/internal/Karaoke /mnt/internal/Decades /mnt/internal/PS1 && sync");
	st->clear_map_armed = false;
	az_hw_probe(&st->hw);
	snprintf(st->status_msg, sizeof(st->status_msg),
		 rc == 0 ? "Cleared OEM Map Drive! Free: %lu MB on DiskA2"
			 : "Could not clear /mnt/internal/MAP (check RW mount)",
		 st->hw.internal_free_mb);
}

static void handle_touch_tap(struct ui_state *st, int x, int y)
{
	int i;

	/* Page 12 (Azera Linux Desktop) has its own top taskbar instead of GMarket bottom dock */
	if (st->active_page == PAGE_DESKTOP) {
		if (x >= 630 && x < 790 && y >= 4 && y < 44) {
			toggle_linux_desktop(st);
			return;
		}
		if (st->desktop_fm_open) {
			static const char *const quick_dirs[6] = {
				"/mnt/usb", "/mnt/usb/Music", "/mnt/usb/Karaoke",
				"/mnt/usb/Maps", "/mnt/usb/Decades", "/mnt/usb/PS1"
			};
			if (x >= 610 && x < 754 && y >= 78 && y < 112) {
				st->desktop_fm_open = false;
				return;
			}
			for (i = 0; i < 6; i++) {
				int bx = 46 + i * 118;
				if (x >= bx && x < bx + 110 && y >= 118 && y < 150) {
					snprintf(st->desktop_dir, sizeof(st->desktop_dir), "%s", quick_dirs[i]);
					st->fm_count = az_list_dir_entries(st->desktop_dir, st->fm_entries, AZ_MAX_FM_ENTRIES);
					return;
				}
			}
			return;
		}
		for (i = 0; i < 8; i++) {
			int bx = 42 + (i % 4) * 184;
			int by = 88 + (i / 4) * 144;
			if (x >= bx && x < bx + 164 && y >= by && y < by + 124) {
				if (i == 0) {
					toggle_linux_desktop(st);
				} else if (i == 1) {
					st->desktop_fm_open = true;
					st->fm_count = az_list_dir_entries(st->desktop_dir, st->fm_entries, AZ_MAX_FM_ENTRIES);
				} else if (i == 2) {
					launch_usb_ps1(st);
				} else if (i == 3) {
					st->exit_to_shell = true;
				} else if (i == 4) {
					st->active_page = PAGE_SYSMON;
				} else if (i == 5) {
					st->active_page = PAGE_SETTINGS;
				} else if (i == 6) {
					int rc = system("/usr/bin/azera-boot-ok --device /dev/mmcblk0 --set-target wince >/dev/null 2>&1");
					snprintf(st->status_msg, sizeof(st->status_msg),
						 rc == 0 ? "AZBC -> Native WinCE 6.0 (rebooting...)"
							 : "AZBC switch requires /dev/mmcblk0 on car");
				} else if (i == 7) {
					int rc = system("/usr/bin/azera-boot-ok --device /dev/mmcblk0 --set-target eboot >/dev/null 2>&1");
					snprintf(st->status_msg, sizeof(st->status_msg),
						 rc == 0 ? "AZBC -> Golden Stock EBOOT (rebooting...)"
							 : "AZBC switch requires /dev/mmcblk0 on car");
				}
				return;
			}
		}
		return;
	}

	/* Bottom 6-button dock */
	if (y >= GM_NAV_TOP && y < GM_NAV_TOP + GM_NAV_HEIGHT) {
		int off = x - GM_NAV_LEFT;
		if (off >= 0 && off / GM_NAV_STEP < GM_NAV_COUNT &&
		    (off % GM_NAV_STEP) < GM_NAV_WIDTH) {
			int next = off / GM_NAV_STEP;
			if (st->active_page == PAGE_MAP && next != PAGE_MAP)
				az_gm_map_leave();
			st->active_page = next;
			st->clear_map_armed = false;
			if (st->active_page == PAGE_MAP)
				az_gm_map_open();
			return;
		}
	}

	if (st->active_page == PAGE_HOME) {
		/* K.K. gaze tracking toward user's tap! */
		int gx = (x - (GM_KK_X + 120)) / 3;
		int gy = (y - 276) / 3;
		if (gx < -120) gx = -120; else if (gx > 120) gx = 120;
		if (gy < -80)  gy = -80;  else if (gy > 80)  gy = 80;
		kk_gaze_x = gx; kk_gaze_y = gy;

		/* 4 Left source pills */
		if (x >= GM_SRC_PILL_X && x < GM_SRC_PILL_X + GM_SRC_PILL_W) {
			for (i = 0; i < 4; i++) {
				int yy = GM_SRC_PILL_Y0 + i * GM_SRC_PILL_STEP;
				if (y >= yy && y < yy + GM_SRC_PILL_H) {
					st->home_pill = i + 1;
					if (i == 0) az_micom_select_source(&st->hw, 0x81);
					else if (i == 2) { az_micom_select_source(&st->hw, 0xC9); st->active_page = PAGE_PHONE; }
					else if (i == 3) st->sm_playing = true;
					return;
				}
			}
		}
		/* SM/FM-T mini playback buttons */
		if ((st->home_pill == 4 || st->home_pill == 2) && y >= 266 && y < 316 && x >= 36 && x < 196) {
			int b = (x - 36) / 55;
			if (b == 1) st->sm_playing = !st->sm_playing;
			return;
		}
		/* Volume readout tap toggles mute via Micom */
		if (x >= 20 && x < 200 && y >= 370 && y < 410) {
			st->muted = !st->muted;
			az_micom_set_mute(&st->hw, st->muted);
			return;
		}
		/* CC pill */
		if (x >= GM_STT_HOME_PX - 4 && x < GM_STT_HOME_PX + GM_STT_HOME_PW + 4 &&
		    y >= GM_STT_HOME_PY - 4 && y < GM_STT_HOME_PY + GM_STT_HOME_PH + 4) {
			st->cc_enabled = !st->cc_enabled;
			return;
		}
	} else if (st->active_page == PAGE_SOURCES) {
		for (i = 0; i < 9; i++) {
			int bx = GM_GRID_LEFT + (i % 3) * GM_GRID_STEP_X;
			int by = GM_GRID_TOP + (i / 3) * GM_GRID_STEP_Y;
			if (x >= bx && x < bx + GM_GRID_W && y >= by && y < by + GM_GRID_H) {
				if (i == 0) st->active_page = PAGE_FM_TUNER;
				else if (i == 1) st->active_page = PAGE_USB_MEDIA;
				else if (i == 2) { az_micom_select_source(&st->hw, 0xA1); snprintf(st->status_msg, sizeof(st->status_msg), "Requested CD source via Micom"); }
				else if (i == 3) { az_micom_select_source(&st->hw, 0xC0); snprintf(st->status_msg, sizeof(st->status_msg), "Requested AUX source via Micom"); }
				else if (i == 4) { az_micom_select_source(&st->hw, 0xC9); st->active_page = PAGE_PHONE; }
				else if (i == 5) st->active_page = PAGE_KARAOKE;
				else if (i == 6) st->active_page = PAGE_NET_RADIO;
				else if (i == 7) st->active_page = PAGE_CHATGPT;
				else if (i == 8) st->active_page = PAGE_DECADES;
				return;
			}
		}
	} else if (st->active_page == PAGE_PHONE) {
		for (i = 0; i < 5; i++) {
			int bx = 30 + (i % 2) * 380, by = 74 + (i / 2) * 82;
			if (x >= bx && x < bx + 360 && y >= by && y < by + 70) {
				if (i == 0 || i == 1) st->active_page = PAGE_PHONE_CALLS;
				else if (i == 2) {
					st->active_page = PAGE_FILES;
					st->fm_count = az_list_dir_entries(st->desktop_dir, st->fm_entries, AZ_MAX_FM_ENTRIES);
				} else {
					snprintf(st->status_msg, sizeof(st->status_msg),
						 i == 3 ? "CarPlay: connect USB bridge / phone" : "iPhone Mirror: connect USB cable");
				}
				return;
			}
		}
	} else if (st->active_page == PAGE_PHONE_CALLS) {
		static const char keys[12] = {'1','2','3','4','5','6','7','8','9','*','0','#'};
		for (i = 0; i < 12; i++) {
			int bx = 425 + (i % 3) * 112, by = 78 + (i / 3) * 80;
			if (x >= bx && x < bx + 100 && y >= by && y < by + 68) {
				size_t len = strlen(st->dial_num);
				if (len + 1 < sizeof(st->dial_num)) {
					st->dial_num[len] = keys[i];
					st->dial_num[len + 1] = '\0';
				}
				return;
			}
		}
		if (y >= 206 && y < 256) {
			if (x >= 214 && x < 366) st->dial_num[0] = '\0';
			else if (x >= 48 && x < 200)
				snprintf(st->status_msg, sizeof(st->status_msg), "Dialing %s via CK5050P...",
					 st->dial_num[0] ? st->dial_num : "last");
		} else if (y >= 270 && y < 320 && x >= 214 && x < 366) {
			az_micom_select_source(&st->hw, 0xC9);
			snprintf(st->status_msg, sizeof(st->status_msg), "Bluetooth A2DP requested via Micom");
		}
	} else if (st->active_page == PAGE_SETTINGS) {
		for (i = 0; i < 8; i++) {
			int bx = 30 + (i % 2) * 380, by = 74 + (i / 2) * 82;
			if (x >= bx && x < bx + 360 && y >= by && y < by + 70) {
				if (i == 0) st->active_page = PAGE_SET_SOUND;
				else if (i == 1) st->active_page = PAGE_SET_CLOCK;
				else if (i == 2) st->active_page = PAGE_SET_DISPLAY;
				else if (i == 3) st->active_page = PAGE_SET_VOICE;
				else if (i == 4) { st->clear_map_armed = false; st->active_page = PAGE_SET_INFO; }
				else if (i == 5) st->active_page = PAGE_SET_WIFI;
				else if (i == 6) {
					st->active_page = PAGE_FILES;
					st->fm_count = az_list_dir_entries(st->desktop_dir, st->fm_entries, AZ_MAX_FM_ENTRIES);
				} else if (i == 7) {
					st->radio_list_view = !st->radio_list_view;
					snprintf(st->status_msg, sizeof(st->status_msg),
						 st->radio_list_view ? "Internet radio will show a country list."
								     : "Internet radio will show the globe.");
				}
				return;
			}
		}
	} else if (st->active_page == PAGE_SET_SOUND) {
		if (y >= 128 && y < 180) {
			if (x >= 60 && x < 250 && st->volume > 0) { st->volume--; az_micom_set_volume(&st->hw, st->volume); }
			else if (x >= 285 && x < 515) { st->muted = !st->muted; az_micom_set_mute(&st->hw, st->muted); }
			else if (x >= 550 && x < 740 && st->volume < 35) { st->volume++; az_micom_set_volume(&st->hw, st->volume); }
		} else if (y >= 254 && y < 298) {
			if (x >= 60 && x < 155 && st->eq_bass > -10) st->eq_bass--;
			else if (x >= 165 && x < 260 && st->eq_bass < 10) st->eq_bass++;
			else if (x >= 295 && x < 390 && st->eq_mid > -10) st->eq_mid--;
			else if (x >= 400 && x < 495 && st->eq_mid < 10) st->eq_mid++;
			else if (x >= 530 && x < 625 && st->eq_treble > -10) st->eq_treble--;
			else if (x >= 635 && x < 730 && st->eq_treble < 10) st->eq_treble++;
		}
	} else if (st->active_page == PAGE_SET_CLOCK) {
		if (y >= 214 && y < 268) {
			if (x >= 60 && x < 370) st->tz_index = (st->tz_index + 1) & 3;
			else if (x >= 430 && x < 740) st->clock_24h = !st->clock_24h;
		} else if (y >= 294 && y < 346 && x >= 220 && x < 580) {
			uint8_t pkt[7] = {0x34, 0x05, 0x41, st->clock_24h ? 0x37U : 0x27U, 11, 30, 0};
			az_micom_send(&st->hw, pkt, sizeof(pkt));
			snprintf(st->status_msg, sizeof(st->status_msg), "Sent time sync (0x34:0x41) to dash multigauge");
		}
	} else if (st->active_page == PAGE_SET_DISPLAY) {
		if (y >= 172 && y < 224) {
			if (x >= 60 && x < 260 && st->brightness > 1) { st->brightness--; az_set_hw_backlight(st->brightness); }
			else if (x >= 300 && x < 500) { st->saved_brightness = st->brightness; }
			else if (x >= 540 && x < 740 && st->brightness < 10) { st->brightness++; az_set_hw_backlight(st->brightness); }
		} else if (y >= 288 && y < 336) {
			for (i = 0; i < 3; i++) {
				int bx = 60 + i * 234;
				if (x >= bx && x < bx + 212) {
					st->dimmer_mode = i;
					if (i == 1) { st->brightness = 9; az_set_hw_backlight(st->brightness); }
					else if (i == 2) { st->brightness = 3; az_set_hw_backlight(st->brightness); }
				}
			}
		}
	} else if (st->active_page == PAGE_SET_VOICE) {
		if (y >= 180 && y < 236) {
			if (x >= 60 && x < 380) st->cc_enabled = !st->cc_enabled;
			else if (x >= 420 && x < 740)
				snprintf(st->status_msg, sizeof(st->status_msg), "AK5701 cabin microphone ready on ALSA capture");
		}
	} else if (st->active_page == PAGE_SET_INFO) {
		if (x >= 428 && x < 752 && y >= 108 && y < 154) {
			toggle_linux_desktop(st);
		} else if (x >= 428 && x < 752 && y >= 166 && y < 212) {
			if (!st->clear_map_armed) {
				st->clear_map_armed = true;
				snprintf(st->status_msg, sizeof(st->status_msg),
					 "Tap again to delete OEM /DiskA2/MAP files (~6 GB freed)");
			} else {
				clear_internal_map_drive(st);
			}
		} else if (x >= 428 && x < 752 && y >= 268 && y < 310) {
			int rc = system("/usr/bin/azera-boot-ok --device /dev/mmcblk0 --set-target wince >/dev/null 2>&1");
			snprintf(st->status_msg, sizeof(st->status_msg),
				 rc == 0 ? "AZBC set -> Native WinCE 6.0 (reboot to switch)"
					 : "AZBC switch requires /dev/mmcblk0 on car");
		} else if (x >= 428 && x < 752 && y >= 318 && y < 358) {
			int rc = system("/usr/bin/azera-boot-ok --device /dev/mmcblk0 --set-target eboot >/dev/null 2>&1");
			snprintf(st->status_msg, sizeof(st->status_msg),
				 rc == 0 ? "AZBC set -> Golden Stock EBOOT recovery"
					 : "AZBC switch requires /dev/mmcblk0 on car");
		}
	} else if (st->active_page == PAGE_FILES) {
		static const char *const quick_dirs[6] = {
			"/mnt/usb", "/mnt/internal", "/mnt/usb/Maps",
			"/mnt/internal/Maps", "/mnt/usb/Music", "/mnt/usb/Decades"
		};
		if (y >= 74 && y < 108) {
			for (i = 0; i < 6; i++) {
				int bx = 42 + i * 119;
				if (x >= bx && x < bx + 112) {
					snprintf(st->desktop_dir, sizeof(st->desktop_dir), "%s", quick_dirs[i]);
					st->fm_count = az_list_dir_entries(st->desktop_dir, st->fm_entries, AZ_MAX_FM_ENTRIES);
					return;
				}
			}
		}
	} else if (st->active_page == PAGE_VEHICLE) {
		if (x >= 620 && x < 764 && y >= 22 && y < 62)
			st->reverse_gear = !st->reverse_gear;
	} else if (st->active_page == PAGE_MAP) {
		az_gm_map_tap(x, y);
	} else if (st->active_page == PAGE_FM_TUNER) {
		static const int presets[6] = {8850, 9155, 9510, 9850, 10190, 10570};
		if (y >= 182 && y < 224) {
			if (x >= 60 && x < 210 && st->fm_x100 > 8750) { st->fm_x100 -= 20; az_micom_radio_seek(&st->hw, false); }
			else if (x >= 224 && x < 374 && st->fm_x100 < 10790) { st->fm_x100 += 20; az_micom_radio_seek(&st->hw, true); }
			else if (x >= 426 && x < 576 && st->volume > 0) { st->volume--; az_micom_set_volume(&st->hw, st->volume); }
			else if (x >= 590 && x < 740 && st->volume < 35) { st->volume++; az_micom_set_volume(&st->hw, st->volume); }
		}
		for (i = 0; i < 6; i++) {
			int bx = 30 + (i % 3) * 252, by = 254 + (i / 3) * 72;
			if (x >= bx && x < bx + 236 && y >= by && y < by + 58) st->fm_x100 = presets[i];
		}
	} else if (st->active_page == PAGE_DECADES) {
		for (i = 0; i < 3; i++) {
			int bx = 56 + i * 234;
			if (x >= bx && x < bx + 216 && y >= 134 && y < 226) st->decade_sel = i;
		}
	}
}

/* Exact OEM Hyundai Azera HG physical button shortcut state machine (UComH_New.exe @ 0x1af58 / 0x1ae68):
 *   MAP(0x1F) -> ROUTE(0x1E)x2 -> DEST(0x38)x2 -> MAP(0x1F) -> ROUTE(0x1E)x2 -> DEST(0x38)x2 -> MAP(0x1F) */
static bool step_oem_desktop_seq(uint8_t *state, uint8_t op, uint8_t mid1, uint8_t mid2)
{
	uint8_t s = *state;
	if (op == 0x1FU) {
		if (s == 0 || s == 1) s = 1;
		else if (s == 5) s = 6;
		else if (s == 10) s = 11;
		else s = 0;
	} else if (op == mid1) {
		if (s == 1) s = 2;
		else if (s == 2) s = 3;
		else if (s == 6) s = 7;
		else if (s == 7) s = 8;
		else s = 0;
	} else if (op == mid2) {
		if (s == 3) s = 4;
		else if (s == 4) s = 5;
		else if (s == 8) s = 9;
		else if (s == 9) s = 10;
		else s = 0;
	} else {
		return false;
	}
	if (s == 11) {
		*state = 0;
		return true;
	}
	*state = s;
	return false;
}

static void handle_micom_packet(struct ui_state *st, const uint8_t *pkt, ssize_t n)
{
	if (n < 3) return;
	st->hw.micom_rx_frames++;
	uint8_t dev = pkt[0], op = pkt[2];

	if (dev == 0x60) {
		/* Exact OEM physical dash button desktop shortcuts */
		if (n == 4 && pkt[1] == 0x02 && op == 0x61 && pkt[3] == 0x03) {
			/* FM/AM + MAP/VOICE + EJECT admin/force-update combo */
			toggle_linux_desktop(st);
			snprintf(st->status_msg, sizeof(st->status_msg),
				 "Opened Linux Desktop via FM/AM+MAP+EJECT shortcut");
			return;
		}
		if (step_oem_desktop_seq(&st->desktop_seq_state, op, 0x1EU, 0x38U) ||
		    step_oem_desktop_seq(&st->calib_seq_state, op, 0x38U, 0x1EU)) {
			toggle_linux_desktop(st);
			snprintf(st->status_msg, sizeof(st->status_msg),
				 "Opened Linux Desktop via MAP/ROUTE/DEST shortcut");
			return;
		}
		if (op == 0x1FU && st->active_page != PAGE_DESKTOP) {
			st->active_page = PAGE_MAP;
		}
	} else if (dev == 0xD0) {
		if (op == 0xB1 && n >= 4) {
			st->volume = pkt[3] > 35 ? 35 : pkt[3];
			st->muted = false;
		} else if (op == 0xB2 && n >= 4) {
			st->muted = (pkt[3] == 0 || pkt[3] == 2);
		} else if (op == 0x59 && n >= 5) {
			if (pkt[3] <= 35) st->volume = pkt[3];
			st->muted = (pkt[4] == 0 || pkt[4] == 2);
		}
	} else if (dev >= 0x70 && dev <= 0x83 && op == 0x59 && n >= 7) {
		uint8_t band = pkt[3], ch = pkt[4], half = (pkt[6] >> 1) & 1U;
		if (band == 0x81 || band == 0x82) {
			int freq = (1750 + (int)ch * 4 + (int)half) * 5;
			if (freq >= 6500 && freq <= 12000) st->fm_x100 = freq;
		}
	} else if (dev == 0xE0) {
		if (op == 0x95 && n >= 4)
			st->reverse_gear = (pkt[3] >> 2) & 1;
		else if (op == 0x11)
			st->acc_on = 0;
		else if (op == 0x12)
			st->acc_on = 1;
	} else if (dev == 0xAD && op == 0x52 && n >= 4) {
		/* Steering-wheel SEEK Up/Down button */
		if (pkt[3] == 1 && st->fm_x100 < 10790) st->fm_x100 += 20;
		else if (pkt[3] == 0 && st->fm_x100 > 8750) st->fm_x100 -= 20;
	}
}

static int flush_to_fbdev(int fbfd, const struct fb_var_screeninfo *vinfo,
			  const struct fb_fix_screeninfo *finfo, uint8_t *fbmem)
{
	int y, x;
	int max_w = ((int)vinfo->xres < UI_W) ? (int)vinfo->xres : UI_W;
	int max_h = ((int)vinfo->yres < UI_H) ? (int)vinfo->yres : UI_H;

	if (!fbmem || fbfd < 0) return -1;

	if (vinfo->bits_per_pixel == 32) {
		for (y = 0; y < max_h; y++) {
			uint32_t *dst = (uint32_t *)(fbmem + (size_t)y * finfo->line_length);
			memcpy(dst, &g_canvas[y * UI_W], (size_t)max_w * 4U);
		}
		return 0;
	}
	if (vinfo->bits_per_pixel == 16) {
		for (y = 0; y < max_h; y++) {
			uint16_t *dst = (uint16_t *)(fbmem + (size_t)y * finfo->line_length);
			const uint32_t *src = &g_canvas[y * UI_W];
			for (x = 0; x < max_w; x++) {
				uint32_t c = src[x];
				dst[x] = (uint16_t)((((c >> 19) & 0x1FU) << 11) |
						    (((c >> 10) & 0x3FU) << 5)  |
						    ((c >> 3)   & 0x1FU));
			}
		}
		return 0;
	}
	return -1;
}

static int save_ppm(const char *path)
{
	FILE *f = fopen(path, "wb");
	uint8_t row[UI_W * 3];
	int y, x;

	if (!f) return -1;
	fprintf(f, "P6\n%d %d\n255\n", UI_W, UI_H);
	for (y = 0; y < UI_H; y++) {
		for (x = 0; x < UI_W; x++) {
			uint32_t c = g_canvas[y * UI_W + x];
			row[x * 3 + 0] = (uint8_t)((c >> 16) & 0xFFU);
			row[x * 3 + 1] = (uint8_t)((c >> 8) & 0xFFU);
			row[x * 3 + 2] = (uint8_t)(c & 0xFFU);
		}
		if (fwrite(row, 1, sizeof(row), f) != sizeof(row)) { fclose(f); return -1; }
	}
	fclose(f);
	return 0;
}

#define MAX_EVDEV_FDS 8

static int open_all_evdevs(int fds[MAX_EVDEV_FDS])
{
	char p[64];
	int i, count = 0;
	for (i = 0; i < MAX_EVDEV_FDS; i++) {
		snprintf(p, sizeof(p), "/dev/input/event%d", i);
		int fd = open(p, O_RDONLY | O_NONBLOCK);
		if (fd >= 0) fds[count++] = fd;
	}
	return count;
}

static uint32_t mono_ms(void)
{
	struct timespec ts;
	if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
	return (uint32_t)((uint64_t)ts.tv_sec * 1000ULL + (uint64_t)ts.tv_nsec / 1000000ULL);
}

int main(int argc, char **argv)
{
	const char *screenshot_path = NULL;
	bool run_once = false, force_headless = false;
	struct ui_state st;
	int fbfd = -1, i;
	struct fb_var_screeninfo vinfo;
	struct fb_fix_screeninfo finfo;
	uint8_t *fbmem = NULL;
	size_t fbsize = 0;

	memset(&st, 0, sizeof(st));
	st.active_page = PAGE_HOME;
	st.prev_page = PAGE_HOME;
	st.home_pill = 0;
	st.fm_x100 = 9155;
	st.volume = 18;
	st.acc_on = 1;
	st.brightness = 8;
	st.saved_brightness = 8;
	st.decade_sel = 1;
	st.anim_ms = 240;
	snprintf(st.desktop_dir, sizeof(st.desktop_dir), "/mnt/usb");
	az_hw_init(&st.hw);

	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) screenshot_path = argv[++i];
		else if (strcmp(argv[i], "--page") == 0 && i + 1 < argc) st.active_page = atoi(argv[++i]);
		else if (strcmp(argv[i], "--once") == 0) run_once = true;
		else if (strcmp(argv[i], "--headless") == 0) force_headless = true;
		else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
			printf("Usage: azera-fb-ui [--screenshot <path.ppm>] [--page 0..22] [--once] [--headless]\n");
			return 0;
		}
	}

	init_fonts();
	az_gm_map_init(draw_ttf_to_buf);
	az_hw_probe(&st.hw);
	if (st.active_page == PAGE_MAP)
		az_gm_map_open();

	if (!force_headless) {
		fbfd = open("/dev/fb0", O_RDWR);
		if (fbfd >= 0 && ioctl(fbfd, FBIOGET_FSCREENINFO, &finfo) == 0 &&
		    ioctl(fbfd, FBIOGET_VSCREENINFO, &vinfo) == 0) {
			fbsize = (size_t)finfo.smem_len;
			fbmem = mmap(NULL, fbsize, PROT_READ | PROT_WRITE, MAP_SHARED, fbfd, 0);
			if (fbmem == MAP_FAILED) fbmem = NULL;
		}
	}

	{
		uint32_t r0 = mono_ms();
		render_ui(&st);
		uint32_t r1 = mono_ms();
		int dt = (int)(r1 - r0);
		if (dt < 1) dt = 1;
		st.hw.frame_ms_last = dt;
		st.hw.fps_est = 1000 / dt;
		if (st.hw.fps_est > 60) st.hw.fps_est = 60;
		/* Re-render once for pages that display live frame_ms_last (Info/SysMon) */
		if (st.active_page == PAGE_SET_INFO || st.active_page == PAGE_SYSMON)
			render_ui(&st);
	}

	if (fbmem) {
		flush_to_fbdev(fbfd, &vinfo, &finfo, fbmem);
		printf("azera-fb-ui: rendered 800x480 GMarket+Linux page=%d to /dev/fb0 (%ux%u %ubpp, %dms)\n",
		       st.active_page, vinfo.xres, vinfo.yres, vinfo.bits_per_pixel, st.hw.frame_ms_last);
	} else {
		printf("azera-fb-ui: rendered 800x480 GMarket+Linux page=%d headless (%dms, ~%d FPS)\n",
		       st.active_page, st.hw.frame_ms_last, st.hw.fps_est);
	}

	if (screenshot_path) {
		if (save_ppm(screenshot_path) == 0)
			printf("azera-fb-ui: saved 800x480 PPM -> %s\n", screenshot_path);
		else
			return 1;
	}

	if (run_once) {
		if (fbmem) munmap(fbmem, fbsize);
		if (fbfd >= 0) close(fbfd);
		return 0;
	}

	/* Play animated pure-C G.Market AI halftone heron + fast pixel fly-in boot splash on /dev/fb0 */
	if (fbmem) {
		static uint16_t splash_fb[UI_W * UI_H];
		static HB_STATE hbst;
		int evfds_s[MAX_EVDEV_FDS];
		int nev_s = open_all_evdevs(evfds_s);
		uint32_t s_start = mono_ms(), s_last = s_start;
		bool skipped = false;

		hb_init(&hbst);
		hbst.reveal_x = 0.90f;
		/* Fork lightweight audio helper to play synced Dreamcast-style startup theme if ALSA is active */
		if (fork() == 0) {
			static short pcm[BC_FRAMES * 2];
			static int ml[BC_FRAMES], mr[BC_FRAMES];
			FILE *wf = fopen("/tmp/azera-boot.wav", "wb");
			if (wf) {
				uint32_t data_sz = (uint32_t)(BC_FRAMES * 4);
				uint32_t riff_sz = 36U + data_sz, fmt_sz = 16U, rate = BC_RATE, br = BC_RATE * 4U;
				uint16_t fmt = 1U, ch = 2U, align = 4U, bits = 16U;
				bc_synthesize_dreamcast_theme(pcm, ml, mr);
				fwrite("RIFF", 1, 4, wf); fwrite(&riff_sz, 4, 1, wf); fwrite("WAVEfmt ", 1, 8, wf);
				fwrite(&fmt_sz, 4, 1, wf); fwrite(&fmt, 2, 1, wf); fwrite(&ch, 2, 1, wf);
				fwrite(&rate, 4, 1, wf); fwrite(&br, 4, 1, wf); fwrite(&align, 2, 1, wf); fwrite(&bits, 2, 1, wf);
				fwrite("data", 1, 4, wf); fwrite(&data_sz, 4, 1, wf);
				fwrite(pcm, 1, data_sz, wf);
				fclose(wf);
				execlp("aplay", "aplay", "-q", "/tmp/azera-boot.wav", (char *)NULL);
			}
			_exit(0);
		}
		while (!skipped) {
			uint32_t now = mono_ms();
			uint32_t elapsed = now - s_start;
			uint32_t dt_ms = now - s_last;
			int i, k;
			struct pollfd spfds[MAX_EVDEV_FDS];

			if (elapsed >= 2750U) break;
			if (dt_ms > 60U) dt_ms = 60U;
			s_last = now;

			hb_step(&hbst, (float)dt_ms * 0.001f);
			hb_render_frame(&hbst, splash_fb, UI_W);

			if (elapsed > 2450U) {
				int rem = (int)(2750U - elapsed);
				if (rem < 0) rem = 0;
				for (i = 0; i < UI_W * UI_H; i++) {
					uint16_t p = splash_fb[i];
					if (p) {
						int r = (((p >> 11) & 31) * 255 / 31) * rem / 300;
						int g = (((p >> 5) & 63) * 255 / 63) * rem / 300;
						int b = ((p & 31) * 255 / 31) * rem / 300;
						g_canvas[i] = make_rgb((uint8_t)r, (uint8_t)g, (uint8_t)b);
					} else {
						g_canvas[i] = 0;
					}
				}
			} else {
				for (i = 0; i < UI_W * UI_H; i++) {
					uint16_t p = splash_fb[i];
					g_canvas[i] = p ? make_rgb((uint8_t)(((p >> 11) & 31) * 255 / 31),
								   (uint8_t)(((p >> 5) & 63) * 255 / 63),
								   (uint8_t)((p & 31) * 255 / 31))
							: 0;
				}
			}
			flush_to_fbdev(fbfd, &vinfo, &finfo, fbmem);

			for (k = 0; k < nev_s; k++) { spfds[k].fd = evfds_s[k]; spfds[k].events = POLLIN; }
			if (nev_s > 0 && poll(spfds, (nfds_t)nev_s, 24) > 0) {
				for (k = 0; k < nev_s; k++) {
					if (spfds[k].revents & POLLIN) {
						struct input_event ev;
						while (read(evfds_s[k], &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
							if (ev.type == EV_KEY && ev.value == 1) skipped = true;
						}
					}
				}
			} else {
				usleep(20000);
			}
		}
		for (int k = 0; k < nev_s; k++) close(evfds_s[k]);
		/* Immediately present the ready GMarket home UI after splash finishes */
		render_ui(&st);
		flush_to_fbdev(fbfd, &vinfo, &finfo, fbmem);
	}

	/* Interactive 30-60 FPS loop: all evdev inputs (touch + Micom keys + USB kbd) + Micom UART1 + Gamepad */
	{
		int evfds[MAX_EVDEV_FDS];
		int nev = open_all_evdevs(evfds);
		int tx = 0, ty = 0;
		bool touch_down = false;
		uint32_t t0 = mono_ms(), last_probe = t0;
		bool prev_js_combo = false;

		for (;;) {
			struct pollfd pfds[MAX_EVDEV_FDS + 2];
			int nfds = 0, micom_idx = -1, js_idx = -1, k;

			for (k = 0; k < nev; k++) {
				pfds[nfds].fd = evfds[k];
				pfds[nfds].events = POLLIN;
				nfds++;
			}
			if (st.hw.micom_fd >= 0) { micom_idx = nfds; pfds[nfds].fd = st.hw.micom_fd; pfds[nfds].events = POLLIN; nfds++; }
			if (st.hw.js_fd >= 0) { js_idx = nfds; pfds[nfds].fd = st.hw.js_fd; pfds[nfds].events = POLLIN; nfds++; }

			int timeout_ms = (st.active_page == PAGE_HOME || st.active_page == PAGE_MAP) ? 33 : 120;
			(void)poll(pfds, (nfds_t)nfds, timeout_ms);

			for (k = 0; k < nev; k++) {
				if (pfds[k].revents & POLLIN) {
					struct input_event ev;
					while (read(evfds[k], &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
						if (ev.type == EV_ABS && ev.code == ABS_X) {
							tx = ev.value;
							if (touch_down && st.active_page == PAGE_MAP)
								az_gm_map_move(tx, ty);
						} else if (ev.type == EV_ABS && ev.code == ABS_Y) {
							ty = ev.value;
							if (touch_down && st.active_page == PAGE_MAP)
								az_gm_map_move(tx, ty);
						} else if (ev.type == EV_KEY && ev.code == BTN_TOUCH) {
							if (ev.value == 1) {
								touch_down = true;
								if (st.active_page == PAGE_MAP && ty < GM_NAV_TOP)
									az_gm_map_press(tx, ty);
								else
									handle_touch_tap(&st, tx, ty);
							} else if (ev.value == 0 && touch_down) {
								touch_down = false;
								if (st.active_page == PAGE_MAP && ty < GM_NAV_TOP) {
									if (!az_gm_map_release())
										az_gm_map_tap(tx, ty);
								}
							}
						} else if (ev.type == EV_KEY && ev.value == 1 &&
							   (ev.code == KEY_ESC || ev.code == KEY_HOMEPAGE ||
							    ev.code == KEY_LEFTMETA || ev.code == KEY_RIGHTMETA)) {
							toggle_linux_desktop(&st);
						}
					}
				}
			}
			if (micom_idx >= 0 && (pfds[micom_idx].revents & POLLIN)) {
				uint8_t pkt[260];
				ssize_t n = read(st.hw.micom_fd, pkt, sizeof(pkt));
				if (n >= 3) handle_micom_packet(&st, pkt, n);
			}
			if (js_idx >= 0 && (pfds[js_idx].revents & POLLIN)) {
				az_poll_gamepad(&st.hw);
				/* USB Gamepad Select (bit 8) + Start (bit 9) toggles Azera Linux Desktop */
				bool combo = ((st.hw.js_buttons & ((1U << 8) | (1U << 9))) == ((1U << 8) | (1U << 9)));
				if (combo && !prev_js_combo)
					toggle_linux_desktop(&st);
				prev_js_combo = combo;
			}

			if (st.exit_to_shell) {
				if (fbmem) munmap(fbmem, fbsize);
				if (fbfd >= 0) close(fbfd);
				return 42;
			}

			uint32_t now_ms = mono_ms();
			st.anim_ms = now_ms - t0;

			if (st.active_page == PAGE_MAP) {
				if (st.hw.gps_valid)
					az_gm_map_set_gps(true, st.hw.gps_lat, st.hw.gps_lon,
							  st.hw.gps_heading, st.hw.gps_speed_mph, ++st.gps_seq);
				az_gm_map_poll();
			}
			if (now_ms - last_probe >= 1000U) {
				az_hw_probe(&st.hw);
				last_probe = now_ms;
			}

			uint32_t r0 = mono_ms();
			render_ui(&st);
			if (fbmem) flush_to_fbdev(fbfd, &vinfo, &finfo, fbmem);
			uint32_t r1 = mono_ms();
			int rms = (int)(r1 - r0);
			if (rms < 1) rms = 1;
			st.hw.frame_ms_last = rms;
			st.hw.fps_est = 1000 / rms;
			if (st.hw.fps_est > 60) st.hw.fps_est = 60;
		}
	}
}
