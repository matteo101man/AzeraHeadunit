/*
 * azera_arcade.h - Native 60 FPS Pseudo-3D Highway Cruiser ("Azera OutRun")
 *                  & Framebuffer Performance Benchmark for Linux /dev/fb0
 *
 * Playable via touchscreen (tap/drag left or right) OR USB Gamepad (/dev/input/js0).
 * Demonstrates raw Cortex-A8 Linux framebuffer graphics throughput with zero
 * WinCE GWES overhead, rendering directly into the 800x480 canvas at 30-60 FPS.
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef AZERA_ARCADE_H
#define AZERA_ARCADE_H

#include <math.h>
#include <stdint.h>

struct az_arcade_state {
	float car_x;       /* -1.0 .. +1.0 lane position */
	float target_x;
	float speed;       /* 0 .. 180 mph */
	float dist;        /* track distance */
	int score;
	int best_score;
	float opp_z[3];    /* traffic car depth 0.1..1.0 */
	float opp_x[3];    /* traffic car lane -0.65..+0.65 */
	uint32_t opp_col[3];
};

static void az_arcade_init(struct az_arcade_state *g)
{
	g->car_x = 0.0f;
	g->target_x = 0.0f;
	g->speed = 112.0f;
	g->dist = 0.0f;
	g->score = 0;
	g->best_score = 4200;
	g->opp_z[0] = 0.35f; g->opp_x[0] = -0.50f; g->opp_col[0] = 0xFF4252U;
	g->opp_z[1] = 0.68f; g->opp_x[1] =  0.48f; g->opp_col[1] = 0x38D470U;
	g->opp_z[2] = 0.92f; g->opp_x[2] =  0.00f; g->opp_col[2] = 0xFFB830U;
}

static void az_arcade_step(struct az_arcade_state *g, float dt, int js_axis_x)
{
	int i;
	if (js_axis_x < -6000 || js_axis_x > 6000)
		g->target_x += ((float)js_axis_x / 32767.0f) * dt * 1.8f;
	if (g->target_x < -0.82f) g->target_x = -0.82f;
	if (g->target_x >  0.82f) g->target_x =  0.82f;
	g->car_x += (g->target_x - g->car_x) * (dt * 8.0f > 1.0f ? 1.0f : dt * 8.0f);

	g->dist += g->speed * dt * 0.14f;
	g->score += (int)(g->speed * dt * 2.5f);
	if (g->score > g->best_score) g->best_score = g->score;

	for (i = 0; i < 3; i++) {
		g->opp_z[i] -= dt * 0.38f;
		if (g->opp_z[i] <= 0.06f) {
			g->opp_z[i] = 1.0f;
			g->opp_x[i] = ((g->score + i * 37) % 3 - 1) * 0.52f;
		}
		if (g->opp_z[i] < 0.16f && fabsf(g->opp_x[i] - g->car_x) < 0.28f) {
			g->speed = 68.0f;
		}
	}
	if (g->speed < 128.0f) g->speed += dt * 14.0f;
}

static void az_arcade_fill_box(uint32_t *canvas, int w, int h, int max_y,
			       int x0, int y0, int bw, int bh, uint32_t col)
{
	int y, x;
	int x1 = x0 + bw, y1 = y0 + bh;
	if (x0 < 0) x0 = 0;
	if (y0 < 0) y0 = 0;
	if (x1 > w) x1 = w;
	if (y1 > max_y) y1 = max_y;
	if (y1 > h) y1 = h;
	for (y = y0; y < y1; y++) {
		uint32_t *row = &canvas[y * w];
		for (x = x0; x < x1; x++)
			row[x] = col;
	}
}

