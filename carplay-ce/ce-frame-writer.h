/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_CE_FRAME_WRITER_H
#define CP_CE_FRAME_WRITER_H
#include "video-frame.h"
typedef struct {void*mutex,*mapping;CP_VIDEO_FRAME_SHARED*view;CP_VIDEO_FRAME_OWNER owner;uint32_t active,closing,locked,abandoned,publishing;} CP_CE_FRAME_WRITER;
/* Serialized receiver worker, initially zero. All mutex attempts are zero-timeout.
 * Conversion/decode and transport run outside this owner. Publish takes an owned
 * complete RGB565 raster. WAIT retains caller pixels: retry the SAME publication
 * until OK or teardown. A committed copy whose unlock failed is acknowledged
 * exactly once after unlock succeeds, without re-publishing/incrementing again.
 * Beat cannot consume that pending acknowledgement. Close may interrupt it.
 * Close retries failures, wipes only this identity's map, preserves sequence,
 * and retains handles until actually retired. Abandoned locks fail closed.
 * Open failures may leave closing resources; close before retrying open. */
uint32_t cp_ce_frame_writer_open(CP_CE_FRAME_WRITER*,uint32_t session,uint32_t epoch,uint32_t revision,const CP_VIDEO_GEOMETRY*,uint32_t now);
uint32_t cp_ce_frame_writer_publish(CP_CE_FRAME_WRITER*,const uint8_t*,uint32_t bytes,uint32_t now);
uint32_t cp_ce_frame_writer_beat(CP_CE_FRAME_WRITER*,uint32_t now);
uint32_t cp_ce_frame_writer_close(CP_CE_FRAME_WRITER*);
#endif
