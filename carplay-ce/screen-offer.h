/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_SCREEN_OFFER_H
#define CP_SCREEN_OFFER_H
#include "bplist-view.h"
#include "control-channel.h"
#include "screen-stream.h"
#define CP_SCREEN_IDS 32u
typedef struct {uint32_t type,id_bytes;uint8_t id[96];} CP_SCREEN_OFFER;
typedef struct {uint32_t bytes;uint8_t id[96];} CP_SCREEN_ID;
typedef struct {const CP_CONTROL_CHANNEL*control;uint32_t epoch,active,used;uint8_t fingerprint[64];CP_SCREEN_ID ids[CP_SCREEN_IDS];} CP_SCREEN_IDS_OWNER;
/* Single main-screen offer (type 110), explicit printable ASCII or exact
 * nonnegative integer streamConnectionID. Unknown extra fields are validated
 * but ignored. Unsupported/multiple streams reject the whole offer. */
uint32_t cp_screen_offer(CP_BP_VIEW*,const uint8_t*,uint32_t bytes,CP_SCREEN_OFFER*);
/* Bind only after full M4 response commit and cipher key claim. The control
 * owner must remain alive and serialized on this same thread. No shared secret
 * is copied. Fingerprint + nonsecret ID reservations survive stop/rebegin for
 * the same control secret; retain this ledger for at least the control lifetime.
 * A fresh verified secret resets reservations. No sockets/RTSP routes opened. */
uint32_t cp_screen_ids_begin(CP_SCREEN_IDS_OWNER*,const CP_CONTROL_CHANNEL*,uint32_t epoch);
/* Reserve BEFORE allocating listeners/decoders. Never unreserve on later setup
 * failure: retry with a new ID. Replayed ID fails before key derivation. Output
 * buffers are caller-owned/disjoint; all errors wipe offer/key output. */
uint32_t cp_screen_ids_prepare(CP_SCREEN_IDS_OWNER*,CP_BP_VIEW*,const uint8_t*,uint32_t bytes,CP_SCREEN_OFFER*,uint8_t key[32]);
void cp_screen_ids_stop(CP_SCREEN_IDS_OWNER*);
#endif
