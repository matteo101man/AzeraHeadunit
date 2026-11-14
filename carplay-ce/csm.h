/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI) */
#ifndef CP_CSM_H
#define CP_CSM_H
#include <stdint.h>
#define CP_CSM_MAX 8192u
#define CP_CSM_PARAMS 64u
enum{CP_CSM_OK,CP_CSM_WAIT,CP_CSM_INVALID,CP_CSM_LIMIT,CP_CSM_DEAD,CP_CSM_STALE};
typedef struct{uint32_t id,offset,bytes;} CP_CSM_PARAM;
/* Views borrow the caller's immutable frame; offsets are relative to that span.
 * Group parsing uses a fresh view and group-relative offsets. */
typedef struct{uint32_t id,count,bytes;CP_CSM_PARAM params[CP_CSM_PARAMS];} CP_CSM_VIEW;
typedef struct{uint32_t bytes,error;uint8_t data[CP_CSM_MAX];} CP_CSM_BUILD;
typedef struct{uint32_t epoch,bytes,need,ready,error,last_byte;uint8_t data[CP_CSM_MAX];} CP_CSM_STREAM;
typedef struct{char name[96],model[96],manufacturer[96],serial[96],firmware[96],hardware[96],language[16];uint32_t usb_id,usb_interface,supports_carplay;} CP_CSM_IDENTITY;
uint32_t cp_csm_params(const uint8_t*,uint32_t,CP_CSM_VIEW*);
uint32_t cp_csm_parse(const uint8_t*,uint32_t,CP_CSM_VIEW*);
const CP_CSM_PARAM*cp_csm_find(const CP_CSM_VIEW*,uint32_t id);
uint32_t cp_csm_utf8(const uint8_t*,uint32_t bytes);
uint32_t cp_csm_begin(CP_CSM_BUILD*,uint32_t message);
uint32_t cp_csm_add(CP_CSM_BUILD*,uint32_t id,const uint8_t*,uint32_t bytes);
uint32_t cp_csm_string(CP_CSM_BUILD*,uint32_t id,const char*,uint32_t capacity);
uint32_t cp_csm_identification(CP_CSM_BUILD*,const CP_CSM_IDENTITY*);
void cp_csm_stream_init(CP_CSM_STREAM*,uint32_t epoch);
/* One complete message retained until take; WAIT with consumed=0 when full.
 * Malformed input/expired partial frame is terminal until owner reinitializes.
 * Input/output spans must not alias context storage. One owner serializes all. */
uint32_t cp_csm_feed(CP_CSM_STREAM*,uint32_t epoch,const uint8_t*,uint32_t,uint32_t now,uint32_t*consumed);
uint32_t cp_csm_take(CP_CSM_STREAM*,uint8_t*,uint32_t capacity,uint32_t*bytes);
uint32_t cp_csm_tick(CP_CSM_STREAM*,uint32_t epoch,uint32_t now);
void cp_csm_stop(CP_CSM_STREAM*);
#endif
