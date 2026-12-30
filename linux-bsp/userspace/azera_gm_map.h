/*
 * azera_gm_map.h - Bridge to the EXACT WinCE GMarket Navigation Engine
 *                  (usb-sky-menu/source-replacement/ui/nav-map.c + inflate.c +
 *                   nav-route.c + nav-places.c + nav-search.c + nav-aerial.c)
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef AZERA_GM_MAP_H
#define AZERA_GM_MAP_H

#include <stdbool.h>
#include <stdint.h>

/* TrueType text callback provided by azera_fb_ui.c (uses real Hyundai HDB/HDR fonts) */
typedef void (*az_map_text_fn)(uint32_t *buf, int buf_w, int buf_h,
			       const char *utf8, int x, int y, int w, int h,
			       int size_px, uint32_t rgb, bool bold, int align);

void az_gm_map_init(az_map_text_fn text_cb);
void az_gm_map_open(void);
void az_gm_map_leave(void);
void az_gm_map_set_gps(bool valid, double lat, double lon, int heading_deg, double speed_mph, uint32_t seq);
void az_gm_map_poll(void);
void az_gm_map_render(uint32_t *canvas_rgb, int w, int h);
void az_gm_map_tap(int x, int y);
void az_gm_map_press(int x, int y);
int  az_gm_map_move(int x, int y);
int  az_gm_map_release(void);
void az_gm_map_set_3d(bool on);
bool az_gm_map_is_ok(void);
int  az_gm_map_get_style(void);

#endif /* AZERA_GM_MAP_H */
