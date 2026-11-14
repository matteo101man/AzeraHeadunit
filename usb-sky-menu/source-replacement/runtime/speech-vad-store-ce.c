/* Include after speech-store-ce.c in the exclusive speech owner translation
 * unit. Reuses its fixed private root, generation/budget rules and IO owner. */
#include "speech-vad.h"
static GM_U32 gm_store_ce_tags_save(const void*p,GM_U32 n){
 if(!gm_store_ce_bound)return GM_UNAVAILABLE;
 return gm_speech_store_save(&gm_store_ce_owner,"/vad/tags",p,n);
}
static GM_U32 gm_speech_store_ce_load_tags(void**p,GM_U32*n){
 if(!gm_store_ce_bound)return GM_UNAVAILABLE;
 return gm_speech_store_load(&gm_store_ce_owner,"/vad/tags",p,n);
}
static const GM_SPEECH_VAD_API gm_speech_vad_ce_api={gm_store_ce_allocate,gm_store_ce_release,gm_store_ce_tags_save};
/* Caller loads private tags before engine/assets pinning. GM_UNAVAILABLE means
 * no private revision, so retain factory fallback. Other errors must not fall
 * back silently. On error any returned allocation is still caller-owned.
 * Adopt successful bytes into the initial assets, whose lifetime covers engine
 * close. They remain asset-owned, not VAD-owned; clear VAD before freeing them. */
