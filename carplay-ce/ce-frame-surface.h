/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_CE_FRAME_SURFACE_H
#define CP_CE_FRAME_SURFACE_H
#include "ce-video-surface.h"
#include "video-frame.h"
/* Copies an owned frame into the UI's own DIB, then draws the metadata viewport.
 * No shared pointer or lock is retained; caller validates current frame identity
 * and heartbeat before drawing. Run on the GDI/window owner thread. */
uint32_t cp_ce_frame_present(CP_CE_VIDEO_SURFACE*,const uint8_t*rgb565,uint32_t bytes,const CP_VIDEO_FRAME_META*);
#endif
