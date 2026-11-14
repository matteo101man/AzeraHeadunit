#ifndef GM_MICROPHONE_H
#define GM_MICROPHONE_H
#include "protocol.h"
#define GM_MIC_GAIN_UNITY 256u
#define GM_MIC_GAIN_MIN 64u
#define GM_MIC_GAIN_MAX 1024u
#define GM_MIC_FRAME_MAX 1100u
#define GM_MIC_FRESH_MS 250u
enum {GM_MIC_NONE,GM_MIC_CAR,GM_MIC_ANDROID,GM_MIC_IPHONE};
typedef struct {
 GM_U32 source,epoch,sequence,gain,raw_peak,peak,mean_absolute,clipped,samples,sampled_at,valid;
} GM_MIC_METER;
typedef struct {GM_U32 source,epoch,sequence,gain,captured_at;GM_MIC_METER meter;} GM_MICROPHONE;
/* One serialized owner. This module neither acquires a microphone nor proves
 * a phone session. Activate only after the previous capture/transport joins
 * and the new backend is ready. Epochs never wrap; exhausted owners retire. */
void gm_mic_init(GM_MICROPHONE*);
GM_U32 gm_mic_activate(GM_MICROPHONE*,GM_U32 source,GM_U32 epoch);
void gm_mic_stop(GM_MICROPHONE*);
GM_U32 gm_mic_gain(GM_MICROPHONE*,GM_U32 q8);
/* In-place little-endian PCM16 mono. Capture timestamp is a local monotonic
 * tick, not a remote phone clock or the time a delayed queue is drained.
 * Refusal leaves both the PCM bytes and state untouched. */
GM_U32 gm_mic_process(GM_MICROPHONE*,GM_U32 source,GM_U32 epoch,GM_U32 sequence,
 GM_U8*pcm,GM_U32 samples,GM_U32 captured_at,GM_U32 now);
/* Copy under the owner's snapshot lock. A stale frame has no visible levels. */
GM_U32 gm_mic_meter(const GM_MICROPHONE*,GM_U32 now,GM_MIC_METER*);
#endif
