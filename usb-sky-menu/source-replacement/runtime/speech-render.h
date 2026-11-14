#ifndef GM_SPEECH_RENDER_H
#define GM_SPEECH_RENDER_H
#include "speech-history.h"
#define GM_SPEECH_SEGMENTS 8u
enum {GM_SAY_PROMPT=1,GM_SAY_TEXT};
typedef struct {GM_U32 type,count;char text[512],slots[10][512];} GM_SPEECH_SEGMENT;
typedef struct {GM_U32 valid,epoch,count;GM_SPEECH_SEGMENT segments[GM_SPEECH_SEGMENTS];} GM_SPEECH_RENDER;
/* Off-stack output, distinct from input. Owned SDK-call data only; no playback.
 * Requires canonical non-navigation plan and present, valid referenced slots. */
GM_U32 gm_speech_render_prepare(const GM_SPEECH_FRAME*,GM_U32,GM_SPEECH_RENDER*);
#endif
