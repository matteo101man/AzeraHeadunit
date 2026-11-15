/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_SCREEN_SETUP_H
#define CP_SCREEN_SETUP_H
#include "screen-offer.h"
#include "screen-stream-ip6.h"
typedef struct {uint32_t listener,slot,control_slot,port;const uint32_t*lease;uint8_t*body,*plain;uint32_t capacity;} CP_SCREEN_SETUP_CONFIG;
typedef struct {
 CP_CONTROL_CHANNEL*control;CP_SCREEN_SETUP_CONFIG config;
 uint32_t epoch,generation,bound,opened,prepared,committed,started,closing,final,error,next_token,token,deadline;
 uint8_t key[32],peer[16];CP_SCREEN_IDS_OWNER ids;CP_BP_VIEW parser;CP_SCREEN_IP6 stream;
} CP_SCREEN_SETUP;
/* One network/control/consumer thread. Initially zeroed context, no heap.
 * Bind before control input. Caller retains this context/ledger through the
 * control lifetime; payload buffers, lease and config remain valid through
 * final cleanup. The control's info_build is synchronous reply scratch.
 * No capability advertisement, session timing/events, audio or decoder here.
 * A DMA/asynchronous consumer must quiesce before teardown/control stop.
 * Stop withdraws media immediately, but a failed unlisten retains ownership.
 * Keep stepping until final cleanup retires; never free while opened/closing.
 * Increment the lease before slot reuse; stale cleanup never touches new IO. */
uint32_t cp_screen_setup_bind(CP_SCREEN_SETUP*,CP_CONTROL_CHANNEL*,uint32_t epoch,const CP_SCREEN_SETUP_CONFIG*);
/* Composite session owner: initialize the same backend before any control
 * input, without installing its callbacks. Caller installs its own router,
 * retains returned static ops and forwards stop/commit/teardown correctly. */
uint32_t cp_screen_setup_attach(CP_SCREEN_SETUP*,CP_CONTROL_CHANNEL*,uint32_t epoch,const CP_SCREEN_SETUP_CONFIG*,const CP_CHANNEL_MEDIA**ops);
uint32_t cp_screen_setup_step(CP_SCREEN_SETUP*,uint32_t now);
uint32_t cp_screen_setup_output(CP_SCREEN_SETUP*,const uint8_t**,uint32_t*bytes,uint32_t*token,uint32_t now);
uint32_t cp_screen_setup_consume(CP_SCREEN_SETUP*,uint32_t token,uint32_t now);
void cp_screen_setup_stop(CP_SCREEN_SETUP*);
#endif
