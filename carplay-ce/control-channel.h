/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI control.rs/pair_verify.rs by Lasse Heitgres; see LICENSE/NOTICE. */
#ifndef CP_CONTROL_CHANNEL_H
#define CP_CONTROL_CHANNEL_H
#include "rtsp.h"
#include "receiver-info.h"
#include "control-cipher.h"
#include "pair-setup.h"
enum {CP_CHANNEL_OK,CP_CHANNEL_WAIT,CP_CHANNEL_INVALID,CP_CHANNEL_STALE,CP_CHANNEL_AUTH,CP_CHANNEL_TIMEOUT,CP_CHANNEL_LIMIT,CP_CHANNEL_CLOSED};
typedef struct {
 const CP_RECEIVER_INFO*info;const CP_PAIR_IDENTITY*identity;
 CP_PAIR_RANDOM random;CP_PAIR_LOOKUP lookup;void*user;
} CP_CHANNEL_CONFIG;

/* Optional worker-owned admission callback, invoked only for a new plaintext
 * POST /pair-setup. Zero fills a valid config; rejection sends 470 without SRP.
 * Config/callback user storage remains owned by the caller through stop. */
typedef uint32_t (*CP_CHANNEL_ENROLL_GATE)(void*,uint32_t epoch,uint32_t now,CP_SETUP_CONFIG*);
/* Synchronous owned /info encoder. Caller storage remains immutable/owned
 * through stop; callback must not reenter the channel or retain builder views. */
typedef uint32_t (*CP_CHANNEL_INFO_ENCODE)(CP_BP_BUILD*,const CP_RECEIVER_INFO*,void*);
/* Optional serialized media backend. Prepare borrows request bytes only during
 * the call and returns an owned reply view copied before dispatch returns.
 * 200 requires a nonzero cookie, committed only after the complete encrypted
 * RTSP reply enters the transport queue. Stop must withdraw authority and keep
 * any retryable cleanup owned outside this context; callbacks must not reenter
 * the control channel. All storage lives through stop. Default: no backend. */
typedef struct {
 uint32_t (*prepare)(void*,uint32_t,const uint8_t*,uint32_t,uint32_t,const uint8_t**,uint32_t*,uint32_t*);
 uint32_t (*commit)(void*,uint32_t,uint32_t,uint32_t);
 uint32_t (*teardown)(void*,uint32_t,const uint8_t*,uint32_t,uint32_t);
 void (*stop)(void*);
 /* Optional RECORD prepare, same cookie/commit contract, empty reply allowed.
  * Omitted callback retains unsupported behavior; never called unpaired. */
 uint32_t (*record)(void*,uint32_t,const uint8_t*,uint32_t,uint32_t,const uint8_t**,uint32_t*,uint32_t*);
} CP_CHANNEL_MEDIA;

typedef struct {
 uint32_t epoch,active,error,encrypted,input_closed,next_token,token,response_offset,deadline,pair_token,close_after_response,plain_offset,pending_plain,requests,responses,upgrades,has_identity,setup_token,enrollment_opened,enrollments;
 CP_PAIR_RANDOM random;CP_PAIR_LOOKUP lookup;void*user;
 CP_CHANNEL_ENROLL_GATE enroll_gate;void*enroll_user;
 const CP_CHANNEL_MEDIA*media;void*media_user;uint32_t media_token;
 CP_RECEIVER_INFO info;CP_PAIR_IDENTITY identity;
 CP_RTSP_STREAM stream;CP_RTSP_BUILD response;CP_PAIR_VERIFY pair;CP_CONTROL_CIPHER cipher;CP_BP_BUILD info_build;CP_PAIR_SETUP setup;
 CP_CHANNEL_INFO_ENCODE info_encode;void*info_user;
} CP_CONTROL_CHANNEL;
/* One connection owner. Config identity/info are copied; callbacks and user
 * storage must remain valid through stop. Allocate context outside a small CE
 * stack. Caller authenticates/owns its underlying accessory/network transport.
 * This core owns no sockets or USB handles. Enrollment is off by default.
 * Initially zeroed/retired storage. Inputs/out-parameter storage are disjoint
 * from this context. Returned wire views borrow it only until advance/stop.
 * No plaintext body, identity seed, callback pointer or key survives stop. */
uint32_t cp_channel_begin(CP_CONTROL_CHANNEL*,uint32_t epoch,const CP_CHANNEL_CONFIG*);
/* Install once, before any input, pairing or pending reply. */
uint32_t cp_channel_media_bind(CP_CONTROL_CHANNEL*,const CP_CHANNEL_MEDIA*,void*);
/* Optional explicit info policy, once before any input, pairing or output.
 * Default remains the control-only receiver-info encoder. Failed encoding
 * produces 500 with no old output; ordinary reply completion erases the builder. */
uint32_t cp_channel_info_bind(CP_CONTROL_CHANNEL*,CP_CHANNEL_INFO_ENCODE,void*);
/* Explicit caller-authorized enrollment window, at most once per connection.
 * Call before any pending input/output or pair verification. Identity must
 * match the connection identity; save must persist to the store used by lookup.
 * Config is copied by setup; its callback/user lifetime follows pair-setup.h.
 * Caller supplies enrollment policy/rate limiting and worker scheduling.
 * M6 persistence precedes output. Full plaintext RTSP M6 commit erases the
 * setup owner and permits normal pair verification, never a cipher upgrade. */
uint32_t cp_channel_enroll(CP_CONTROL_CHANNEL*,uint32_t epoch,const CP_SETUP_CONFIG*,uint32_t now);
/* Install before input/output; mutually exclusive with manual enrollment.
 * Trusted-phone pair verification does not invoke or consume this gate. */
uint32_t cp_channel_enroll_gate(CP_CONTROL_CHANNEL*,uint32_t epoch,CP_CHANNEL_ENROLL_GATE,void*);
/* Exact consumed prefix. Preserve raw suffix after each request; WAIT with zero
 * consumed is backpressure while output is pending. Feed zero bytes to process
 * previously authenticated pipelined plaintext after output has drained.
 * At most four cipher records are processed per call. */
uint32_t cp_channel_feed(CP_CONTROL_CHANNEL*,uint32_t epoch,const uint8_t*,uint32_t bytes,uint32_t*consumed,uint32_t now);
uint32_t cp_channel_output(CP_CONTROL_CHANNEL*,uint32_t epoch,const uint8_t**,uint32_t*bytes,uint32_t*token,uint32_t now);
/* Acknowledge only wire bytes copied into the network's owned send queue.
 * Full M4 RTSP reply completion commits pairing, claims keys once, and enables
 * encryption before any unread raw suffix is consumed. Never commit just the
 * TLV body or a partially written RTSP header. */
uint32_t cp_channel_advance(CP_CONTROL_CHANNEL*,uint32_t epoch,uint32_t token,uint32_t bytes,uint32_t now);
/* Call EOF only after every raw byte already read from TCP was offered through
 * feed (including any backpressured suffix). Pending responses drain first. */
uint32_t cp_channel_eof(CP_CONTROL_CHANNEL*,uint32_t epoch,uint32_t now);
uint32_t cp_channel_tick(CP_CONTROL_CHANNEL*,uint32_t now);
void cp_channel_stop(CP_CONTROL_CHANNEL*);
#endif
