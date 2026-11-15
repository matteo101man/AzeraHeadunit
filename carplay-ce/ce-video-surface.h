/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_CE_VIDEO_SURFACE_H
#define CP_CE_VIDEO_SURFACE_H
#include "yuv-rgb565.h"
typedef struct {void*window,*dc,*memory,*bitmap,*previous;uint8_t*pixels;uint32_t width,height,active,frames,closing,selected;} CP_CE_VIDEO_SURFACE;
/* Serialized UI/render owner, initially zeroed. Actual GDI RGB565 DIB, 1:1 at
 * client origin (caller centers its window/surface). The HWND stays valid until
 * close. Retain on failed GDI cleanup and retry close; no forced handle discard.
 * Caller completes picture borrowing before decoder teardown. No video
 * readiness publication, transport, pointer capture or frame pacing is implied. */
uint32_t cp_ce_video_open(CP_CE_VIDEO_SURFACE*,void*window,uint32_t width,uint32_t height);
uint32_t cp_ce_video_present(CP_CE_VIDEO_SURFACE*,const uint8_t*yuv,uint32_t bytes,uint32_t full_range,uint32_t matrix);
uint32_t cp_ce_video_close(CP_CE_VIDEO_SURFACE*);
#endif
