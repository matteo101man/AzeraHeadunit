/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI control_cipher.rs by Lasse Heitgres; see LICENSE/NOTICE. */
#ifndef CP_CONTROL_CIPHER_H
#define CP_CONTROL_CIPHER_H
#include "crypto.h"
#include "pair-verify.h"
enum {CP_CIPHER_OK,CP_CIPHER_WAIT,CP_CIPHER_INVALID,CP_CIPHER_STALE,CP_CIPHER_AUTH,CP_CIPHER_TIMEOUT,CP_CIPHER_LIMIT};
#define CP_CIPHER_RX_MAX 65535u
#define CP_CIPHER_TX_MAX 16384u
typedef struct {
 uint64_t read_counter,write_counter;
 uint32_t epoch,active,error,next_token,rx_token,tx_token,rx_have,rx_need,rx_ready,plain_bytes,tx_bytes,tx_offset,rx_deadline,tx_deadline,read_exhausted,write_exhausted,input_closed;
 uint8_t read_key[32],write_key[32],wire[CP_CIPHER_RX_MAX+18],plain[CP_CIPHER_RX_MAX],output[CP_CIPHER_TX_MAX+18];
} CP_CONTROL_CIPHER;
/* Single connection owner, initially zeroed/retired context, allocated outside
 * a small CE stack. Epoch identifies the TCP connection; caller filters network
 * generation changes and stops before slot reuse. Inputs/outputs must not alias
 * the context. Borrowed views are valid only until consume/advance/stop/failure.
 * Fixed keys are copied, never generated or retained by pointer. The raw begin
 * API requires fresh connection keys; never restart it with a previously used
 * key pair. Production pairing uses the one-time from_pair handoff below.
 * Incoming records support the complete unsigned 16-bit length range; outgoing
 * chunks are at most 16 KiB, matching the reference encoder. */
uint32_t cp_cipher_begin(CP_CONTROL_CIPHER*,uint32_t epoch,const uint8_t read[32],const uint8_t write[32]);
/* Refuses until pair-verify's M4 sent token has been committed; copies keys and
 * wipes local handoff copies and the pairing owner's key copies. A second
 * handoff from that handshake is refused, even after cipher failure/stop.
 * Does not retire the pairing transcript. */
uint32_t cp_cipher_from_pair(CP_CONTROL_CIPHER*,CP_PAIR_VERIFY*,uint32_t epoch);
/* Consumes only through one authenticated record. Retain the unread suffix and
 * retry after plaintext is consumed. An empty record is still a ready record.
 * Partial input expires after 8s; ready/plain or queued output after 10s. */
uint32_t cp_cipher_feed(CP_CONTROL_CIPHER*,uint32_t epoch,const uint8_t*,uint32_t bytes,uint32_t*consumed,uint32_t now);
uint32_t cp_cipher_plain(CP_CONTROL_CIPHER*,uint32_t epoch,const uint8_t**,uint32_t*bytes,uint32_t*token,uint32_t now);
uint32_t cp_cipher_consume(CP_CONTROL_CIPHER*,uint32_t epoch,uint32_t token,uint32_t now);
/* One retained output record. Seal returns WAIT while its predecessor is
 * pending. Advance acknowledges only bytes copied into the network's owned
 * send queue; it cannot skip bytes or complete a stale record. */
uint32_t cp_cipher_seal(CP_CONTROL_CIPHER*,uint32_t epoch,const uint8_t*,uint32_t bytes,uint32_t now);
uint32_t cp_cipher_output(CP_CONTROL_CIPHER*,uint32_t epoch,const uint8_t**,uint32_t*bytes,uint32_t*token,uint32_t now);
uint32_t cp_cipher_advance(CP_CONTROL_CIPHER*,uint32_t epoch,uint32_t token,uint32_t bytes,uint32_t now);
/* EOF refuses a truncated encrypted frame, but allows an authenticated pending
 * record to drain and permits half-close responses. Call stop after draining. */
uint32_t cp_cipher_eof(CP_CONTROL_CIPHER*,uint32_t epoch,uint32_t now);
uint32_t cp_cipher_tick(CP_CONTROL_CIPHER*,uint32_t now);
/* All keys/plaintext/wire buffers are erased; only next_token is preserved. */
void cp_cipher_stop(CP_CONTROL_CIPHER*);
#endif
