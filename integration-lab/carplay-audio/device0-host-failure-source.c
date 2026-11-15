/* Private original-ROM probe. Synthetic keys and output lease; never deploy. */
/* SPDX-License-Identifier: GPL-3.0-or-later
 * LIVI audio packet layout, adapted to bounded native CE ownership. */
/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI audio stream/uplink by Lasse Heitgres; see LICENSE/NOTICE. */
#ifndef CP_AUDIO_STREAM_H
#define CP_AUDIO_STREAM_H
/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_CRYPTO_H
#define CP_CRYPTO_H
#include <stdint.h>
enum {CP_CRYPTO_OK,CP_CRYPTO_INVALID,CP_CRYPTO_AUTH};
#define CP_CRYPTO_MAX 65536u
/* Single-call primitives using pinned, unchanged Monocypher 4.0.3.
 * Each variable input is bounded to MAX bytes. Fixed outputs require their
 * stated size. No input may overlap an output. Caller supplies real entropy
 * for secret keys/seeds; this module provides neither RNG nor pairing state.
 * Secrets, signatures and public keys are raw bytes; Ed25519 uses SHA-512.
 * Fixed outputs are erased on error; seed inputs are never modified. */
uint32_t cp_crypto_sha512(uint8_t out[64],const uint8_t*,uint32_t bytes);
uint32_t cp_crypto_hmac(uint8_t out[64],const uint8_t*key,uint32_t key_bytes,const uint8_t*,uint32_t bytes);
uint32_t cp_crypto_hkdf32(uint8_t out[32],const uint8_t*secret,uint32_t secret_bytes,const uint8_t*salt,uint32_t salt_bytes,const uint8_t*info,uint32_t info_bytes);
uint32_t cp_crypto_x_public(uint8_t out[32],const uint8_t secret[32]);
uint32_t cp_crypto_x_shared(uint8_t out[32],const uint8_t secret[32],const uint8_t peer[32]);
uint32_t cp_crypto_ed_public(uint8_t out[32],const uint8_t seed[32]);
uint32_t cp_crypto_ed_sign(uint8_t out[64],const uint8_t seed[32],const uint8_t*,uint32_t bytes);
uint32_t cp_crypto_ed_verify(const uint8_t signature[64],const uint8_t public_key[32],const uint8_t*,uint32_t bytes);
/* RFC 8439 IETF nonce (12 bytes), detached AD, output ciphertext || 16-byte tag.
 * Destination capacity <= MAX+16, allocated and writable in full. Every call
 * erases that capacity first, and reports zero output length on failure.
 * Open never exposes unauthenticated plaintext. Nonces must not repeat with a
 * key. A fresh backend context per call avoids the stream API's rekeying. */
uint32_t cp_crypto_seal(uint8_t*out,uint32_t capacity,uint32_t*out_bytes,const uint8_t key[32],const uint8_t nonce[12],const uint8_t*ad,uint32_t ad_bytes,const uint8_t*plain,uint32_t bytes);
uint32_t cp_crypto_open(uint8_t*out,uint32_t capacity,uint32_t*out_bytes,const uint8_t key[32],const uint8_t nonce[12],const uint8_t*ad,uint32_t ad_bytes,const uint8_t*sealed,uint32_t bytes);
void cp_crypto_wipe(void*,uint32_t bytes);
#endif

#define CP_AUDIO_HEADER 12u
#define CP_AUDIO_TAIL 24u
#define CP_AUDIO_MAX 8192u
#define CP_AUDIO_FRESH_MS 250u
enum {CP_AUDIO_OK,CP_AUDIO_WAIT,CP_AUDIO_INVALID,CP_AUDIO_STALE,CP_AUDIO_AUTH,CP_AUDIO_TIMEOUT,CP_AUDIO_LIMIT,CP_AUDIO_CLOSED,CP_AUDIO_REPLAY};
typedef struct {
 uint32_t epoch,active,next_token,token,ready,bytes,sample,ssrc,sequence,payload_type,capacity,at,seen;
 uint64_t high,window,nonce;
 uint32_t tx_sequence,tx_sample;
 uint8_t read_key[32],write_key[32];uint8_t*plain;
} CP_AUDIO_STREAM;
/* Serialized UDP owner, initially zeroed. Distinct output/input stream keys;
 * use fresh stream IDs per paired session. Stop cannot authorize key reuse.
 * Exact 12-byte RTP headers only; no clear-payload compatibility fallback.
 * AAD authenticates timestamp and SSRC, not the first four header bytes.
 * Payload type is validated structurally; RTP sequence is only advisory.
 * The authenticated nonce has a 64-packet replay/reordering window.
 * One caller-owned plaintext buffer; consume before receiving another packet.
 * Unconsumed output expires after 250ms without resetting keys or replay state.
 * No socket, codec, jitter/playout scheduling, RTSP or device ownership here. */
uint32_t cp_audio_keys(uint8_t out[64],const uint8_t shared[32],const uint8_t*id,uint32_t bytes);
uint32_t cp_audio_begin(CP_AUDIO_STREAM*,uint32_t epoch,const uint8_t keys[64],uint32_t payload_type,uint8_t*plain,uint32_t capacity);
uint32_t cp_audio_receive(CP_AUDIO_STREAM*,uint32_t epoch,const uint8_t*packet,uint32_t bytes,uint32_t now);
uint32_t cp_audio_output(CP_AUDIO_STREAM*,uint32_t epoch,const uint8_t**,uint32_t*bytes,uint32_t*token,uint32_t now);
uint32_t cp_audio_consume(CP_AUDIO_STREAM*,uint32_t epoch,uint32_t token,uint32_t now);
uint32_t cp_audio_tick(CP_AUDIO_STREAM*,uint32_t now);
/* Caller supplies wire-format encoded payload and samples per channel. A
 * successful seal consumes a nonce even if UDP later drops the packet. Retain
 * that packet across transport WAIT; never seal it again as a retry. RTP's
 * 16/32-bit counters wrap normally; the 64-bit crypto nonce never wraps.
 * Out parameters and packet/payload must be disjoint from the owner/buffer. */
uint32_t cp_audio_seal(CP_AUDIO_STREAM*,uint32_t epoch,uint8_t*packet,uint32_t capacity,uint32_t*bytes,const uint8_t*payload,uint32_t payload_bytes,uint32_t samples);
/* S16LE <-> S16BE; exact in-place conversion or disjoint buffers. Stereo stays
 * interleaved. Odd byte counts and partial overlap are rejected unchanged. */
uint32_t cp_audio_pcm16(uint8_t*out,const uint8_t*in,uint32_t bytes);
void cp_audio_stop(CP_AUDIO_STREAM*);
#endif

