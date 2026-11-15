/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AZPC_CHANNEL_H
#define AZPC_CHANNEL_H
#include <stdint.h>
#define AZPC_FRAME_MAX 32768u
typedef struct {uint8_t tx[32],rx[32];uint64_t sent,received;uint32_t ready;} AZPC_CHANNEL;
/* Owner supplies a fresh cryptographic 32-byte nonce per connection and a
 * random, locally provisioned 32-byte pairing key. Never use a human PIN.
 * Transcript = "AZPC0001" || CE nonce || PC nonce. PC proves possession first,
 * CE proves the other role second. Distinct HKDF traffic keys prevent reflection.
 * All buffers disjoint. Open output has AZPC_FRAME_MAX writable bytes; seal
 * output has AZPC_FRAME_MAX+28. Any invalid frame retires this session. */
uint32_t azpc_proof(uint8_t out[64],const uint8_t key[32],const uint8_t transcript[72],uint32_t pc);
uint32_t azpc_channel_begin(AZPC_CHANNEL*,const uint8_t key[32],const uint8_t transcript[72],const uint8_t proof[64],uint32_t pc);
uint32_t azpc_seal(AZPC_CHANNEL*,uint8_t*out,uint32_t*out_bytes,const uint8_t*plain,uint32_t bytes);
uint32_t azpc_open(AZPC_CHANNEL*,uint8_t*out,uint32_t*out_bytes,const uint8_t*frame,uint32_t bytes);
void azpc_channel_stop(AZPC_CHANNEL*);
#endif
