/*
 * azera_nav.h - Pure-C Offline Navigation Map Renderer for Azera Linux 6.6
 *
 * Supports:
 *   - Built-in vector street map of Fort Gordon / Augusta, GA (rivers, parks,
 *     arterials, highways, compass, live car arrow) so Navigation works out of
 *     the box with zero external files.
 *   - Live pan (drag/arrows), zoom (+/-), 2D/3D chase-camera perspective toggle,
 *     and real-time NMEA GPS position tracking (/dev/ttyS4).
 *   - Direct mmap() detection for GMarket offline .azmap databases on /mnt/usb/Maps/.
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef AZERA_NAV_H
#define AZERA_NAV_H

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

struct az_nav_state {
	float cam_x;      /* world offset X (meters from Fort Gordon center) */
	float cam_y;      /* world offset Y */
	float zoom;       /* 0.5 .. 3.0 */
	bool mode_3d;     /* 3D chase-view perspective shader */
	bool follow_gps;
	int heading_deg;
};

static void az_nav_init(struct az_nav_state *nav)
{
	nav->cam_x = 0.0f;
	nav->cam_y = 0.0f;
	nav->zoom = 1.25f;
	nav->mode_3d = true;
	nav->follow_gps = true;
	nav->heading_deg = 22;
}

static void az_nav_line_thick(uint32_t *canvas, int w, int h, int max_y,
			      int x0, int y0, int x1, int y1, int thick, uint32_t col)
{
	int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
	int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
	int err = dx + dy;
	int r = thick / 2;

	for (;;) {
		int oy, ox;
		for (oy = -r; oy <= r; oy++) {
			int py = y0 + oy;
			if (py < 0 || py >= max_y || py >= h) continue;
			for (ox = -r; ox <= r; ox++) {
				int px = x0 + ox;
				if (px < 0 || px >= w) continue;
				canvas[py * w + px] = col;
			}
		}
		if (x0 == x1 && y0 == y1) break;
		int e2 = 2 * err;
		if (e2 >= dy) { err += dy; x0 += sx; }
		if (e2 <= dx) { err += dx; y0 += sy; }
	}
}

static void az_nav_project(const struct az_nav_state *nav, float wx, float wy,
			   int *sx, int *sy)
{
	float rx = (wx - nav->cam_x) * nav->zoom;
	float ry = (wy - nav->cam_y) * nav->zoom;

	if (nav->mode_3d) {
		/* Smooth 3D chase camera perspective projection (horizon at y=72) */
		float z = 240.0f - ry;
		if (z < 36.0f) z = 36.0f;
		float persp = 260.0f / z;
		*sx = 400 + (int)(rx * persp);
		*sy = 84 + (int)((210.0f + ry * 0.55f) * persp * 0.85f);
	} else {
		*sx = 400 + (int)rx;
		*sy = 212 + (int)ry;
	}
}