static int audio_span(const void*p,uint32_t n){return p&&(uintptr_t)p<=UINTPTR_MAX-n;}
static int audio_overlap(const void*a,uint32_t an,const void*b,uint32_t bn){return an&&bn&&(uintptr_t)a<(uintptr_t)b+bn&&(uintptr_t)b<(uintptr_t)a+an;}
static void audio_copy(uint8_t*d,const uint8_t*s,uint32_t n){uint32_t i;for(i=0;i<n;i++)d[i]=s[i];}
static uint32_t audio_be32(const uint8_t*p){return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];}
static void audio_put32(uint8_t*p,uint32_t v){p[0]=(uint8_t)(v>>24);p[1]=(uint8_t)(v>>16);p[2]=(uint8_t)(v>>8);p[3]=(uint8_t)v;}
static int audio_current(const CP_AUDIO_STREAM*c,uint32_t e){return c&&e&&c->active&&c->epoch==e;}
static int audio_external(const CP_AUDIO_STREAM*c,const void*p,uint32_t n){return audio_span(p,n)&&!audio_overlap(p,n,c,sizeof(*c))&&!audio_overlap(p,n,c->plain,c->capacity);}
static void audio_clear(CP_AUDIO_STREAM*c){cp_crypto_wipe(c->plain,c->capacity);c->ready=c->bytes=c->sample=c->ssrc=c->sequence=c->token=c->at=0;}
void cp_audio_stop(CP_AUDIO_STREAM*c){uint32_t token;if(!c)return;token=c->next_token;if(c->active&&c->capacity&&c->capacity<=CP_AUDIO_MAX)cp_crypto_wipe(c->plain,c->capacity);cp_crypto_wipe(c,sizeof(*c));c->next_token=token;}
uint32_t cp_audio_keys(uint8_t*out,const uint8_t*shared,const uint8_t*id,uint32_t n){uint8_t salt[111];uint32_t i,r;static const uint8_t prefix[]="DataStream-Salt",read[]="DataStream-Output-Encryption-Key",write[]="DataStream-Input-Encryption-Key";
 if(!audio_span(out,64)||!audio_span(shared,32)||!n||n>96||!audio_span(id,n)||audio_overlap(out,64,shared,32)||audio_overlap(out,64,id,n))return CP_AUDIO_INVALID;
 cp_crypto_wipe(out,64);for(i=0;i<n;i++)if(id[i]<32||id[i]>126)return CP_AUDIO_INVALID;
 audio_copy(salt,prefix,15);audio_copy(salt+15,id,n);r=cp_crypto_hkdf32(out,shared,32,salt,15+n,read,sizeof(read)-1);if(!r)r=cp_crypto_hkdf32(out+32,shared,32,salt,15+n,write,sizeof(write)-1);cp_crypto_wipe(salt,sizeof salt);if(r){cp_crypto_wipe(out,64);return CP_AUDIO_INVALID;}return 0;
}
uint32_t cp_audio_begin(CP_AUDIO_STREAM*c,uint32_t epoch,const uint8_t*keys,uint32_t pt,uint8_t*plain,uint32_t cap){
 if(!c||c->active||!epoch||pt>127||!cap||cap>CP_AUDIO_MAX||!audio_span(plain,cap)||!audio_span(keys,64)||audio_overlap(c,sizeof(*c),keys,64)||audio_overlap(c,sizeof(*c),plain,cap)||audio_overlap(keys,64,plain,cap))return CP_AUDIO_INVALID;
 if(c->next_token==UINT32_MAX)return CP_AUDIO_LIMIT;cp_audio_stop(c);c->epoch=epoch;c->payload_type=pt;c->capacity=cap;c->plain=plain;audio_copy(c->read_key,keys,32);audio_copy(c->write_key,keys+32,32);cp_crypto_wipe(plain,cap);c->active=1;return 0;
}
uint32_t cp_audio_tick(CP_AUDIO_STREAM*c,uint32_t now){if(!c||!c->active)return CP_AUDIO_CLOSED;if(c->ready&&(uint32_t)(now-c->at)>=CP_AUDIO_FRESH_MS){audio_clear(c);return CP_AUDIO_TIMEOUT;}return 0;}
uint32_t cp_audio_receive(CP_AUDIO_STREAM*c,uint32_t epoch,const uint8_t*p,uint32_t n,uint32_t now){uint8_t nonce[12]={0};uint64_t v=0,d;uint32_t i,r,bytes;
 if(!audio_current(c,epoch))return CP_AUDIO_STALE;r=cp_audio_tick(c,now);if(r)return r;if(c->ready)return CP_AUDIO_WAIT;
 if(n<CP_AUDIO_HEADER+CP_AUDIO_TAIL||n>c->capacity+CP_AUDIO_HEADER+CP_AUDIO_TAIL||!audio_span(p,n)||audio_overlap(p,n,c,sizeof(*c))||audio_overlap(p,n,c->plain,c->capacity))return CP_AUDIO_INVALID;
 if(p[0]!=0x80||(p[1]&127)!=c->payload_type)return CP_AUDIO_INVALID;
 for(i=0;i<8;i++)v|=(uint64_t)p[n-8+i]<<(i*8);
 if(c->seen&&v<=c->high){d=c->high-v;if(d>=64||(c->window&((uint64_t)1<<d)))return CP_AUDIO_REPLAY;}
 if(c->next_token==UINT32_MAX)return CP_AUDIO_LIMIT;
 audio_copy(nonce+4,p+n-8,8);r=cp_crypto_open(c->plain,c->capacity,&bytes,c->read_key,nonce,p+4,8,p+12,n-20);cp_crypto_wipe(nonce,sizeof nonce);if(r)return CP_AUDIO_AUTH;
 if(!c->seen){c->seen=1;c->high=v;c->window=1;}else if(v>c->high){d=v-c->high;c->window=d>=64?1:(c->window<<d)|1;c->high=v;}else c->window|=(uint64_t)1<<(c->high-v);
 c->sample=audio_be32(p+4);c->ssrc=audio_be32(p+8);c->sequence=((uint32_t)p[2]<<8)|p[3];c->bytes=bytes;c->ready=1;c->token=++c->next_token;c->at=now;return 0;
}
uint32_t cp_audio_output(CP_AUDIO_STREAM*c,uint32_t epoch,const uint8_t**p,uint32_t*n,uint32_t*t,uint32_t now){uint32_t r;
 if(!audio_current(c,epoch))return CP_AUDIO_STALE;if(!audio_external(c,p,sizeof(*p))||!audio_external(c,n,4)||!audio_external(c,t,4)||audio_overlap(p,sizeof(*p),n,4)||audio_overlap(p,sizeof(*p),t,4)||audio_overlap(n,4,t,4))return CP_AUDIO_INVALID;r=cp_audio_tick(c,now);*p=0;*n=*t=0;if(r)return r;if(!c->ready)return CP_AUDIO_WAIT;*p=c->plain;*n=c->bytes;*t=c->token;return 0;
}
uint32_t cp_audio_consume(CP_AUDIO_STREAM*c,uint32_t epoch,uint32_t t,uint32_t now){uint32_t r;if(!audio_current(c,epoch))return CP_AUDIO_STALE;r=cp_audio_tick(c,now);if(r)return r;if(!c->ready||!t||t!=c->token)return CP_AUDIO_STALE;audio_clear(c);return 0;}
uint32_t cp_audio_seal(CP_AUDIO_STREAM*c,uint32_t epoch,uint8_t*out,uint32_t cap,uint32_t*n,const uint8_t*p,uint32_t bytes,uint32_t samples){uint8_t nonce[12]={0};uint32_t i,r,w;
 if(!audio_current(c,epoch))return CP_AUDIO_STALE;
 if(!audio_span(out,cap)||cap>CP_AUDIO_MAX+36||cap<36||!audio_span(n,4)||!audio_span(p,bytes)||!bytes||bytes>CP_AUDIO_MAX||bytes>cap-36||!samples||audio_overlap(out,cap,c,sizeof(*c))||audio_overlap(out,cap,c->plain,c->capacity)||audio_overlap(out,cap,p,bytes)||audio_overlap(n,4,out,cap)||audio_overlap(n,4,p,bytes)||audio_overlap(n,4,c,sizeof(*c))||audio_overlap(n,4,c->plain,c->capacity)||audio_overlap(p,bytes,c,sizeof(*c))||audio_overlap(p,bytes,c->plain,c->capacity))return CP_AUDIO_INVALID;
 *n=0;cp_crypto_wipe(out,cap);if(c->nonce==UINT64_MAX)return CP_AUDIO_LIMIT;
 out[0]=0x80;out[1]=(uint8_t)c->payload_type;out[2]=(uint8_t)(c->tx_sequence>>8);out[3]=(uint8_t)c->tx_sequence;audio_put32(out+4,c->tx_sample);
 for(i=0;i<8;i++)nonce[4+i]=(uint8_t)(c->nonce>>(i*8));r=cp_crypto_seal(out+12,cap-12,&w,c->write_key,nonce,out+4,8,p,bytes);cp_crypto_wipe(nonce,sizeof nonce);if(r){cp_crypto_wipe(out,cap);return CP_AUDIO_INVALID;}
 for(i=0;i<8;i++)out[12+w+i]=(uint8_t)(c->nonce>>(i*8));*n=12+w+8;c->nonce++;c->tx_sequence=(c->tx_sequence+1)&65535;c->tx_sample+=samples;return 0;
}
uint32_t cp_audio_pcm16(uint8_t*out,const uint8_t*in,uint32_t n){uint32_t i;uint8_t a,b;if(n>CP_AUDIO_MAX||(n&1)||!audio_span(out,n)||!audio_span(in,n)||(out!=in&&audio_overlap(out,n,in,n)))return CP_AUDIO_INVALID;for(i=0;i<n;i+=2){a=in[i];b=in[i+1];out[i]=b;out[i+1]=a;}return 0;}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_AUDIO_PLAYBACK_H
#define CP_AUDIO_PLAYBACK_H
/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI audio stream/uplink by Lasse Heitgres; see LICENSE/NOTICE. */
#ifndef CP_AUDIO_STREAM_H
#define CP_AUDIO_STREAM_H
/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_CRYPTO_H
#define CP_CRYPTO_H
#include <stdint.h>
enum {CP_CRYPTO_OK,CP_CRYPTO_INVALID,CP_CRYPTO_AUTH};
#define CP_CRYPTO_MAX 65536u
/* Single-call primitives using pinned, unchanged Monocypher 4.0.3.
 * Each variable input is bounded to MAX bytes. Fixed outputs require their
 * stated size. No input may overlap an output. Caller supplies real entropy
 * for secret keys/seeds; this module provides neither RNG nor pairing state.
 * Secrets, signatures and public keys are raw bytes; Ed25519 uses SHA-512.
 * Fixed outputs are erased on error; seed inputs are never modified. */
