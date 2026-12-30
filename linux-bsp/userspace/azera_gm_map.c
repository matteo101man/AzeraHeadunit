/*
 * azera_gm_map.c - Exact Production WinCE GMarket Map Engine Compiled Natively on Linux
 *
 * Compiles the exact untouched WinCE GMarket map C modules (inflate.c, nav-map.c,
 * nav-theme.c, nav-controls.c, nav-art.c, nav-route.c, nav-surfaces.c, nav-scenery.c,
 * nav-car-motion.c, nav-labels3d.c, nav-road-text.c, nav-turn-icon.c, nav-destination.c,
 * nav-favorites.c, nav-places.c, nav-search.c, nav-aerial.c) over a fast ARMv7 POSIX
 * GDI-to-framebuffer shim reading real Maps from /mnt/usb/Maps/ and /mnt/internal/Maps/.
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#define _GNU_SOURCE
#include <dirent.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "azera_gm_map.h"

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wdouble-promotion"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
#pragma GCC diagnostic ignored "-Wpointer-sign"
#pragma GCC diagnostic ignored "-Wstrict-aliasing"

#define GM_MAP_HOST 1
typedef uint32_t U32;
typedef uint16_t W;
typedef void *H;
#define L(s) ((const W *)u##s)
typedef struct { long x, y; } POINT;
typedef struct { long left, top, right, bottom; } RECT;
typedef struct { H dc, bm, old; } CACHE;
enum { GM_NAV_TOP = 424 };
enum { GM_SFX_NONE, GM_SFX_TICK, GM_SFX_SELECT };

static const W *controller_status;
static az_map_text_fn g_text_cb;
static int host_font_variant;

static void gm_key_target(int x, int y, int w, int h, int enabled)
{
	(void)x; (void)y; (void)w; (void)h; (void)enabled;
}
static void gm_ui_sound(int k) { (void)k; }
static U32 rgb(int r, int g, int b)
{
	return (U32)((r & 255) | ((g & 255) << 8) | ((b & 255) << 16));
}
static W *controller_copy(W *o, const W *s)
{
	while (*s) *o++ = *s++;
	*o = 0;
	return o;
}
static W *controller_number(W *o, int v)
{
	char b[16];
	int i, n = snprintf(b, sizeof(b), "%d", v);
	for (i = 0; i < n; i++) *o++ = (W)(unsigned char)b[i];
	*o = 0;
	return o;
}

/* GPS state fed directly from Linux NMEA (/dev/ttyS4) */
enum {
	GM_GPS_NO_TOOLHELP = 1, GM_GPS_NO_DRFISH, GM_GPS_OPEN_FAILED,
	GM_GPS_WRONG_BUILD, GM_GPS_READ_FAILED, GM_GPS_WAITING, GM_GPS_LIVE
};
static U32 gm_gps_state = GM_GPS_WAITING;
static U32 gm_gps_seq_seen = 0;
static int gm_gps_fix = 0, gm_gps_sats = 0;
static int gm_gps_lat36 = 0, gm_gps_lon36 = 0;
static int gm_gps_speed10 = 0, gm_gps_heading10 = 0;
static void gm_gps_text(W *t) { controller_copy(t, L("GPS: waiting")); }

/* Win32 -> POSIX file path translation (\DiskB\Maps\ -> /mnt/usb/Maps/, \DiskA3\GMarket\Maps\ -> /mnt/internal/Maps/) */
typedef struct {
	U32 attr, time[6], high, low, oid;
	W name[260];
} GM_STORAGE_FIND;

static void w_to_utf8(const W *w, char *out, size_t cap)
{
	size_t i = 0;
	if (!cap) return;
	while (w && w[i] && i + 1 < cap) {
		W ch = w[i];
		out[i] = (ch < 128) ? (char)ch : '?';
		i++;
	}
	out[i] = '\0';
}