/* Render OutRun-style 3D sunset/sky highway directly into canvas[0..800 x 0..424] */
static void az_arcade_render(uint32_t *canvas, int w, int h, int max_y,
			     const struct az_arcade_state *g)
{
	const int horizon = 176;
	float curve = sinf(g->dist * 0.06f) * 1.15f;
	int y, x, i;

	/* 1. Bright retro coastal sky + precomputed mountain silhouettes (zero per-pixel sinf!) */
	int m1[800], m2[800];
	for (x = 0; x < w && x < 800; x++) {
		m1[x] = horizon - 28 - (int)(sinf((float)x * 0.011f + 0.6f) * 20.0f + sinf((float)x * 0.025f) * 10.0f);
		m2[x] = horizon - 14 - (int)(sinf((float)x * 0.017f + 2.1f) * 12.0f);
	}
	for (y = 0; y < horizon; y++) {
		int t = y * 255 / horizon;
		int r = 74  + (180 - 74)  * t / 255;
		int gr = 164 + (236 - 164) * t / 255;
		int b = 236 + (252 - 236) * t / 255;
		uint32_t sky = ((uint32_t)r << 16) | ((uint32_t)gr << 8) | (uint32_t)b;
		uint32_t *row = &canvas[y * w];
		for (x = 0; x < w; x++) {
			if (y >= m2[x]) row[x] = 0x548CB8U;
			else if (y >= m1[x]) row[x] = 0x7BAED4U;
			else row[x] = sky;
		}
	}

	/* Golden sun on horizon */
	for (y = horizon - 62; y < horizon; y++) {
		for (x = 590; x < 690; x++) {
			int dx = x - 640, dy = y - (horizon - 18);
			if (dx * dx + dy * dy <= 34 * 34) {
				canvas[y * w + x] = (y & 4) ? 0xFFF29CU : 0xFFD964U;
			}
		}
	}

	/* 2. Perspective scanline 3D road with sweeping curve & rumble strips */
	for (y = horizon; y < max_y; y++) {
		float p = (float)(y - horizon + 1) / (float)(max_y - horizon);
		float z = 1.0f / p;
		int stripe = ((int)(z * 3.0f + g->dist)) & 1;
		float road_cx = 400.0f + curve * (1.0f - p) * (1.0f - p) * 210.0f - g->car_x * p * 165.0f;
		float half_road = 26.0f + p * 310.0f;
		float curb_w = 4.0f + p * 22.0f;
		float lane_w = 2.0f + p * 6.0f;

		uint32_t grass = stripe ? 0x5AC878U : 0x4AB868U;
		uint32_t curb  = stripe ? 0xFF4C4CU : 0xFFFDF5U;
		uint32_t road  = stripe ? 0x4C5866U : 0x556272U;
		uint32_t dash  = stripe ? 0xFFF8D8U : road;
		uint32_t *row  = &canvas[y * w];

		int l_curb = (int)(road_cx - half_road - curb_w);
		int l_road = (int)(road_cx - half_road);
		int r_road = (int)(road_cx + half_road);
		int r_curb = (int)(road_cx + half_road + curb_w);
		int l_lane1 = (int)(road_cx - half_road * 0.33f);
		int l_lane2 = (int)(road_cx + half_road * 0.33f);

		for (x = 0; x < w; x++) {
			if (x < l_curb || x >= r_curb) row[x] = grass;
			else if (x < l_road || x >= r_road) row[x] = curb;
			else if (abs(x - l_lane1) < (int)lane_w || abs(x - l_lane2) < (int)lane_w) row[x] = dash;
			else row[x] = road;
		}
	}

	/* 3. Traffic cars sorted far -> near */
	for (i = 2; i >= 0; i--) {
		float oz = g->opp_z[i];
		float p = 1.0f - oz * 0.85f;
		if (p < 0.08f) continue;
		int sy = horizon + (int)(p * (float)(max_y - horizon));
		float road_cx = 400.0f + curve * (1.0f - p) * (1.0f - p) * 210.0f - g->car_x * p * 165.0f;
		float half_road = 26.0f + p * 310.0f;
		int sx = (int)(road_cx + g->opp_x[i] * half_road * 0.72f);
		int cw = (int)(18.0f + p * 92.0f);
		int ch = (int)(12.0f + p * 54.0f);
		az_arcade_fill_box(canvas, w, h, max_y, sx - cw / 2, sy - ch, cw, ch, g->opp_col[i]);
		az_arcade_fill_box(canvas, w, h, max_y, sx - cw * 3 / 8, sy - ch + ch / 6, cw * 3 / 4, ch / 3, 0xBCE8FFU);
		az_arcade_fill_box(canvas, w, h, max_y, sx - cw / 2 + 2, sy - ch / 3, cw / 5, ch / 5, 0xFFE640U);
		az_arcade_fill_box(canvas, w, h, max_y, sx + cw / 2 - cw / 5 - 2, sy - ch / 3, cw / 5, ch / 5, 0xFFE640U);
	}

	/* 4. Player's Pearl-White 2013 Hyundai Azera HG rear silhouette */
	{
		int px = 400 + (int)(g->car_x * 46.0f);
		int py = max_y - 68;
		/* Ground shadow */
		az_arcade_fill_box(canvas, w, h, max_y, px - 68, py + 44, 136, 14, 0x222B34U);
		/* Tires */
		az_arcade_fill_box(canvas, w, h, max_y, px - 58, py + 32, 22, 20, 0x181C20U);
		az_arcade_fill_box(canvas, w, h, max_y, px + 36, py + 32, 22, 20, 0x181C20U);
		/* Lower pearl-white body & trunk */
		az_arcade_fill_box(canvas, w, h, max_y, px - 62, py + 12, 124, 30, 0xF4F7FAU);
		az_arcade_fill_box(canvas, w, h, max_y, px - 46, py - 8,  92,  22, 0xDCE6F0U);
		/* Rear tinted windshield */
		az_arcade_fill_box(canvas, w, h, max_y, px - 38, py - 4,  76,  15, 0x233C58U);
		/* Iconic Azera HG full-width wraparound LED taillight bar! */
		az_arcade_fill_box(canvas, w, h, max_y, px - 56, py + 17, 112, 7, 0xFF1F2AU);
		az_arcade_fill_box(canvas, w, h, max_y, px - 46, py + 19, 92,  3, 0xFF98A0U);
		/* License plate */
		az_arcade_fill_box(canvas, w, h, max_y, px - 14, py + 28, 28, 10, 0xFFFDF0U);
	}
}

#endif /* AZERA_ARCADE_H */