uint32_t cp_crypto_sha512(uint8_t out[64],const uint8_t*,uint32_t bytes);
uint32_t cp_crypto_hmac(uint8_t out[64],const uint8_t*key,uint32_t key_bytes,const uint8_t*,uint32_t bytes);
uint32_t cp_crypto_hkdf32(uint8_t out[32],const uint8_t*secret,uint32_t secret_bytes,const uint8_t*salt,uint32_t salt_bytes,const uint8_t*info,uint32_t info_bytes);
uint32_t cp_crypto_x_public(uint8_t out[32],const uint8_t secret[32]);
uint32_t cp_crypto_x_shared(uint8_t out[32],const uint8_t secret[32],const uint8_t peer[32]);
uint32_t cp_crypto_ed_public(uint8_t out[32],const uint8_t seed[32]);
uint32_t cp_crypto_ed_sign(uint8_t out[64],const uint8_t seed[32],const uint8_t*,uint32_t bytes);
uint32_t cp_crypto_ed_verify(const uint8_t signature[64],const uint8_t public_key[32],const uint8_t*,uint32_t bytes);
/* RFC 8439 IETF nonce (12 bytes), detached AD, output ciphertext || 16-byte tag.
 * Destination capacity <= MAX+16, allocated and writable in full. Every call
 * erases that capacity first, and reports zero output length on failure.
 * Open never exposes unauthenticated plaintext. Nonces must not repeat with a
 * key. A fresh backend context per call avoids the stream API's rekeying. */
uint32_t cp_crypto_seal(uint8_t*out,uint32_t capacity,uint32_t*out_bytes,const uint8_t key[32],const uint8_t nonce[12],const uint8_t*ad,uint32_t ad_bytes,const uint8_t*plain,uint32_t bytes);
uint32_t cp_crypto_open(uint8_t*out,uint32_t capacity,uint32_t*out_bytes,const uint8_t key[32],const uint8_t nonce[12],const uint8_t*ad,uint32_t ad_bytes,const uint8_t*sealed,uint32_t bytes);
void cp_crypto_wipe(void*,uint32_t bytes);
#endif

#define CP_AUDIO_HEADER 12u
#define CP_AUDIO_TAIL 24u
#define CP_AUDIO_MAX 8192u
#define CP_AUDIO_FRESH_MS 250u
enum {CP_AUDIO_OK,CP_AUDIO_WAIT,CP_AUDIO_INVALID,CP_AUDIO_STALE,CP_AUDIO_AUTH,CP_AUDIO_TIMEOUT,CP_AUDIO_LIMIT,CP_AUDIO_CLOSED,CP_AUDIO_REPLAY};
typedef struct {
 uint32_t epoch,active,next_token,token,ready,bytes,sample,ssrc,sequence,payload_type,capacity,at,seen;
 uint64_t high,window,nonce;
 uint32_t tx_sequence,tx_sample;
 uint8_t read_key[32],write_key[32];uint8_t*plain;
} CP_AUDIO_STREAM;
/* Serialized UDP owner, initially zeroed. Distinct output/input stream keys;
 * use fresh stream IDs per paired session. Stop cannot authorize key reuse.
 * Exact 12-byte RTP headers only; no clear-payload compatibility fallback.
 * AAD authenticates timestamp and SSRC, not the first four header bytes.
 * Payload type is validated structurally; RTP sequence is only advisory.
 * The authenticated nonce has a 64-packet replay/reordering window.
 * One caller-owned plaintext buffer; consume before receiving another packet.
 * Unconsumed output expires after 250ms without resetting keys or replay state.
 * No socket, codec, jitter/playout scheduling, RTSP or device ownership here. */
