/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI pair_setup.rs by Lasse Heitgres; see LICENSE/NOTICE. */
#ifndef CP_PAIR_SETUP_H
#define CP_PAIR_SETUP_H
#include "pair-verify.h"
#include "srp.h"
enum {CP_PS_OK,CP_PS_WAIT,CP_PS_INVALID,CP_PS_STALE,CP_PS_AUTH,CP_PS_TIMEOUT,CP_PS_LIMIT,CP_PS_IO};
enum {CP_PS_OFF,CP_PS_READY,CP_PS_REPLY2,CP_PS_M3,CP_PS_REPLY4,CP_PS_M5,CP_PS_REPLY6,CP_PS_COMPLETE,CP_PS_CLAIMED,CP_PS_FAILED};
typedef uint32_t (*CP_PAIR_SAVE)(void*,const uint8_t*id,uint32_t bytes,const uint8_t public_key[32]);
typedef struct {const CP_PAIR_IDENTITY*identity;const uint8_t*code;uint32_t code_bytes;CP_PAIR_RANDOM random;CP_PAIR_SAVE save;void*user;} CP_SETUP_CONFIG;
typedef struct {
 uint32_t epoch,state,error,deadline,next_token,token,output_bytes,code_bytes,controller_bytes;
 CP_PAIR_IDENTITY identity;uint8_t code[64];CP_PAIR_RANDOM random;CP_PAIR_SAVE save;void*user;
 CP_SRP srp;CP_TLV8 scratch;
 uint8_t session_key[64],encrypt_key[32],plain[8192],sealed[512],signed_data[256],signature[64],accessory_public[32],controller[96],controller_key[32],output[512];
} CP_PAIR_SETUP;
/* Standard persistent M1..M6 enrollment only. No transient/unauthenticated
 * control-key upgrade or MFi4 envelope. Caller must authorize an enrollment
 * window, rate-limit attempts, own deadlines/transport, and run on a worker.
 * Begin copies identity/code; callbacks/user must outlive this exchange.
 * Save must return zero ONLY after durable enrollment (e.g. cp_store_enroll).
 * Failed save never emits a successful M6. An uncertain write requires store
 * reload before reuse. A persisted controller remains enrolled if M6 is lost.
 * Zeroed/retired context; all input/output storage disjoint from this owner.
 * No callbacks retain borrowed input/output. Allocate outside small CE stacks. */
uint32_t cp_setup_begin(CP_PAIR_SETUP*,uint32_t epoch,const CP_SETUP_CONFIG*,uint32_t now);
uint32_t cp_setup_handle(CP_PAIR_SETUP*,uint32_t epoch,const uint8_t*,uint32_t bytes,uint32_t now);
uint32_t cp_setup_output(CP_PAIR_SETUP*,uint32_t epoch,const uint8_t**,uint32_t*bytes,uint32_t*token,uint32_t now);
/* Commit only after ALL corresponding response bytes, including a containing
 * RTSP header, have been sent. Partial writes retain the same output/token.
 * Handle returns WAIT while output is pending, so pipelined input stays owned
 * by its caller. Completion/key claim requires a matching full M6 commit. */
uint32_t cp_setup_sent(CP_PAIR_SETUP*,uint32_t epoch,uint32_t token,uint32_t now);
/* One-time SRP key transfer for a later authenticated session owner; this is
 * NOT a control cipher activation. Call within 10s of M6 commit. */
uint32_t cp_setup_claim(CP_PAIR_SETUP*,uint32_t epoch,uint8_t key[64],uint32_t now);
uint32_t cp_setup_tick(CP_PAIR_SETUP*,uint32_t now);
/* Wipes all secrets, callbacks and wire bytes; preserves monotonic token only. */
void cp_setup_stop(CP_PAIR_SETUP*);
#endif