static bool translate_ce_path(const W *wpath, char *out, size_t cap)
{
	char raw[320];
	size_t i;

	w_to_utf8(wpath, raw, sizeof(raw));
	for (i = 0; raw[i]; i++) {
		if (raw[i] == '\\') raw[i] = '/';
	}
	if (strncasecmp(raw, "/DiskB/", 7) == 0) {
		snprintf(out, cap, "/mnt/usb/%.280s", raw + 7);
		return true;
	}
	if (strncasecmp(raw, "/DiskA3/GMarket/", 16) == 0) {
		snprintf(out, cap, "/mnt/internal/%.280s", raw + 16);
		return true;
	}
	if (strncasecmp(raw, "/DiskA2/", 8) == 0) {
		snprintf(out, cap, "/mnt/internal/%.280s", raw + 8);
		return true;
	}
	snprintf(out, cap, "%.300s", raw);
	return true;
}

static H FindFirstFileW(const W *pat, GM_STORAGE_FIND *f)
{
	char p[320];
	char *slash, *star;
	DIR *dp;
	struct dirent *de;

	translate_ce_path(pat, p, sizeof(p));
	slash = strrchr(p, '/');
	if (!slash) return (H)(intptr_t)-1;
	*slash = '\0';
	star = slash + 1;
	const char *ext = strrchr(star, '.');

	dp = opendir(p);
	if (!dp) return (H)(intptr_t)-1;
	while ((de = readdir(dp)) != NULL) {
		if (de->d_name[0] == '.') continue;
		if (ext) {
			const char *de_ext = strrchr(de->d_name, '.');
			if (!de_ext || strcasecmp(de_ext, ext) != 0) continue;
		}
		size_t k = 0;
		while (de->d_name[k] && k < 258) {
			f->name[k] = (W)(unsigned char)de->d_name[k];
			k++;
		}
		f->name[k] = 0;
		closedir(dp);
		return (H)(intptr_t)7;
	}
	closedir(dp);
	return (H)(intptr_t)-1;
}

static int FindClose(H h) { (void)h; return 1; }

static H CreateFileW(const W *p, U32 a, U32 s, void *x, U32 d, U32 f, H t)
{
	char path[320];
	FILE *fp;
	(void)a; (void)s; (void)x; (void)d; (void)f; (void)t;
	translate_ce_path(p, path, sizeof(path));
	fp = fopen(path, "rb");
	return fp ? (H)fp : (H)(intptr_t)-1;
}

static int CloseHandle(H h)
{
	if (h && h != (H)(intptr_t)-1) fclose((FILE *)h);
	return 1;
}

static U32 SetFilePointer(H h, int off, int *hi, U32 m)
{
	(void)hi;
	if (!h || h == (H)(intptr_t)-1) return 0xffffffffu;
	return fseek((FILE *)h, (long)off, m == 1 ? SEEK_CUR : m == 2 ? SEEK_END : SEEK_SET)
		? 0xffffffffu : (U32)ftell((FILE *)h);
}

static int ReadFile(H h, void *d, U32 n, U32 *got, void *o)
{
	(void)o;
	if (!h || h == (H)(intptr_t)-1) { if (got) *got = 0; return 0; }
	size_t r = fread(d, 1, n, (FILE *)h);
	if (got) *got = (U32)r;
	return 1;
}

static U32 GetTickCount(void)
{
	struct timespec ts;
	if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 1000;
	return (U32)((uint64_t)ts.tv_sec * 1000ULL + (uint64_t)ts.tv_nsec / 1000000ULL);
}

static void *VirtualAlloc(void *a, U32 n, U32 t, U32 p)
{
	(void)a; (void)t; (void)p;
	return calloc(1, n);
}

static int VirtualFree(void *a, U32 n, U32 t)
{
	(void)n; (void)t;
	free(a);
	return 1;
}

/* Software GDI surface storing Win32 COLORREF (0x00BBGGRR) pixels */
typedef struct {
	int w, h;
	uint32_t *px;
	U32 pen, brush;
	int penw;
} SURF;

static SURF g_screen, g_cache_surf;

typedef struct {
	int kind, w;
	U32 c;
} GDIOBJ;

static H CreatePen(int st, int w, U32 c)
{
	GDIOBJ *o = (GDIOBJ *)malloc(sizeof(GDIOBJ));
	(void)st;
	if (!o) return 0;
	o->kind = 1; o->w = w; o->c = c;
	return (H)o;
}

static H CreateSolidBrush(U32 c)
{
	GDIOBJ *o = (GDIOBJ *)malloc(sizeof(GDIOBJ));
	if (!o) return 0;
	o->kind = 2; o->w = 0; o->c = c;
	return (H)o;
}

