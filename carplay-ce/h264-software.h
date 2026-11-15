/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_H264_SOFTWARE_H
#define CP_H264_SOFTWARE_H
#include <stdint.h>
#define CP_H264_POOL_MAX (16u*1024u*1024u)
#define CP_H264_INPUT_MAX (1024u*1024u)
enum {CP_H264_OK,CP_H264_WAIT,CP_H264_INVALID,CP_H264_STALE,CP_H264_LIMIT,CP_H264_UNSUPPORTED,CP_H264_TIMEOUT,CP_H264_CLOSED};
typedef struct {
 uint8_t *pool,*scratch,*picture;void*decoder;
 uint32_t pool_bytes,scratch_bytes,epoch,active,configured,ready,error,nal_length;
 uint32_t pending,offset,picture_bytes,width,height,max_width,max_height,full_range,matrix;
 uint32_t next_token,token,next_picture,picture_id,idr,deadline,frames;
 uint32_t allocated,peak,allocation_errors,allocator_fault,sps_bytes,pps_bytes;
 uint8_t sps[512],pps[512];
} CP_H264_SOFTWARE;
/* Initially zeroed, serialized single decoder per process (upstream allocator has no user data).
 * Caller owns disjoint, 16-byte aligned pool and scratch, retained until stop.
 * Pool 1..16MiB; scratch 4KiB..1MiB. No CE heap, threads, DSP or hidden I/O.
 * Initial profile: H.264 Baseline, no output reordering, <=800x480 coded pixels,
 * <=2 reference frames, one SPS/PPS, no cropping. Other profiles/config changes
 * are rejected. AVCC config is validated before frames; identical in-band SPS/
 * PPS are allowed. Frame input is copied because upstream mutates bitstreams.
 * step processes one backend call; a borrowed YUV420 frame holds backpressure
 * until consumed (10s limit). No concealed-error frame is exposed. Stop/failure
 * erases all caller buffers, config and views. Token/picture counters and stats
 * survive stop; never replay borrowed output after an epoch change. */
uint32_t cp_h264_begin(CP_H264_SOFTWARE*,uint32_t epoch,uint8_t*pool,uint32_t pool_bytes,uint8_t*scratch,uint32_t scratch_bytes,uint32_t max_width,uint32_t max_height);
uint32_t cp_h264_config(CP_H264_SOFTWARE*,uint32_t epoch,const uint8_t*avcc,uint32_t bytes);
uint32_t cp_h264_submit(CP_H264_SOFTWARE*,uint32_t epoch,const uint8_t*avcc_frame,uint32_t bytes);
uint32_t cp_h264_step(CP_H264_SOFTWARE*,uint32_t epoch,uint32_t now);
uint32_t cp_h264_output(CP_H264_SOFTWARE*,uint32_t epoch,const uint8_t**,uint32_t*bytes,uint32_t*token,uint32_t now);
uint32_t cp_h264_consume(CP_H264_SOFTWARE*,uint32_t epoch,uint32_t token,uint32_t now);
void cp_h264_stop(CP_H264_SOFTWARE*);
#endif