uint32_t cp_audio_keys(uint8_t out[64],const uint8_t shared[32],const uint8_t*id,uint32_t bytes);
uint32_t cp_audio_begin(CP_AUDIO_STREAM*,uint32_t epoch,const uint8_t keys[64],uint32_t payload_type,uint8_t*plain,uint32_t capacity);
uint32_t cp_audio_receive(CP_AUDIO_STREAM*,uint32_t epoch,const uint8_t*packet,uint32_t bytes,uint32_t now);
uint32_t cp_audio_output(CP_AUDIO_STREAM*,uint32_t epoch,const uint8_t**,uint32_t*bytes,uint32_t*token,uint32_t now);
uint32_t cp_audio_consume(CP_AUDIO_STREAM*,uint32_t epoch,uint32_t token,uint32_t now);
uint32_t cp_audio_tick(CP_AUDIO_STREAM*,uint32_t now);
/* Caller supplies wire-format encoded payload and samples per channel. A
 * successful seal consumes a nonce even if UDP later drops the packet. Retain
 * that packet across transport WAIT; never seal it again as a retry. RTP's
 * 16/32-bit counters wrap normally; the 64-bit crypto nonce never wraps.
 * Out parameters and packet/payload must be disjoint from the owner/buffer. */
uint32_t cp_audio_seal(CP_AUDIO_STREAM*,uint32_t epoch,uint8_t*packet,uint32_t capacity,uint32_t*bytes,const uint8_t*payload,uint32_t payload_bytes,uint32_t samples);
/* S16LE <-> S16BE; exact in-place conversion or disjoint buffers. Stereo stays
 * interleaved. Odd byte counts and partial overlap are rejected unchanged. */
uint32_t cp_audio_pcm16(uint8_t*out,const uint8_t*in,uint32_t bytes);
void cp_audio_stop(CP_AUDIO_STREAM*);
#endif

#define CP_AUDIO_PLAY_SLOTS 4u
typedef struct {uint8_t*data;uint32_t bytes,recorded,user;volatile uint32_t flags;uint32_t loops,next,reserved;} CP_AUDIO_WAVE_HEADER;
typedef struct {uint16_t format,channels;uint32_t rate,bytes_per_second;uint16_t alignment,bits,extra;} CP_AUDIO_WAVE_FORMAT;
typedef struct {
 uint32_t (*open)(uint32_t*,uint32_t,const CP_AUDIO_WAVE_FORMAT*,void*,void*);
 uint32_t (*prepare)(uint32_t,CP_AUDIO_WAVE_HEADER*);
 uint32_t (*write)(uint32_t,CP_AUDIO_WAVE_HEADER*);
 uint32_t (*unprepare)(uint32_t,CP_AUDIO_WAVE_HEADER*);
 uint32_t (*reset)(uint32_t);
 uint32_t (*close)(uint32_t);
} CP_AUDIO_WAVE_API;
typedef struct {CP_AUDIO_WAVE_HEADER header;volatile uint32_t phase,done;uint32_t at;uint8_t data[CP_AUDIO_MAX];} CP_AUDIO_PLAY_BUFFER;
typedef struct {
 CP_AUDIO_WAVE_API api;const uint32_t*lease;
 uint32_t generation,epoch,active,closing,wave,rate,channels,error,driver_error,warming,warm_at;
 CP_AUDIO_PLAY_BUFFER buffers[CP_AUDIO_PLAY_SLOTS];
} CP_AUDIO_PLAYBACK;
/* One worker and a real callback driver; caller keeps owner/lease storage alive
 * until close succeeds. Lease is a separately arbitrated audio-output grant,
 * never pairing, RECORD or screen ownership. Generation revocation immediately
 * stops new submissions; worker must keep polling/closing to retire the driver.
 * Only copied S16LE, mono/stereo, supported exact rates; no automatic resample.
 * Four silent 10ms buffers warm the device first, with a 1500ms startup budget.
 * Poll returns WAIT until those buffers complete; do not start phone audio
 * until it returns OK. Real samples are never stored during warm-up.
 * At most four 50ms packets, 500ms callback watchdog. Failed driver calls retain
 * handle/header ownership until reset, unprepare and close actually succeed.
 * This module neither acquires the factory source nor advertises phone audio. */
uint32_t cp_audio_play_begin(CP_AUDIO_PLAYBACK*,const CP_AUDIO_WAVE_API*,const uint32_t*lease,uint32_t epoch,uint32_t device,uint32_t rate,uint32_t channels,uint32_t now);
uint32_t cp_audio_play_submit(CP_AUDIO_PLAYBACK*,uint32_t epoch,const uint8_t*pcm,uint32_t bytes,uint32_t now);
uint32_t cp_audio_play_poll(CP_AUDIO_PLAYBACK*,uint32_t now);
uint32_t cp_audio_play_close(CP_AUDIO_PLAYBACK*);
void cp_audio_play_callback(uint32_t wave,uint32_t message,void*owner,uint32_t header,uint32_t unused);
extern const CP_AUDIO_WAVE_API cp_audio_ce_wave_api;
#endif