static int DeleteObject(H o) { if (o) free(o); return 1; }

static H SelectObject(H dc, H o)
{
	SURF *s = (SURF *)dc;
	GDIOBJ *g = (GDIOBJ *)o;
	if (!s || !g) return 0;
	if (g->kind == 1) { s->pen = g->c; s->penw = g->w; }
	else if (g->kind == 2) { s->brush = g->c; }
	return 0;
}

static inline void put(SURF *s, int x, int y, U32 c)
{
	if ((unsigned)x < (unsigned)s->w && (unsigned)y < (unsigned)s->h)
		s->px[y * s->w + x] = c;
}

static inline void put_px_gdi(SURF *s, int x, int y, U32 c)
{
	put(s, x, y, c);
}

static void dot_gdi(SURF *s, int x, int y, int w, U32 c)
{
	if (w <= 1) {
		put_px_gdi(s, x, y, c);
		return;
	}
	int r = w / 2, r2 = r * r + r, dx, dy;
	for (dy = -r; dy <= r; dy++) {
		int yy = y + dy;
		if ((unsigned)yy >= (unsigned)s->h) continue;
		uint32_t *row = &s->px[yy * s->w];
		for (dx = -r; dx <= r; dx++) {
			if (dx * dx + dy * dy <= r2) {
				int xx = x + dx;
				if ((unsigned)xx < (unsigned)s->w) row[xx] = c;
			}
		}
	}
}

static int Polyline(H dc, const void *vp, int n)
{
	SURF *s = (SURF *)dc;
	const POINT *p = (const POINT *)vp;
	int i;
	for (i = 0; i + 1 < n; i++) {
		long x0 = p[i].x, y0 = p[i].y, x1 = p[i + 1].x, y1 = p[i + 1].y;
		if ((x0 < -40 && x1 < -40) || (y0 < -40 && y1 < -40) ||
		    (x0 > s->w + 40 && x1 > s->w + 40) || (y0 > s->h + 40 && y1 > s->h + 40))
			continue;
		long dx = labs(x1 - x0), dy = -labs(y1 - y0);
		long sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy, k = 0;
		for (; k < 3200; k++) {
			dot_gdi(s, (int)x0, (int)y0, s->penw, s->pen);
			if (x0 == x1 && y0 == y1) break;
			long e2 = 2 * e;
			if (e2 >= dy) { e += dy; x0 += sx; }
			if (e2 <= dx) { e += dx; y0 += sy; }
		}
	}
	return 1;
}

static int Polygon(H dc, const void *vp, int n)
{
	SURF *s = (SURF *)dc;
	const POINT *p = (const POINT *)vp;
	int y, i, ymin = s->h, ymax = -1;

	if (n < 3) return 0;
	for (i = 0; i < n; i++) {
		if (p[i].y < ymin) ymin = (int)p[i].y;
		if (p[i].y > ymax) ymax = (int)p[i].y;
	}
	if (ymin < 0) ymin = 0;
	if (ymax >= s->h) ymax = s->h - 1;

	for (y = ymin; y <= ymax; y++) {
		int xs[512];
		int m = 0, a, b;
		for (i = 0; i < n && m < 510; i++) {
			const POINT *u = &p[i], *v = &p[(i + 1) % n];
			if ((u->y <= y && v->y > y) || (v->y <= y && u->y > y)) {
				long num = (y - u->y) * (v->x - u->x);
				long den = v->y - u->y;
				xs[m++] = (int)(u->x + num / den);
			}
		}
		for (a = 1; a < m; a++) {
			int key = xs[a];
			b = a - 1;
			while (b >= 0 && xs[b] > key) { xs[b + 1] = xs[b]; b--; }
			xs[b + 1] = key;
		}
		uint32_t *row = &s->px[y * s->w];
		for (a = 0; a + 1 < m; a += 2) {
			int x0 = xs[a], x1 = xs[a + 1], x;
			if (x0 < 0) x0 = 0;
			if (x1 >= s->w) x1 = s->w - 1;
			for (x = x0; x <= x1; x++) row[x] = s->brush;
		}
	}
	if (s->penw >= 1 && s->pen != s->brush) {
		POINT q[65];
		int k;
		for (k = 0; k < n && k < 64; k++) q[k] = p[k];
		q[k] = p[0];
		Polyline(dc, q, k + 1);
	}
	return 1;
}

