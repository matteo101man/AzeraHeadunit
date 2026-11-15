/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_CE_FRAME_READER_H
#define CP_CE_FRAME_READER_H
#include "video-frame.h"
typedef struct {void*mutex,*mapping;CP_VIDEO_FRAME_SHARED*view;uint32_t session,epoch,revision,sequence,active,closing,locked,abandoned,validated_at;} CP_CE_FRAME_READER;
/* Initially zeroed, serialized UI worker. Open/map/close are lifecycle work.
 * Read tries the mutex with zero timeout; returns an owned RGB copy and metadata
 * only for a new complete frame. WAIT leaves cached pixels valid only while
 * active; contention cannot extend the last validated 1500ms lease.
 * STALE/closing means UI must hide its old cache and cancel input.
 * Revision zero discovers then pins the current stream. Session/epoch must
 * match the fresh public receiver status. Reader never writes shared memory.
 * Cleanup failures retain handles for retry. Abandoned lock fails closed. */
uint32_t cp_ce_frame_open(CP_CE_FRAME_READER*,uint32_t session,uint32_t epoch,uint32_t revision,uint32_t now);
uint32_t cp_ce_frame_read(CP_CE_FRAME_READER*,uint8_t*out,uint32_t capacity,CP_VIDEO_FRAME_META*,uint32_t now);
uint32_t cp_ce_frame_close(CP_CE_FRAME_READER*);
#endif