static int play_span(const void*p,uint32_t n){return p&&(uintptr_t)p<=UINTPTR_MAX-n;}
static int play_overlap(const void*a,uint32_t an,const void*b,uint32_t bn){return an&&bn&&(uintptr_t)a<(uintptr_t)b+bn&&(uintptr_t)b<(uintptr_t)a+an;}
static uint32_t play_fail(CP_AUDIO_PLAYBACK*c,uint32_t r){c->closing=1;if(!c->error)c->error=r;return r;}
static uint32_t play_driver(CP_AUDIO_PLAYBACK*c,uint32_t r,uint32_t result){if(!c->driver_error)c->driver_error=r;return play_fail(c,result);}
static int play_current(const CP_AUDIO_PLAYBACK*c){return c->lease&&*c->lease==c->generation;}
uint32_t cp_audio_play_close(CP_AUDIO_PLAYBACK*c){uint32_t i,r;if(!c)return CP_AUDIO_INVALID;if(!c->active)return 0;c->closing=1;
 if(c->wave){r=c->api.reset(c->wave);if(r)return play_driver(c,r,CP_AUDIO_WAIT);
  for(i=0;i<CP_AUDIO_PLAY_SLOTS;i++){CP_AUDIO_PLAY_BUFFER*b=&c->buffers[i];if(b->phase){r=c->api.unprepare(c->wave,&b->header);if(r)return play_driver(c,r,CP_AUDIO_WAIT);cp_crypto_wipe(b,sizeof(*b));}}
  r=c->api.close(c->wave);if(r)return play_driver(c,r,CP_AUDIO_WAIT);
 }cp_crypto_wipe(c,sizeof(*c));return 0;
}
uint32_t cp_audio_play_begin(CP_AUDIO_PLAYBACK*c,const CP_AUDIO_WAVE_API*api,const uint32_t*lease,uint32_t epoch,uint32_t device,uint32_t rate,uint32_t channels,uint32_t now){CP_AUDIO_WAVE_FORMAT f={0};uint32_t r;
 if(!c||c->active||c->wave||!epoch||!play_span(lease,4)||!*lease||!play_span(api,sizeof(*api))||play_overlap(c,sizeof(*c),lease,4)||play_overlap(c,sizeof(*c),api,sizeof(*api))||!api->open||!api->prepare||!api->write||!api->unprepare||!api->reset||!api->close||(channels!=1&&channels!=2)||(rate!=16000&&rate!=22050&&rate!=24000&&rate!=44100&&rate!=48000))return CP_AUDIO_INVALID;
 cp_crypto_wipe(c,sizeof(*c));c->api=*api;c->lease=lease;c->generation=*lease;c->epoch=epoch;c->rate=rate;c->channels=channels;c->active=1;c->warming=1;c->warm_at=now;
 f.format=1;f.channels=(uint16_t)channels;f.rate=rate;f.bytes_per_second=rate*channels*2;f.alignment=(uint16_t)(channels*2);f.bits=16;
 r=c->api.open(&c->wave,device,&f,(void*)cp_audio_play_callback,c);if(r||!c->wave)return play_driver(c,r?r:13,CP_AUDIO_CLOSED);return 0;
}
void cp_audio_play_callback(uint32_t wave,uint32_t msg,void*owner,uint32_t header,uint32_t unused){CP_AUDIO_PLAYBACK*c=owner;uint32_t i;(void)unused;if(!c||!c->active||msg!=0x3bd||!wave||wave!=c->wave)return;
 for(i=0;i<CP_AUDIO_PLAY_SLOTS;i++){CP_AUDIO_PLAY_BUFFER*b=&c->buffers[i];if((uintptr_t)&b->header==header&&(b->phase==2||b->phase==3)&&(b->header.flags&1))b->done=1;}
}
static uint32_t play_write(CP_AUDIO_PLAYBACK*c,CP_AUDIO_PLAY_BUFFER*b,const uint8_t*p,uint32_t n,uint32_t now){uint32_t j,r;for(j=0;j<n;j++)b->data[j]=p?p[j]:0;b->header.data=b->data;b->header.bytes=n;b->phase=1;
 r=c->api.prepare(c->wave,&b->header);if(r)return play_driver(c,r,CP_AUDIO_CLOSED);b->phase=2;r=c->api.write(c->wave,&b->header);if(r)return play_driver(c,r,CP_AUDIO_CLOSED);b->at=now;b->phase=3;return 0;
}
uint32_t cp_audio_play_poll(CP_AUDIO_PLAYBACK*c,uint32_t now){uint32_t i,r,pending=0;if(!c||!c->active)return CP_AUDIO_CLOSED;if(c->closing)return CP_AUDIO_CLOSED;if(!play_current(c))return play_fail(c,CP_AUDIO_STALE);
 if(c->warming&&(uint32_t)(now-c->warm_at)>=1500)return play_fail(c,CP_AUDIO_TIMEOUT);
 if(c->warming==1){for(i=0;i<CP_AUDIO_PLAY_SLOTS;i++){r=play_write(c,&c->buffers[i],0,c->rate/100*c->channels*2,now);if(r)return r;}c->warming=2;}
 for(i=0;i<CP_AUDIO_PLAY_SLOTS;i++){CP_AUDIO_PLAY_BUFFER*b=&c->buffers[i];if(b->phase==3){if(b->done&&(b->header.flags&1)){r=c->api.unprepare(c->wave,&b->header);if(r)return play_driver(c,r,CP_AUDIO_CLOSED);cp_crypto_wipe(b,sizeof(*b));}else{pending=1;if(!c->warming&&(uint32_t)(now-b->at)>=500)return play_fail(c,CP_AUDIO_TIMEOUT);}}}
 if(c->warming&&!pending)c->warming=0;return c->warming?CP_AUDIO_WAIT:0;
}
uint32_t cp_audio_play_submit(CP_AUDIO_PLAYBACK*c,uint32_t epoch,const uint8_t*p,uint32_t n,uint32_t now){uint32_t i,r;CP_AUDIO_PLAY_BUFFER*b=0;
 if(!c||!c->active||!epoch||epoch!=c->epoch)return CP_AUDIO_STALE;if(c->closing)return CP_AUDIO_CLOSED;if(!play_current(c))return play_fail(c,CP_AUDIO_STALE);
 if(!n||n>CP_AUDIO_MAX||n%(c->channels*2)||n>c->rate/20*c->channels*2||!play_span(p,n)||play_overlap(p,n,c,sizeof(*c)))return CP_AUDIO_INVALID;
 r=cp_audio_play_poll(c,now);if(r)return r;for(i=0;i<CP_AUDIO_PLAY_SLOTS;i++)if(!c->buffers[i].phase){b=&c->buffers[i];break;}if(!b)return CP_AUDIO_WAIT;
 return play_write(c,b,p,n,now);
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_AUDIO_PLAYBACK_H
#define CP_AUDIO_PLAYBACK_H
/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI audio stream/uplink by Lasse Heitgres; see LICENSE/NOTICE. */
#ifndef CP_AUDIO_STREAM_H
#define CP_AUDIO_STREAM_H
/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_CRYPTO_H
#define CP_CRYPTO_H
#include <stdint.h>
enum {CP_CRYPTO_OK,CP_CRYPTO_INVALID,CP_CRYPTO_AUTH};
#define CP_CRYPTO_MAX 65536u
/* Single-call primitives using pinned, unchanged Monocypher 4.0.3.
 * Each variable input is bounded to MAX bytes. Fixed outputs require their
 * stated size. No input may overlap an output. Caller supplies real entropy
 * for secret keys/seeds; this module provides neither RNG nor pairing state.
 * Secrets, signatures and public keys are raw bytes; Ed25519 uses SHA-512.
 * Fixed outputs are erased on error; seed inputs are never modified. */
uint32_t cp_crypto_sha512(uint8_t out[64],const uint8_t*,uint32_t bytes);
uint32_t cp_crypto_hmac(uint8_t out[64],const uint8_t*key,uint32_t key_bytes,const uint8_t*,uint32_t bytes);
uint32_t cp_crypto_hkdf32(uint8_t out[32],const uint8_t*secret,uint32_t secret_bytes,const uint8_t*salt,uint32_t salt_bytes,const uint8_t*info,uint32_t info_bytes);
uint32_t cp_crypto_x_public(uint8_t out[32],const uint8_t secret[32]);
uint32_t cp_crypto_x_shared(uint8_t out[32],const uint8_t secret[32],const uint8_t peer[32]);
uint32_t cp_crypto_ed_public(uint8_t out[32],const uint8_t seed[32]);
uint32_t cp_crypto_ed_sign(uint8_t out[64],const uint8_t seed[32],const uint8_t*,uint32_t bytes);
uint32_t cp_crypto_ed_verify(const uint8_t signature[64],const uint8_t public_key[32],const uint8_t*,uint32_t bytes);
/* RFC 8439 IETF nonce (12 bytes), detached AD, output ciphertext || 16-byte tag.
 * Destination capacity <= MAX+16, allocated and writable in full. Every call
 * erases that capacity first, and reports zero output length on failure.
 * Open never exposes unauthenticated plaintext. Nonces must not repeat with a
 * key. A fresh backend context per call avoids the stream API's rekeying. */
uint32_t cp_crypto_seal(uint8_t*out,uint32_t capacity,uint32_t*out_bytes,const uint8_t key[32],const uint8_t nonce[12],const uint8_t*ad,uint32_t ad_bytes,const uint8_t*plain,uint32_t bytes);
uint32_t cp_crypto_open(uint8_t*out,uint32_t capacity,uint32_t*out_bytes,const uint8_t key[32],const uint8_t nonce[12],const uint8_t*ad,uint32_t ad_bytes,const uint8_t*sealed,uint32_t bytes);
void cp_crypto_wipe(void*,uint32_t bytes);
#endif

#define CP_AUDIO_HEADER 12u
#define CP_AUDIO_TAIL 24u
#define CP_AUDIO_MAX 8192u
#define CP_AUDIO_FRESH_MS 250u
enum {CP_AUDIO_OK,CP_AUDIO_WAIT,CP_AUDIO_INVALID,CP_AUDIO_STALE,CP_AUDIO_AUTH,CP_AUDIO_TIMEOUT,CP_AUDIO_LIMIT,CP_AUDIO_CLOSED,CP_AUDIO_REPLAY};
typedef struct {
 uint32_t epoch,active,next_token,token,ready,bytes,sample,ssrc,sequence,payload_type,capacity,at,seen;
 uint64_t high,window,nonce;
 uint32_t tx_sequence,tx_sample;
 uint8_t read_key[32],write_key[32];uint8_t*plain;
} CP_AUDIO_STREAM;
/* Serialized UDP owner, initially zeroed. Distinct output/input stream keys;
 * use fresh stream IDs per paired session. Stop cannot authorize key reuse.
 * Exact 12-byte RTP headers only; no clear-payload compatibility fallback.
 * AAD authenticates timestamp and SSRC, not the first four header bytes.
 * Payload type is validated structurally; RTP sequence is only advisory.
 * The authenticated nonce has a 64-packet replay/reordering window.
 * One caller-owned plaintext buffer; consume before receiving another packet.
 * Unconsumed output expires after 250ms without resetting keys or replay state.
 * No socket, codec, jitter/playout scheduling, RTSP or device ownership here. */
uint32_t cp_audio_keys(uint8_t out[64],const uint8_t shared[32],const uint8_t*id,uint32_t bytes);
uint32_t cp_audio_begin(CP_AUDIO_STREAM*,uint32_t epoch,const uint8_t keys[64],uint32_t payload_type,uint8_t*plain,uint32_t capacity);
uint32_t cp_audio_receive(CP_AUDIO_STREAM*,uint32_t epoch,const uint8_t*packet,uint32_t bytes,uint32_t now);
uint32_t cp_audio_output(CP_AUDIO_STREAM*,uint32_t epoch,const uint8_t**,uint32_t*bytes,uint32_t*token,uint32_t now);
uint32_t cp_audio_consume(CP_AUDIO_STREAM*,uint32_t epoch,uint32_t token,uint32_t now);
uint32_t cp_audio_tick(CP_AUDIO_STREAM*,uint32_t now);
/* Caller supplies wire-format encoded payload and samples per channel. A
 * successful seal consumes a nonce even if UDP later drops the packet. Retain
 * that packet across transport WAIT; never seal it again as a retry. RTP's
 * 16/32-bit counters wrap normally; the 64-bit crypto nonce never wraps.
 * Out parameters and packet/payload must be disjoint from the owner/buffer. */
uint32_t cp_audio_seal(CP_AUDIO_STREAM*,uint32_t epoch,uint8_t*packet,uint32_t capacity,uint32_t*bytes,const uint8_t*payload,uint32_t payload_bytes,uint32_t samples);
/* S16LE <-> S16BE; exact in-place conversion or disjoint buffers. Stereo stays
 * interleaved. Odd byte counts and partial overlap are rejected unchanged. */
uint32_t cp_audio_pcm16(uint8_t*out,const uint8_t*in,uint32_t bytes);
void cp_audio_stop(CP_AUDIO_STREAM*);
#endif

#define CP_AUDIO_PLAY_SLOTS 4u
typedef struct {uint8_t*data;uint32_t bytes,recorded,user;volatile uint32_t flags;uint32_t loops,next,reserved;} CP_AUDIO_WAVE_HEADER;
typedef struct {uint16_t format,channels;uint32_t rate,bytes_per_second;uint16_t alignment,bits,extra;} CP_AUDIO_WAVE_FORMAT;
typedef struct {
 uint32_t (*open)(uint32_t*,uint32_t,const CP_AUDIO_WAVE_FORMAT*,void*,void*);
 uint32_t (*prepare)(uint32_t,CP_AUDIO_WAVE_HEADER*);
 uint32_t (*write)(uint32_t,CP_AUDIO_WAVE_HEADER*);
 uint32_t (*unprepare)(uint32_t,CP_AUDIO_WAVE_HEADER*);
 uint32_t (*reset)(uint32_t);
 uint32_t (*close)(uint32_t);
} CP_AUDIO_WAVE_API;
typedef struct {CP_AUDIO_WAVE_HEADER header;volatile uint32_t phase,done;uint32_t at;uint8_t data[CP_AUDIO_MAX];} CP_AUDIO_PLAY_BUFFER;
typedef struct {
 CP_AUDIO_WAVE_API api;const uint32_t*lease;
 uint32_t generation,epoch,active,closing,wave,rate,channels,error,driver_error,warming,warm_at;
 CP_AUDIO_PLAY_BUFFER buffers[CP_AUDIO_PLAY_SLOTS];
} CP_AUDIO_PLAYBACK;
/* One worker and a real callback driver; caller keeps owner/lease storage alive
 * until close succeeds. Lease is a separately arbitrated audio-output grant,
 * never pairing, RECORD or screen ownership. Generation revocation immediately
 * stops new submissions; worker must keep polling/closing to retire the driver.
 * Only copied S16LE, mono/stereo, supported exact rates; no automatic resample.
 * Four silent 10ms buffers warm the device first, with a 1500ms startup budget.
 * Poll returns WAIT until those buffers complete; do not start phone audio
 * until it returns OK. Real samples are never stored during warm-up.
 * At most four 50ms packets, 500ms callback watchdog. Failed driver calls retain
 * handle/header ownership until reset, unprepare and close actually succeed.
 * This module neither acquires the factory source nor advertises phone audio. */
uint32_t cp_audio_play_begin(CP_AUDIO_PLAYBACK*,const CP_AUDIO_WAVE_API*,const uint32_t*lease,uint32_t epoch,uint32_t device,uint32_t rate,uint32_t channels,uint32_t now);
uint32_t cp_audio_play_submit(CP_AUDIO_PLAYBACK*,uint32_t epoch,const uint8_t*pcm,uint32_t bytes,uint32_t now);
uint32_t cp_audio_play_poll(CP_AUDIO_PLAYBACK*,uint32_t now);
uint32_t cp_audio_play_close(CP_AUDIO_PLAYBACK*);
void cp_audio_play_callback(uint32_t wave,uint32_t message,void*owner,uint32_t header,uint32_t unused);
extern const CP_AUDIO_WAVE_API cp_audio_ce_wave_api;
#endif

extern uint32_t waveOutOpen(uint32_t*,uint32_t,const CP_AUDIO_WAVE_FORMAT*,uint32_t,uint32_t,uint32_t);
extern uint32_t waveOutPrepareHeader(uint32_t,CP_AUDIO_WAVE_HEADER*,uint32_t);
extern uint32_t waveOutWrite(uint32_t,CP_AUDIO_WAVE_HEADER*,uint32_t);
extern uint32_t waveOutUnprepareHeader(uint32_t,CP_AUDIO_WAVE_HEADER*,uint32_t);
extern uint32_t waveOutReset(uint32_t);
extern uint32_t waveOutClose(uint32_t);
static uint32_t play_ce_open(uint32_t*h,uint32_t d,const CP_AUDIO_WAVE_FORMAT*f,void*cb,void*c){return waveOutOpen(h,d,f,(uint32_t)cb,(uint32_t)c,0x30000);}
static uint32_t play_ce_prepare(uint32_t h,CP_AUDIO_WAVE_HEADER*p){return waveOutPrepareHeader(h,p,sizeof(*p));}
static uint32_t play_ce_write(uint32_t h,CP_AUDIO_WAVE_HEADER*p){return waveOutWrite(h,p,sizeof(*p));}
static uint32_t play_ce_unprepare(uint32_t h,CP_AUDIO_WAVE_HEADER*p){return waveOutUnprepareHeader(h,p,sizeof(*p));}
const CP_AUDIO_WAVE_API cp_audio_ce_wave_api={play_ce_open,play_ce_prepare,play_ce_write,play_ce_unprepare,waveOutReset,waveOutClose};

typedef uint32_t GM_U32;
/* Read-only ownership preflight. Driver exclusivity remains the final guard. */
typedef void* GM_OH;
typedef unsigned short GM_OW;
#define GM_OL(s) ((const GM_OW*)L##s)
extern GM_OH LoadLibraryW(const GM_OW*);
extern void* GetProcAddressW(GM_OH,const GM_OW*);
extern int FreeLibrary(GM_OH);
typedef struct {GM_U32 size,usage,pid;void*heap;GM_U32 module,threads,parent;int priority;GM_U32 flags;GM_OW exe[260];GM_U32 membase,key;} GM_OP;
static int gm_owner_eq(const GM_OW*a,const GM_OW*b){GM_OW x,y;do{x=*a++;y=*b++;if(x>='A'&&x<='Z')x+=32;if(y>='A'&&y<='Z')y+=32;if(x!=y)return 0;}while(x);return 1;}
static int gm_factory_owners_absent(void){GM_OH lib=LoadLibraryW(GM_OL("toolhelp.dll")),snapshot;GM_OP p={0};int ok=1,next;
 GM_OH(*snap)(GM_U32,GM_U32);int(*first)(GM_OH,void*),(*more)(GM_OH,void*),(*close_snapshot)(GM_OH);
 if(!lib)return 0;snap=(void*)GetProcAddressW(lib,GM_OL("CreateToolhelp32Snapshot"));first=(void*)GetProcAddressW(lib,GM_OL("Process32First"));more=(void*)GetProcAddressW(lib,GM_OL("Process32Next"));close_snapshot=(void*)GetProcAddressW(lib,GM_OL("CloseToolhelp32Snapshot"));
 if(!snap||!first||!more||!close_snapshot){FreeLibrary(lib);return 0;}
 snapshot=snap(2,0);if(!snapshot||snapshot==(GM_OH)0xffffffffu){FreeLibrary(lib);return 0;}
 p.size=sizeof p;next=first(snapshot,&p);if(!next)ok=0;
 while(next){if(gm_owner_eq(p.exe,GM_OL("HGAMedia.exe"))||gm_owner_eq(p.exe,GM_OL("UComH_New.exe"))||gm_owner_eq(p.exe,GM_OL("UComH.exe"))||gm_owner_eq(p.exe,GM_OL("btNeoP.exe"))||gm_owner_eq(p.exe,GM_OL("HGaPcomH.exe"))||gm_owner_eq(p.exe,GM_OL("HGAVoiceHandler.exe"))||gm_owner_eq(p.exe,GM_OL("CDPCore.exe"))||gm_owner_eq(p.exe,GM_OL("XMDataHandler.exe"))||gm_owner_eq(p.exe,GM_OL("SUDataHandler.exe"))||gm_owner_eq(p.exe,GM_OL("MatWindowsCE_ha.exe")))ok=0;p.size=sizeof p;next=more(snapshot,&p);}
 close_snapshot(snapshot);FreeLibrary(lib);return ok;
}

typedef void*H;typedef uint16_t W;
#define L(s) ((const W*)L##s)
extern uint32_t waveOutGetPosition(uint32_t,void*,uint32_t);extern uint32_t waveOutGetDevCaps(uint32_t,void*,uint32_t);
extern uint32_t GetTickCount(void);extern void Sleep(uint32_t);extern void ExitThread(uint32_t);
extern uint32_t GetFileAttributesW(const W*);extern uint32_t GetLastError(void);extern uint32_t waveOutGetNumDevs(void);
extern H CreateMutexW(void*,int,const W*);extern uint32_t WaitForSingleObject(H,uint32_t);extern int ReleaseMutex(H);
extern H CreateFileW(const W*,uint32_t,uint32_t,void*,uint32_t,uint32_t,H);
extern int ReadFile(H,void*,uint32_t,uint32_t*,void*);extern int WriteFile(H,const void*,uint32_t,uint32_t*,void*);
extern int FlushFileBuffers(H);extern int CloseHandle(H);
static CP_AUDIO_STREAM stream;static CP_AUDIO_PLAYBACK playback;
static uint8_t keys[64],plain[8192],wire[1444],pcm[1408];static uint32_t lease,info[32]={0x41505a41,1},round,stage;
static H owner,voice;
static int read_exact(H h,void*p,uint32_t n){uint32_t got=0;return ReadFile(h,p,n,&got,0)&&got==n;}
static int poll(void){uint32_t i,r;for(i=0;i<4;i++)if(playback.buffers[i].phase==3&&playback.buffers[i].done&&(playback.buffers[i].header.flags&1))info[6]++;r=cp_audio_play_poll(&playback,GetTickCount());return r==0;}
static int drain(void){uint32_t at=GetTickCount(),i,pending;do{if(!poll())return 0;pending=0;for(i=0;i<4;i++)pending|=playback.buffers[i].phase;if(!pending)return 1;Sleep(2);}while(GetTickCount()-at<2000);return 0;}
static int close_play(void){uint32_t at=GetTickCount(),r;do{r=cp_audio_play_close(&playback);if(!r)return 1;if(r!=CP_AUDIO_WAIT)return 0;Sleep(10);}while(GetTickCount()-at<2000);return 0;}
static void finish(int pass){H h;uint32_t n;W text[90];const W*msg=pass?L("PASS native CarPlay PCM playback"):L("FAIL native CarPlay PCM playback");
 info[2]=pass;info[10]=playback.active;info[11]=playback.wave;info[12]=playback.error;info[13]=playback.driver_error;info[14]=round;
 h=CreateFileW(L("\\DiskB\\audio-playback-state.bin"),0x40000000u,0,0,2,0x80,0);if(h!=(H)0xffffffffu){WriteFile(h,info,sizeof info,&n,0);FlushFileBuffers(h);CloseHandle(h);}
 text[0]=0xfeff;for(n=0;msg[n];n++)text[n+1]=msg[n];n++;h=CreateFileW(L("\\DiskB\\audio-playback-result.txt"),0x40000000u,0,0,2,0x80,0);if(h!=(H)0xffffffffu){WriteFile(h,text,n*2,&n,0);FlushFileBuffers(h);CloseHandle(h);}
}
void CollectorEntry(void){H file=0;uint32_t i,j,r=0,n,t,at;const uint8_t*p;uint32_t rates[3]={22050,44100,48000},channels[3]={1,2,2};const W*paths[3]={L("\\DiskB\\audio-packets-0.bin"),L("\\DiskB\\audio-packets-1.bin"),L("\\DiskB\\audio-packets-2.bin")};
 if(GetFileAttributesW(L("\\DiskB\\AUDIO-PRIVATE-ONLY.marker"))==0xffffffffu){ExitThread(8);return;}
 owner=CreateMutexW(0,0,L("GMarketReplacement-v1-audio"));if(!owner||WaitForSingleObject(owner,0)!=0)goto failed;
 voice=CreateMutexW(0,0,L("Voice_Handler"));if(!voice||GetLastError()==183||!gm_factory_owners_absent())goto failed;
 info[3]=waveOutGetNumDevs();if(info[3]<2)goto failed;{uint8_t caps[168]={0};H capfile;uint32_t got;waveOutGetDevCaps(0,caps,84);waveOutGetDevCaps(1,caps+84,84);capfile=CreateFileW(L("\\DiskB\\audio-device-caps.bin"),0x40000000u,0,0,2,0x80,0);if(capfile!=(H)0xffffffffu){WriteFile(capfile,caps,sizeof caps,&got,0);FlushFileBuffers(capfile);CloseHandle(capfile);}}
 if(cp_audio_play_begin(&playback,&cp_audio_ce_wave_api,&lease,1,0,44100,2,GetTickCount())!=CP_AUDIO_INVALID)goto failed;
 file=CreateFileW(L("\\DiskB\\audio-keys.bin"),0x80000000u,1,0,3,0,0);if(file==(H)0xffffffffu||!read_exact(file,keys,64))goto failed;CloseHandle(file);file=0;
 for(round=0;round<3;round++){
  stage=10;lease=round+1;if(cp_audio_begin(&stream,round+1,keys,96,plain,sizeof plain)||cp_audio_play_begin(&playback,&cp_audio_ce_wave_api,&lease,round+1,0,rates[round],channels[round],GetTickCount()))goto failed;
  stage=17;at=GetTickCount();do{r=cp_audio_play_poll(&playback,GetTickCount());if(!r)break;if(r!=CP_AUDIO_WAIT||GetTickCount()-at>=2000)goto failed;Sleep(2);}while(1);
  file=CreateFileW(paths[round],0x80000000u,1,0,3,0,0);if(file==(H)0xffffffffu)goto failed;
  n=round?1408:640;
  for(i=0;i<12;i++){
   stage=11;if(!read_exact(file,wire,n+36)||cp_audio_receive(&stream,round+1,wire,n+36,GetTickCount())||cp_audio_output(&stream,round+1,&p,&j,&t,GetTickCount())||j!=n||cp_audio_pcm16(pcm,p,j))goto failed;
   stage=12;for(j=0;j<n/2;j++){uint16_t expected=(uint16_t)((int)((j+i*7)%129)-64);if(pcm[j*2]!=(uint8_t)expected||pcm[j*2+1]!=(uint8_t)(expected>>8))goto failed;}info[4]++;
   stage=13;at=GetTickCount();do{if(!poll())goto failed;r=cp_audio_play_submit(&playback,round+1,pcm,n,GetTickCount());if(r==0)break;if(r!=CP_AUDIO_WAIT||GetTickCount()-at>=250||cp_audio_tick(&stream,GetTickCount()))goto failed;Sleep(2);}while(1);info[5]++;
   stage=14;if(cp_audio_consume(&stream,round+1,t,GetTickCount()))goto failed;cp_crypto_wipe(pcm,sizeof pcm);cp_crypto_wipe(wire,sizeof wire);
  }
  CloseHandle(file);file=0;if(round<2){stage=15;if(!drain())goto failed;info[7]++;}else{uint32_t pending=0;for(i=0;i<4;i++)pending+=playback.buffers[i].phase!=0;if(!pending)goto failed;lease++;if(cp_audio_play_submit(&playback,round+1,pcm,n,GetTickCount())!=CP_AUDIO_STALE)goto failed;info[8]=pending;}
  stage=16;if(!close_play())goto failed;cp_audio_stop(&stream);info[9]++;
 }
 cp_crypto_wipe(keys,sizeof keys);info[15]=gm_factory_owners_absent();if(!info[15])goto failed;finish(1);ReleaseMutex(owner);CloseHandle(owner);CloseHandle(voice);ExitThread(0);return;
failed:
 info[16]=stage;info[17]=stream.ready;info[18]=stream.at;info[19]=GetTickCount();info[20]=playback.closing;info[21]=playback.error;info[22]=playback.driver_error;{uint32_t at=GetTickCount(),done=0,pos[3]={4,0,0};do{done=0;for(i=0;i<4;i++)done+=playback.buffers[i].phase==3&&playback.buffers[i].done;if(done)break;Sleep(10);}while(playback.wave&&GetTickCount()-at<1000);info[24]=done;info[25]=GetTickCount()-at;if(playback.wave)info[26]=waveOutGetPosition(playback.wave,pos,sizeof pos);info[27]=pos[0];info[28]=pos[1];info[30]=r;info[31]=playback.buffers[0].header.flags;}
 if(file&&file!=(H)0xffffffffu)CloseHandle(file);close_play();cp_audio_stop(&stream);cp_crypto_wipe(keys,sizeof keys);finish(0);
 while(playback.active)Sleep(100);if(owner){ReleaseMutex(owner);CloseHandle(owner);}if(voice)CloseHandle(voice);ExitThread(8);
}
