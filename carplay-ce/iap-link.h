/* SPDX-FileCopyrightText: 2025-2026 Lasse Heitgres
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)
 * Bounded CE C port of iap2-link. See LICENSE and NOTICE. */
#ifndef CP_IAP_LINK_H
#define CP_IAP_LINK_H
#include <stdint.h>
#define CP_IAP_WIRE 4096u
#define CP_IAP_DATA (CP_IAP_WIRE-10u)
#define CP_IAP_WINDOW 8u
#define CP_IAP_OUT 16u
#define CP_IAP_EVENTS 8u
#define CP_IAP_SESSIONS 8u
enum{CP_IAP_OK,CP_IAP_WAIT,CP_IAP_INVALID,CP_IAP_LIMIT,CP_IAP_DEAD,CP_IAP_STALE};
enum{CP_IAP_IDLE,CP_IAP_DETECT,CP_IAP_NEGOTIATE,CP_IAP_NORMAL,CP_IAP_STOPPED};
enum{CP_IAP_NO_REASON,CP_IAP_EOF,CP_IAP_NO_SUPPORT,CP_IAP_RESET,CP_IAP_RETRIES};
typedef struct{uint32_t window,wire,retransmit_ms,ack_ms,retries,max_ack,sequence,control_version;} CP_IAP_CONFIG;
typedef struct{uint32_t window,wire,retransmit_ms,ack_ms,retries,max_ack,count;uint8_t sessions[CP_IAP_SESSIONS][3];} CP_IAP_LSP;
typedef struct{uint32_t sequence,session,bytes,retries,deadline,used;uint8_t data[CP_IAP_DATA];} CP_IAP_PACKET;
typedef struct{uint32_t bytes;uint8_t data[CP_IAP_WIRE];} CP_IAP_OUTPUT;
typedef struct{uint32_t session,bytes;uint8_t data[CP_IAP_DATA];} CP_IAP_EVENT;
typedef struct{
 uint32_t magic,epoch,state,reason,now;CP_IAP_CONFIG config;CP_IAP_LSP peer;
 uint32_t sent,acked,received,last_ack,have_ack,have_syn,cumulative;
 uint32_t timer_on[4],deadline[4];
 uint32_t rx_mode,rx_count,rx_need,rx_control,rx_seq,rx_ack,rx_session,last_byte;
 uint32_t tx_head,tx_count,out_read,out_write,event_read,event_write;
 uint32_t bad_frames,duplicates,retransmissions,rejected_acks;
 uint8_t rx[CP_IAP_WIRE];CP_IAP_PACKET tx[CP_IAP_WINDOW],reorder[CP_IAP_WINDOW];
 CP_IAP_OUTPUT output[CP_IAP_OUT];CP_IAP_EVENT events[CP_IAP_EVENTS];
} CP_IAP_LINK;
void cp_iap_defaults(CP_IAP_CONFIG*);
/* Initially zeroed, or a retired IDLE/STOPPED context. Never reset a live link.
 * One owner serializes all calls; no allocations, OS calls or borrowed spans.
 * Epoch must match every producer call. Time is monotonic uint32 milliseconds.
 * Payload/copy-out buffers do not overlap the context. Terminal states discard
 * unsent output/events; the transport owner must retire already-pulled IO. */
uint32_t cp_iap_init(CP_IAP_LINK*,const CP_IAP_CONFIG*,uint32_t epoch);
uint32_t cp_iap_start(CP_IAP_LINK*,uint32_t epoch,int initiate,uint32_t now);
uint32_t cp_iap_feed(CP_IAP_LINK*,uint32_t epoch,const uint8_t*,uint32_t bytes,uint32_t now,uint32_t*consumed);
uint32_t cp_iap_tick(CP_IAP_LINK*,uint32_t epoch,uint32_t now);
uint32_t cp_iap_send(CP_IAP_LINK*,uint32_t epoch,uint8_t session,const uint8_t*,uint32_t bytes,uint32_t now);
uint32_t cp_iap_output(CP_IAP_LINK*,uint8_t*,uint32_t capacity,uint32_t*bytes);
/* Session is the wire ID; EA data retains its two-byte stream ID. Session
 * payload interpretation/authentication belongs to the higher control layer. */
uint32_t cp_iap_event(CP_IAP_LINK*,uint8_t*session,uint8_t*,uint32_t capacity,uint32_t*bytes);
uint32_t cp_iap_writable(const CP_IAP_LINK*);
void cp_iap_eof(CP_IAP_LINK*,uint32_t epoch);
const char*cp_iap_legal_notice(void);
#endif
