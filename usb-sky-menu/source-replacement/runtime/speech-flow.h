#ifndef GM_SPEECH_FLOW_H
#define GM_SPEECH_FLOW_H
#include "speech-result.h"
enum {GM_FLOW_NAV,GM_FLOW_PHONE,GM_FLOW_RADIO,GM_FLOW_MEDIA,GM_FLOW_DISPLAY,GM_FLOW_VOICE,GM_FLOW_MENU,GM_FLOW_SHARED};
enum {GM_FLOW_SLOTS=1,GM_FLOW_HISTORY=2,GM_FLOW_CONTROL=4,GM_FLOW_SELECTOR=8,GM_FLOW_DIALOGUE=16};
typedef struct {GM_U32 valid,epoch,index,domain,flags,slot_placeholders;char event[512],prompt[512],dialogue[128];} GM_SPEECH_FLOW;
/* Owned plan only. No SDK/hardware calls, slot expansion or history resolution.
 * Choice must be an owned post-join result. Navigation and unknown choices
 * clear the entire output and are rejected rather than treated as Back. */
GM_U32 gm_speech_flow_plan(const GM_SPEECH_CHOICE*,GM_U32,GM_U32,GM_SPEECH_FLOW*);
#endif