static int FillRect(H dc, const void *r, H br)
{
	SURF *s = (SURF *)dc;
	const RECT *q = (const RECT *)r;
	int x0 = (int)q->left, y0 = (int)q->top, x1 = (int)q->right, y1 = (int)q->bottom, x, y;
	U32 c = ((GDIOBJ *)br)->c;
	if (x0 < 0) x0 = 0;
	if (y0 < 0) y0 = 0;
	if (x1 > s->w) x1 = s->w;
	if (y1 > s->h) y1 = s->h;
	for (y = y0; y < y1; y++) {
		uint32_t *row = &s->px[y * s->w];
		for (x = x0; x < x1; x++) row[x] = c;
	}
	return 1;
}

static int cache_create(CACHE *c, H dc, int w, int h)
{
	(void)dc;
	if (!g_cache_surf.px || g_cache_surf.w != w || g_cache_surf.h != h) {
		free(g_cache_surf.px);
		g_cache_surf.w = w;
		g_cache_surf.h = h;
		g_cache_surf.px = (uint32_t *)calloc((size_t)w * (size_t)h, 4);
	}
	c->dc = (H)&g_cache_surf;
	return g_cache_surf.px != NULL;
}

static int BitBlt(H d, int x, int y, int w, int h, H s, int sx, int sy, U32 rop)
{
	SURF *D = (SURF *)d, *S = (SURF *)s;
	int j;
	(void)rop;
	if (!D || !S || !D->px || !S->px) return 0;
	for (j = 0; j < h; j++) {
		int dy = y + j, vv = sy + j;
		if ((unsigned)dy >= (unsigned)D->h || (unsigned)vv >= (unsigned)S->h) continue;
		int x0 = x < 0 ? -x : 0;
		int x1 = w;
		if (x + x1 > D->w) x1 = D->w - x;
		if (sx + x1 > S->w) x1 = S->w - sx;
		if (sx + x0 < 0) x0 = -sx;
		if (x1 > x0)
			memcpy(&D->px[dy * D->w + x + x0], &S->px[vv * S->w + sx + x0], (size_t)(x1 - x0) * 4);
	}
	return 1;
}

static void shape(H dc, int kind, int x, int y, int w, int h, int r, U32 c, U32 o, int ow)
{
	SURF *s = (SURF *)dc;
	int i, j, rad = r / 2;
	(void)kind;
	if (rad > w / 2) rad = w / 2;
	if (rad > h / 2) rad = h / 2;
	int r2 = rad * rad;
	int ir = rad > ow ? rad - ow : 0;
	int ir2 = ir * ir;

	for (j = 0; j < h; j++) {
		int yy = y + j;
		if ((unsigned)yy >= (unsigned)s->h) continue;
		int dy = j < rad ? rad - j : j >= h - rad ? j - (h - rad - 1) : 0;
		int dy2 = dy * dy;
		uint32_t *row = &s->px[yy * s->w];
		for (i = 0; i < w; i++) {
			int xx = x + i;
			if ((unsigned)xx >= (unsigned)s->w) continue;
			int dx = i < rad ? rad - i : i >= w - rad ? i - (w - rad - 1) : 0;
			int d2 = dx * dx + dy2;
			if (d2 > r2) continue;
			bool border = (i < ow || j < ow || i >= w - ow || j >= h - ow || d2 > ir2);
			row[xx] = border ? o : c;
		}
	}
}

/* Text rendering routed to azera_fb_ui's Hyundai HDB/HDR TrueType engine!
 * Note: GDI surface stores COLORREF (0x00BBGGRR), so pass COLORREF straight through to text_cb! */
static void label(H dc, const W *t, int x, int y, int w, int h, int size, U32 c, int bold)
{
	SURF *s = (SURF *)dc;
	char buf[160];
	if (!s || !s->px || !t || !g_text_cb) return;
	w_to_utf8(t, buf, sizeof(buf));
	if (!buf[0]) return;
	g_text_cb(s->px, s->w, s->h, buf, x, y, w, h, size, c, bold != 0, 0);
}

