/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI rtsp.rs by Lasse Heitgres (https://github.com/f-io/LIVI). */
#ifndef CP_RTSP_H
#define CP_RTSP_H
#include <stdint.h>
#define CP_RTSP_HEADER_MAX 4096u
#define CP_RTSP_BODY_MAX 65536u
#define CP_RTSP_MAX (CP_RTSP_HEADER_MAX+CP_RTSP_BODY_MAX)
#define CP_RTSP_HEADERS 48u
enum{CP_RTSP_OK,CP_RTSP_WAIT,CP_RTSP_INVALID,CP_RTSP_LIMIT,CP_RTSP_DEAD,CP_RTSP_STALE};
typedef struct{uint32_t offset,bytes;} CP_RTSP_SPAN;
typedef struct{CP_RTSP_SPAN name,value;} CP_RTSP_HEADER;
typedef struct{
 CP_RTSP_SPAN method,path,protocol,cseq,content_type,body;
 uint32_t header_bytes,bytes,count;CP_RTSP_HEADER headers[CP_RTSP_HEADERS];
} CP_RTSP_VIEW;
typedef struct{uint32_t epoch,active,bytes,need,ready,error,last_byte;CP_RTSP_VIEW view;uint8_t data[CP_RTSP_MAX];} CP_RTSP_STREAM;
typedef struct{const char*name;const char*value;uint32_t name_capacity,value_capacity;} CP_RTSP_FIELD;
typedef struct{uint32_t bytes,error;uint8_t data[CP_RTSP_MAX];} CP_RTSP_BUILD;
/* Parse the first complete request; bytes identifies its prefix in pipelined
 * input. WAIT retains a validated header view if only body bytes are missing.
 * INVALID/LIMIT zero the view. ASCII request grammar, RTSP/1.0 and HTTP/1.x;
 * body is arbitrary binary. Duplicate CL/CSeq/Content-Type are rejected.
 * All spans borrow input. Objects/buffers must be disjoint; serialized owner. */
uint32_t cp_rtsp_parse(const uint8_t*,uint32_t,CP_RTSP_VIEW*);
uint32_t cp_rtsp_begin(CP_RTSP_STREAM*,uint32_t epoch);
uint32_t cp_rtsp_feed(CP_RTSP_STREAM*,uint32_t epoch,const uint8_t*,uint32_t,uint32_t now,uint32_t*consumed);
uint32_t cp_rtsp_tick(CP_RTSP_STREAM*,uint32_t epoch,uint32_t now);
/* Borrowed message is valid only through the next consume/stop; no concurrent
 * calls or asynchronous retention. A ready message backpressures feed. */
uint32_t cp_rtsp_message(CP_RTSP_STREAM*,uint32_t epoch,const uint8_t**,CP_RTSP_VIEW*);
uint32_t cp_rtsp_consume(CP_RTSP_STREAM*,uint32_t epoch);
void cp_rtsp_stop(CP_RTSP_STREAM*);
/* Validates the request prefix and safe custom fields; owns protocol, CSeq and
 * Content-Length. Status: 200/400/404/470/500. Custom reserved/duplicate fields
 * and CR/LF injection rejected. Failure erases partial output. No dispatch,
 * authorization, plist, crypto or media success is implied by this codec. */
uint32_t cp_rtsp_response(CP_RTSP_BUILD*,const uint8_t*request,uint32_t request_bytes,uint32_t status,const CP_RTSP_FIELD*,uint32_t fields,const uint8_t*body,uint32_t body_bytes);
#endif
