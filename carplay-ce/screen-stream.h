/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI livi-screen-stream by Lasse Heitgres; see LICENSE/NOTICE. */
#ifndef CP_SCREEN_STREAM_H
#define CP_SCREEN_STREAM_H
#include "crypto.h"
#define CP_SCREEN_HEADER 128u
#define CP_SCREEN_MAX (8u*1024u*1024u)
enum {CP_SCREEN_OK,CP_SCREEN_WAIT,CP_SCREEN_INVALID,CP_SCREEN_STALE,CP_SCREEN_AUTH,CP_SCREEN_TIMEOUT,CP_SCREEN_LIMIT,CP_SCREEN_CLOSED};
enum {CP_SCREEN_FRAME,CP_SCREEN_CONFIG};
enum {CP_SCREEN_H264,CP_SCREEN_H265};
typedef struct {
 uint32_t epoch,active,error,next_token,token,header_have,body_have,body_need,ready,kind,codec,offset,bytes,authenticated,deadline,input_closed,capacity;
 uint64_t counter;
 uint8_t key[32],header[CP_SCREEN_HEADER];uint8_t*body,*plain;
} CP_SCREEN_STREAM;
/* Serialized owner; initially zeroed context and disjoint caller buffers, each
 * capacity bytes, 16..MAX. Input must not overlap any retained memory. No heap.
 * One begin per fresh stream key: never reset counters/reuse a key after stop.
 * Stream IDs must be unique within their verified control session. The caller
 * owns that reservation and the eventual TCP/decoder lifecycle.
 * Legacy <16-byte clear frame payloads match LIVI and report authenticated=0.
 * Config records are also unauthenticated; consumers must validate codec data.
 * Bad encrypted authentication is terminal (stricter than upstream's drop).
 * No stream advertisement, RTSP setup, TCP listener or hardware decoding here. */
uint32_t cp_screen_key(uint8_t out[32],const uint8_t shared[32],const uint8_t*id,uint32_t id_bytes);
uint32_t cp_screen_begin(CP_SCREEN_STREAM*,uint32_t epoch,const uint8_t key[32],uint8_t*body,uint8_t*plain,uint32_t capacity);
uint32_t cp_screen_feed(CP_SCREEN_STREAM*,uint32_t epoch,const uint8_t*,uint32_t bytes,uint32_t*consumed,uint32_t now);
uint32_t cp_screen_output(CP_SCREEN_STREAM*,uint32_t epoch,const uint8_t**,uint32_t*bytes,uint32_t*token,uint32_t now);
uint32_t cp_screen_consume(CP_SCREEN_STREAM*,uint32_t epoch,uint32_t token,uint32_t now);
uint32_t cp_screen_tick(CP_SCREEN_STREAM*,uint32_t now);
uint32_t cp_screen_eof(CP_SCREEN_STREAM*,uint32_t epoch,uint32_t now);
/* Wipes the complete caller buffers, key and header, retaining token monotonicity. */
void cp_screen_stop(CP_SCREEN_STREAM*);
#endif
