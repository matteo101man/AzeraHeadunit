/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_RTSP_IP6_H
#define CP_RTSP_IP6_H
#include "rtsp.h"
#include "ip6.h"
#define CP_RTSP_CLOSED 6u
typedef struct{
 const uint32_t*lease;uint32_t epoch,generation,slot,active,owned,error,next_token,token,taken,deadline,closing,now;
 uint32_t rx_bytes,rx_offset,tx_offset,requests,responses,received,sent;
 CP_RTSP_STREAM stream;CP_RTSP_BUILD output;uint8_t rx[1024];
} CP_RTSP_IP6;
/* Single network owner; bind only an already accepted TCP slot. This consumes
 * that connection's read/write/close ownership, not its listener. Increment
 * the lease before replacing the backend or reusing its slot. Initialize only zeroed/retired
 * storage. An epoch identifies the accepted connection, not a pairing grant. */
uint32_t cp_rtsp_ip6_begin(CP_RTSP_IP6*,uint32_t epoch,uint32_t slot,const uint32_t*lease);
/* Four bounded passes. OK/WAIT are live, CLOSED is orderly peer EOF and close,
 * other results terminal. Partial-input and backend/output waits are bounded.
 * No new request is consumed until its predecessor's response is fully queued. */
uint32_t cp_rtsp_ip6_step(CP_RTSP_IP6*,uint32_t now);
/* Take once per request. The borrowed immutable frame lives until completion,
 * stop or lease loss; async backends use epoch/token and must cancel on stop. */
uint32_t cp_rtsp_ip6_request(CP_RTSP_IP6*,const uint8_t**,uint32_t*bytes,uint32_t*token);
uint32_t cp_rtsp_ip6_complete(CP_RTSP_IP6*,uint32_t epoch,uint32_t token,uint32_t status,const CP_RTSP_FIELD*,uint32_t fields,const uint8_t*body,uint32_t bytes,uint32_t now);
/* Erases owned wire buffers/references and aborts only this network generation's
 * accepted connection. Does not close the listening socket or USB device. */
void cp_rtsp_ip6_stop(CP_RTSP_IP6*);
#endif
