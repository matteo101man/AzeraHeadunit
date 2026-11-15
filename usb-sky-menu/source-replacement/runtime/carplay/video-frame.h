/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_VIDEO_FRAME_H
#define CP_VIDEO_FRAME_H
#include <stdint.h>
#define CP_VIDEO_FRAME_MAGIC 0x46565a41u
#define CP_VIDEO_FRAME_MAP ((const uint16_t*)L"AzeraCarPlay.Frame.v1")
#define CP_VIDEO_FRAME_LOCK ((const uint16_t*)L"AzeraCarPlay.Frame.Lock.v1")
#define CP_VIDEO_FRAME_PIXELS (800u*480u*2u)
enum {CP_FRAME_OK,CP_FRAME_WAIT,CP_FRAME_INVALID,CP_FRAME_STALE,CP_FRAME_LIMIT};
typedef struct {uint32_t width,height;int32_t left,top;uint32_t view_width,view_height;} CP_VIDEO_GEOMETRY;
typedef struct {
 uint32_t magic,version,bytes,session,epoch,revision,heartbeat;
 uint32_t width,height,stride,pixel_bytes,format,ready,sequence,frame_tick;
 int32_t left,top;uint32_t view_width,view_height,reserved[13];
} CP_VIDEO_FRAME_META;
typedef struct {CP_VIDEO_FRAME_META meta;uint8_t pixels[CP_VIDEO_FRAME_PIXELS];} CP_VIDEO_FRAME_SHARED;
typedef struct {uint32_t session,epoch,revision,sequence,active;CP_VIDEO_GEOMETRY geometry;} CP_VIDEO_FRAME_OWNER;
/* Serialized public local IPC; no keys, phone IDs or pointers. All functions
 * accessing shared memory run under its named mutex. Single complete RGB565
 * frame, <=800x480, top-down/tightly packed; header exactly 128 bytes. Producer
 * converts outside lock, then copies/publishes atomically. Reader copies under
 * lock into its own buffer, never retains a shared pixel pointer for painting.
 * Geometry supplies a centered viewport within the 800x480 UI and must match
 * the input owner's viewport and revision. Example WVGA: (80,48,640,384).
 * Fresh session/USB epoch/surface revision isolate frames. Only a zeroed map
 * may be claimed; an old publisher cannot overwrite/erase its replacement.
 * Heartbeat <1500ms; a static frame remains valid while producer beats, even
 * without image changes. Readiness begins only after a complete first frame.
 * No counter wraps. Stop wipes owned metadata/pixels; sequence survives in
 * the initially-zeroed owner. Caller authenticates the managed receiver.
 * Lock-protected copies are bounded; no decode, transport or GDI under lock. */
uint32_t cp_video_frame_begin(CP_VIDEO_FRAME_OWNER*,CP_VIDEO_FRAME_SHARED*,uint32_t session,uint32_t epoch,uint32_t revision,const CP_VIDEO_GEOMETRY*,uint32_t now);
uint32_t cp_video_frame_publish(CP_VIDEO_FRAME_OWNER*,CP_VIDEO_FRAME_SHARED*,const uint8_t*rgb565,uint32_t bytes,uint32_t now);
uint32_t cp_video_frame_beat(CP_VIDEO_FRAME_OWNER*,CP_VIDEO_FRAME_SHARED*,uint32_t now);
uint32_t cp_video_frame_valid(const CP_VIDEO_FRAME_SHARED*,uint32_t now);
uint32_t cp_video_frame_read(const CP_VIDEO_FRAME_SHARED*,uint32_t session,uint32_t epoch,uint32_t revision,uint32_t previous,uint8_t*out,uint32_t capacity,CP_VIDEO_FRAME_META*,uint32_t now);
void cp_video_frame_stop(CP_VIDEO_FRAME_OWNER*,CP_VIDEO_FRAME_SHARED*);
#endif
