/* Private measurement only. No production playback deadline is changed. */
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
 uint32_t generation,epoch,active,closing,wave,rate,channels,error,driver_error;
 CP_AUDIO_PLAY_BUFFER buffers[CP_AUDIO_PLAY_SLOTS];
} CP_AUDIO_PLAYBACK;
/* One worker and a real callback driver; caller keeps owner/lease storage alive
 * until close succeeds. Lease is a separately arbitrated audio-output grant,
 * never pairing, RECORD or screen ownership. Generation revocation immediately
 * stops new submissions; worker must keep polling/closing to retire the driver.
 * Only copied S16LE, mono/stereo, supported exact rates; no automatic resample.
 * At most four 50ms packets, 500ms callback watchdog. Failed driver calls retain
 * handle/header ownership until reset, unprepare and close actually succeed.
 * This module neither acquires the factory source nor advertises phone audio. */
uint32_t cp_audio_play_begin(CP_AUDIO_PLAYBACK*,const CP_AUDIO_WAVE_API*,const uint32_t*lease,uint32_t epoch,uint32_t device,uint32_t rate,uint32_t channels);
uint32_t cp_audio_play_submit(CP_AUDIO_PLAYBACK*,uint32_t epoch,const uint8_t*pcm,uint32_t bytes,uint32_t now);
uint32_t cp_audio_play_poll(CP_AUDIO_PLAYBACK*,uint32_t now);
uint32_t cp_audio_play_close(CP_AUDIO_PLAYBACK*);
void cp_audio_play_callback(uint32_t wave,uint32_t message,void*owner,uint32_t header,uint32_t unused);
extern const CP_AUDIO_WAVE_API cp_audio_ce_wave_api;
#endif

typedef void*H;typedef uint16_t W;typedef uint32_t GM_U32;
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

#define L(s) ((const W*)L##s)
extern uint32_t GetTickCount(void);extern void Sleep(uint32_t);extern void ExitThread(uint32_t);extern uint32_t GetFileAttributesW(const W*);
extern H CreateMutexW(void*,int,const W*);extern uint32_t WaitForSingleObject(H,uint32_t);extern int ReleaseMutex(H);
extern uint32_t GetLastError(void);extern int CloseHandle(H);
extern H CreateFileW(const W*,uint32_t,uint32_t,void*,uint32_t,uint32_t,H);extern int WriteFile(H,const void*,uint32_t,uint32_t*,void*);extern int FlushFileBuffers(H);
extern uint32_t waveOutOpen(uint32_t*,uint32_t,const CP_AUDIO_WAVE_FORMAT*,uint32_t,uint32_t,uint32_t);
extern uint32_t waveOutPrepareHeader(uint32_t,CP_AUDIO_WAVE_HEADER*,uint32_t);extern uint32_t waveOutWrite(uint32_t,CP_AUDIO_WAVE_HEADER*,uint32_t);
extern uint32_t waveOutUnprepareHeader(uint32_t,CP_AUDIO_WAVE_HEADER*,uint32_t);extern uint32_t waveOutReset(uint32_t);extern uint32_t waveOutClose(uint32_t);extern uint32_t waveOutGetPosition(uint32_t,void*,uint32_t);
static CP_AUDIO_WAVE_HEADER headers[4];static uint8_t samples[4][8192];static uint32_t rows[12][16],state[32]={0x41445a41,1},wave;static volatile uint32_t callbacks;
static void callback(uint32_t h,uint32_t msg,void*c,uint32_t p,uint32_t unused){uint32_t i;(void)c;(void)unused;if(h!=wave||msg!=0x3bd)return;for(i=0;i<4;i++)if(p==(uint32_t)&headers[i]&&(headers[i].flags&1))callbacks++;}
static int write(const W*path,const void*p,uint32_t n){H h=CreateFileW(path,0x40000000u,0,0,2,0x80,0);uint32_t done=0;int ok;if(h==(H)0xffffffffu)return 0;ok=WriteFile(h,p,n,&done,0)&&done==n&&FlushFileBuffers(h);CloseHandle(h);return ok;}
void CollectorEntry(void){uint32_t rates[3]={16000,44100,48000},channels[3]={1,2,2},sizes[4]={640,1408,4096,8192};uint32_t i,j,k,index=0,start,position[3],done,pass=0;H owner=0,voice=0;const W*result;
 if(GetFileAttributesW(L("\\DiskB\\AUDIO-PRIVATE-ONLY.marker"))==0xffffffffu){ExitThread(8);return;}
 owner=CreateMutexW(0,0,L("GMarketReplacement-v1-audio"));if(!owner||WaitForSingleObject(owner,0)!=0)goto finish;
 voice=CreateMutexW(0,0,L("Voice_Handler"));if(!voice||GetLastError()==183||!gm_factory_owners_absent())goto finish;
 for(i=0;i<3;i++)for(j=0;j<4;j++,index++){
  CP_AUDIO_WAVE_FORMAT f={1,(uint16_t)channels[i],rates[i],rates[i]*channels[i]*2,(uint16_t)(channels[i]*2),16,0};uint32_t*r=rows[index];
  r[0]=rates[i];r[1]=channels[i];r[2]=sizes[j];wave=0;callbacks=0;
  r[3]=waveOutOpen(&wave,1,&f,(uint32_t)callback,0,0x30000);if(r[3]||!wave)goto finish;
  for(k=0;k<4;k++){headers[k]=(CP_AUDIO_WAVE_HEADER){samples[k],sizes[j],0,0,0,0,0,0};r[4]=waveOutPrepareHeader(wave,&headers[k],sizeof headers[k]);if(r[4])goto finish;r[5]=waveOutWrite(wave,&headers[k],sizeof headers[k]);if(r[5])goto finish;}
  start=GetTickCount();do{done=0;for(k=0;k<4;k++)done+=(headers[k].flags&1)!=0;if(done==4)break;Sleep(10);}while(GetTickCount()-start<1000);
  r[6]=done;r[10]=GetTickCount()-start;position[0]=4;position[1]=position[2]=0;r[7]=waveOutGetPosition(wave,position,sizeof position);r[8]=position[0];r[9]=position[1];r[14]=headers[0].flags;r[15]=callbacks;
  r[11]=waveOutReset(wave);if(r[11])goto finish;for(k=0;k<4;k++){r[12]=waveOutUnprepareHeader(wave,&headers[k],sizeof headers[k]);if(r[12])goto finish;}r[13]=waveOutClose(wave);if(r[13])goto finish;wave=0;state[3]++;
 }
 pass=state[3]==12;
finish:
 if(wave){waveOutReset(wave);for(k=0;k<4;k++)waveOutUnprepareHeader(wave,&headers[k],sizeof headers[k]);if(!waveOutClose(wave))wave=0;}
 state[2]=pass;state[4]=wave;state[5]=index;write(L("\\DiskB\\audio-driver-rows.bin"),rows,sizeof rows);write(L("\\DiskB\\audio-playback-state.bin"),state,sizeof state);
 result=pass?L("\xfeff" "PASS native CarPlay audio driver diagnostic"):L("\xfeff" "FAIL native CarPlay audio driver diagnostic");for(i=0;result[i];i++){}write(L("\\DiskB\\audio-playback-result.txt"),result,i*2);
 if(owner){ReleaseMutex(owner);CloseHandle(owner);}if(voice)CloseHandle(voice);while(wave)Sleep(100);ExitThread(pass?0:8);
}
