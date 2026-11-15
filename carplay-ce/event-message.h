/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_EVENT_MESSAGE_H
#define CP_EVENT_MESSAGE_H
#include "rtsp.h"
enum {CP_MESSAGE_OK,CP_MESSAGE_WAIT,CP_MESSAGE_INVALID,CP_MESSAGE_STALE,CP_MESSAGE_LIMIT,CP_MESSAGE_TIMEOUT,CP_MESSAGE_CLOSED};
enum {CP_MESSAGE_REQUEST=1,CP_MESSAGE_RESPONSE=2};
#define CP_MESSAGE_LINE_MAX 256u
typedef struct {
 uint32_t kind,status,bytes;CP_RTSP_SPAN cseq,body,content_type;CP_RTSP_VIEW request;
} CP_EVENT_MESSAGE_VIEW;
typedef struct {
 uint32_t epoch,active,bytes,need,ready,error,last_byte,deadline,next_token,token;
 CP_EVENT_MESSAGE_VIEW view;uint8_t data[CP_RTSP_MAX],line[CP_MESSAGE_LINE_MAX];
} CP_EVENT_MESSAGE;
/* One bounded request/response message, serialized owner, initially zeroed.
 * Requests use the existing strict RTSP codec. Responses accept RTSP/1.0 and
 * HTTP/1.0/1.1, status 100..599 and printable optional reason text (line <=256).
 * Common headers/body use the same duplicate/length/bounds checks as requests.
 * Returned raw bytes are unchanged. Exact consumed prefix supports pipelining;
 * messages may cross arbitrary authenticated-record boundaries. Partial input
 * expires after 8s idle, held ready input after 10s. All views/storage and caller
 * output arguments are disjoint. Consume/stop/failure invalidates borrowed data.
 * Stop wipes all message bytes; only monotonic next_token survives. */
uint32_t cp_event_message_begin(CP_EVENT_MESSAGE*,uint32_t epoch);
uint32_t cp_event_message_feed(CP_EVENT_MESSAGE*,uint32_t epoch,const uint8_t*,uint32_t bytes,uint32_t*used,uint32_t now);
uint32_t cp_event_message_view(CP_EVENT_MESSAGE*,uint32_t epoch,const uint8_t**,CP_EVENT_MESSAGE_VIEW*,uint32_t*token,uint32_t now);
uint32_t cp_event_message_consume(CP_EVENT_MESSAGE*,uint32_t epoch,uint32_t token,uint32_t now);
uint32_t cp_event_message_tick(CP_EVENT_MESSAGE*,uint32_t epoch,uint32_t now);
uint32_t cp_event_message_eof(CP_EVENT_MESSAGE*,uint32_t epoch,uint32_t now);
void cp_event_message_stop(CP_EVENT_MESSAGE*);
#endif