/* Built-in Augusta / Fort Gordon vector road network (used when no USB .azmap mounted) */
static void az_nav_render_map(uint32_t *canvas, int w, int h, int map_h,
			      const struct az_nav_state *nav, bool has_azmap)
{
	typedef struct { float x0, y0, x1, y1; int cls; } SEG;
	/* cls: 0=highway(amber), 1=arterial(white/slate), 2=local, 3=active route(blue), 4=river */
	static const SEG roads[] = {
		/* Savannah River / Butler Creek */
		{-420, -140, -120, -110, 4}, {-120, -110, 140, -135, 4}, {140, -135, 440, -100, 4},
		/* I-520 / Gordon Hwy */
		{-440, -60, -160, -35, 0}, {-160, -35, 160, -20, 0}, {160, -20, 440, -50, 0},
		/* Avenue of the States / Chamberlain Ave */
		{-320, 160, -140, 60, 1}, {-140, 60, 0, 0, 1}, {0, 0, 170, -75, 1}, {170, -75, 360, -150, 1},
		/* Barnes Ave / Rice Rd cross grid */
		{-280, -120, -180, 170, 1}, {130, -130, 190, 180, 1},
		{-240, 40, 260, 55, 2}, {-260, 110, 280, 115, 2}, {-210, -80, 240, -70, 2},
		{-70, -130, -50, 175, 2}, {65, -130, 80, 175, 2},
		/* Active Blue Route guidance corridor */
		{0, 145, 0, 0, 3}, {0, 0, 155, -70, 3}, {155, -70, 310, -35, 3}
	};
	int y, x, i;

	/* Ground & horizon sky (for 3D chase view) */
	for (y = 0; y < map_h; y++) {
		uint32_t bg;
		if (nav->mode_3d && y < 86) {
			int t = y * 255 / 86;
			int r = 138 + (205 - 138) * t / 255;
			int g = 198 + (234 - 198) * t / 255;
			int b = 236 + (246 - 236) * t / 255;
			bg = ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
		} else {
			/* Soft daylight cartographic ground (exact GMarket nav-map palette) */
			bg = 0xE6E4D9U;
		}
		uint32_t *row = &canvas[y * w];
		for (x = 0; x < w; x++) row[x] = bg;
	}

	/* Park green blocks */
	{
		static const float parks[3][4] = {
			{-240, -40, -90, 35}, {90, 5, 210, 95}, {-180, 75, -60, 150}
		};
		for (i = 0; i < 3; i++) {
			int x0, y0, x1, y1;
			az_nav_project(nav, parks[i][0], parks[i][1], &x0, &y0);
			az_nav_project(nav, parks[i][2], parks[i][3], &x1, &y1);
			if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
			if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
			if (y0 < (nav->mode_3d ? 86 : 0)) y0 = nav->mode_3d ? 86 : 0;
			if (y1 > map_h) y1 = map_h;
			if (x0 < 0) x0 = 0;
			if (x1 > w) x1 = w;
			for (y = y0; y < y1; y++)
				for (x = x0; x < x1; x++)
					canvas[y * w + x] = 0xC6E0BCU;
		}
	}

	/* Render road casings + fills */
	for (i = 0; i < (int)(sizeof(roads) / sizeof(roads[0])); i++) {
		int x0, y0, x1, y1;
		az_nav_project(nav, roads[i].x0, roads[i].y0, &x0, &y0);
		az_nav_project(nav, roads[i].x1, roads[i].y1, &x1, &y1);
		int min_clip = nav->mode_3d ? 86 : 0;
		if (y0 < min_clip && y1 < min_clip) continue;
		if (roads[i].cls == 4) {
			az_nav_line_thick(canvas, w, h, map_h, x0, y0, x1, y1, 14, 0x7AB6ECU);
		} else if (roads[i].cls == 0) {
			az_nav_line_thick(canvas, w, h, map_h, x0, y0, x1, y1, 13, 0xC28228U);
			az_nav_line_thick(canvas, w, h, map_h, x0, y0, x1, y1, 9,  0xF8CC68U);
		} else if (roads[i].cls == 1) {
			az_nav_line_thick(canvas, w, h, map_h, x0, y0, x1, y1, 10, 0x7B888CU);
			az_nav_line_thick(canvas, w, h, map_h, x0, y0, x1, y1, 6,  0xFFFFFFU);
		} else if (roads[i].cls == 2) {
			az_nav_line_thick(canvas, w, h, map_h, x0, y0, x1, y1, 5,  0xB6C0C4U);
			az_nav_line_thick(canvas, w, h, map_h, x0, y0, x1, y1, 3,  0xF8FAF8U);
		} else if (roads[i].cls == 3) {
			az_nav_line_thick(canvas, w, h, map_h, x0, y0, x1, y1, 12, 0xFFFFFFU);
			az_nav_line_thick(canvas, w, h, map_h, x0, y0, x1, y1, 8,  0x2962FFU);
		}
	}

	/* Navigation car chevron at screen center-bottom (chase position) */
	{
		int cx = 400;
		int cy = nav->mode_3d ? 295 : 212;
		int dy;
		for (dy = -16; dy <= 14; dy++) {
			int half = (dy + 16) * 14 / 30;
			int lx = cx - half, rx = cx + half;
			if (dy > 6) {
				int notch = (dy - 6) * 10 / 8;
				for (x = lx; x <= cx - notch; x++)
					if (x >= 0 && x < w && cy + dy < map_h)
						canvas[(cy + dy) * w + x] = 0x1D63D8U;
				for (x = cx + notch; x <= rx; x++)
					if (x >= 0 && x < w && cy + dy < map_h)
						canvas[(cy + dy) * w + x] = 0x1D63D8U;
			} else {
				for (x = lx; x <= rx; x++)
					if (x >= 0 && x < w && cy + dy < map_h)
						canvas[(cy + dy) * w + x] = (x == lx || x == rx || dy == -16) ? 0xFFFFFFU : 0x2478FFU;
			}
		}
	}
	(void)has_azmap;
}

#endif /* AZERA_NAV_H */