static U32 host_road_ink, host_road_halo;
static void host_road_text(H dc, const W *t, int cx, int cy, int angle, int size)
{
	SURF *s = (SURF *)dc;
	char buf[96];
	int tw;
	(void)angle;
	if (!s || !s->px || !t || !g_text_cb) return;
	w_to_utf8(t, buf, sizeof(buf));
	if (!buf[0]) return;
	tw = (int)strlen(buf) * (size * 6 / 10) + 12;
	g_text_cb(s->px, s->w, s->h, buf, cx - tw / 2 - 1, cy - size / 2 - 1, tw, size + 6, size, host_road_halo, true, 0);
	g_text_cb(s->px, s->w, s->h, buf, cx - tw / 2 + 1, cy - size / 2 + 1, tw, size + 6, size, host_road_halo, true, 0);
	g_text_cb(s->px, s->w, s->h, buf, cx - tw / 2,     cy - size / 2,     tw, size + 6, size, host_road_ink,  true, 0);
}

/* Include the EXACT production WinCE GMarket Map engine untouched! */
#include "../../usb-sky-menu/source-replacement/ui/inflate.c"
#include "../../usb-sky-menu/source-replacement/ui/nav-map.c"

#pragma GCC diagnostic pop

/* Public Linux bridge API */
void az_gm_map_init(az_map_text_fn text_cb)
{
	g_text_cb = text_cb;
	if (!g_screen.px) {
		g_screen.w = 800;
		g_screen.h = 480;
		g_screen.px = (uint32_t *)calloc(800 * 480, 4);
	}
	/* Default to the same 3D chase view + shaded daylight vector/hybrid style as WinCE GMarket */
	gm_map_3d = 1;
	gm_map_cam = 2;
	gm_map_style = 3;
}

void az_gm_map_open(void)
{
	gm_map_open_page();
}

void az_gm_map_leave(void)
{
	gm_srch_close();
	gm_aerial_release();
}

void az_gm_map_set_gps(bool valid, double lat, double lon, int heading_deg, double speed_mph, uint32_t seq)
{
	if (!valid) return;
	gm_gps_state = GM_GPS_LIVE;
	gm_gps_fix = 2;
	gm_gps_sats = 9;
	gm_gps_lat36 = (int)(lat * 3600000.0);
	gm_gps_lon36 = (int)(lon * 3600000.0);
	gm_gps_heading10 = heading_deg * 10;
	gm_gps_speed10 = (int)(speed_mph * 4.4704); /* mph -> 0.1 m/s */
	gm_gps_seq_seen = seq;
}

void az_gm_map_poll(void)
{
	gm_map_poll();
}

void az_gm_map_render(uint32_t *canvas_rgb, int w, int h)
{
	int y, x;
	int rows = (h < GM_NAV_TOP) ? h : GM_NAV_TOP;

	if (!g_screen.px) return;
	if (!gm_map_tried) gm_map_open_page();
	gm_map_draw((H)&g_screen);

	/* Convert Win32 COLORREF (0x00BBGGRR) -> azera_fb_ui 0x00RRGGBB in one fast loop */
	for (y = 0; y < rows; y++) {
		const uint32_t *src = &g_screen.px[y * 800];
		uint32_t *dst = &canvas_rgb[y * w];
		for (x = 0; x < 800 && x < w; x++) {
			uint32_t c = src[x];
			dst[x] = ((c & 0x0000FFU) << 16) | (c & 0x00FF00U) | ((c >> 16) & 0x0000FFU);
		}
	}
}

void az_gm_map_tap(int x, int y)     { gm_map_tap(x, y); }
void az_gm_map_press(int x, int y)   { gm_map_press(x, y); }
int  az_gm_map_move(int x, int y)    { return gm_map_move(x, y); }
int  az_gm_map_release(void)         { return gm_map_release(); }
void az_gm_map_set_3d(bool on)       { gm_map_3d = on ? 1 : 0; gm_map_dirty = 1; }
bool az_gm_map_is_ok(void)           { return gm_map_ok != 0; }
int  az_gm_map_get_style(void)       { return gm_map_style; }
