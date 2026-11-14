/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI pair_verify.rs by Lasse Heitgres; see LICENSE/NOTICE. */
#ifndef CP_PAIR_VERIFY_H
#define CP_PAIR_VERIFY_H
#include "tlv8.h"
#include "crypto.h"
enum {CP_PV_OK,CP_PV_WAIT,CP_PV_INVALID,CP_PV_STALE,CP_PV_AUTH,CP_PV_TIMEOUT,CP_PV_LIMIT};
enum {CP_PV_OFF,CP_PV_READY,CP_PV_M3,CP_PV_REPLY4,CP_PV_VERIFIED,CP_PV_FAILED,CP_PV_CLAIMED};
typedef struct {uint32_t id_bytes;uint8_t id[96],seed[32];} CP_PAIR_IDENTITY;
typedef uint32_t (*CP_PAIR_RANDOM)(void*,uint8_t*out,uint32_t bytes);
typedef uint32_t (*CP_PAIR_LOOKUP)(void*,const uint8_t*id,uint32_t bytes,uint8_t public_key[32]);
typedef struct {
 uint32_t epoch,state,error,deadline,next_token,token,output_bytes,transcript_bytes,controller_bytes;
 uint8_t own[32],peer[32],shared[32],encrypt_key[32],read_key[32],write_key[32],controller[96];
 CP_TLV8 scratch;uint8_t plain[8192],sealed[512],signed_data[256],output[512],transcript[17000];
} CP_PAIR_VERIFY;
/* One serialized owner, context initially zeroed and allocated outside a small
 * CE stack. Callbacks are synchronous, return zero on success, retain nothing.
 * Random MUST supply fresh cryptographic entropy or fail; lookup MUST return
 * only a controller key authorized by a separately persisted pairing record.
 * The identity is needed for M1; no callback/identity pointer is retained.
 * Inputs must not overlap the context. No real pairing enrollment is provided. */
uint32_t cp_pair_verify_begin(CP_PAIR_VERIFY*,uint32_t epoch,uint32_t now);
uint32_t cp_pair_verify_handle(CP_PAIR_VERIFY*,uint32_t epoch,const uint8_t*,uint32_t bytes,const CP_PAIR_IDENTITY*,CP_PAIR_RANDOM,CP_PAIR_LOOKUP,void*user,uint32_t now);
uint32_t cp_pair_verify_output(CP_PAIR_VERIFY*,uint32_t epoch,const uint8_t**,uint32_t*bytes,uint32_t*token,uint32_t now);
/* Commit only after all plaintext M2/M4 response bytes have been sent. Keys
 * become available only after the matching M4 commit. This is not a USB/RTSP
 * delivery implementation; its caller must maintain that exact boundary. */
uint32_t cp_pair_verify_sent(CP_PAIR_VERIFY*,uint32_t epoch,uint32_t token,uint32_t now);
uint32_t cp_pair_verify_keys(CP_PAIR_VERIFY*,uint32_t epoch,uint8_t read[32],uint8_t write[32]);
/* One-time transfer to a connection cipher. Erases the pairing owner's control
 * keys and disables further exports/restarts; transcript/shared secret remain
 * for later mutual-authentication proofs until stop. A new cipher after failure
 * requires a new handshake, never the same keys with reset record counters. */
uint32_t cp_pair_verify_claim_keys(CP_PAIR_VERIFY*,uint32_t epoch,uint8_t read[32],uint8_t write[32]);
uint32_t cp_pair_verify_tick(CP_PAIR_VERIFY*,uint32_t now);
/* Erases all secrets/output/transcript; preserves only monotonic token counter. */
void cp_pair_verify_stop(CP_PAIR_VERIFY*);
#endif
