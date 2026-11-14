#ifndef GM_SPEECH_BODY_H
#define GM_SPEECH_BODY_H
#include "nav-voice.h"
#define GM_SPEECH_RECORDS 5u
#define GM_SPEECH_VARIABLES 3u
#define GM_SPEECH_TEXT 100u
#define GM_SPEECH_PHONEMES 81u
#define GM_SPEECH_RENDERED 128u
typedef struct {GM_U32 type,priority,count;} GM_SPEECH_HEADER;
typedef struct {
 GM_U32 variables,message,submessage;
 GM_U8 text[GM_SPEECH_VARIABLES][GM_SPEECH_TEXT];
 GM_U8 phonemes[GM_SPEECH_VARIABLES][GM_SPEECH_PHONEMES];
} GM_SPEECH_RECORD;
GM_U32 gm_speech_header(const GM_U8*,GM_U32,GM_SPEECH_HEADER*);
GM_U32 gm_speech_record(const GM_U8*,GM_U32,GM_U32,GM_SPEECH_RECORD*);
/* Outputs are unchanged on failure; strings include their terminator. */
GM_U32 gm_speech_utf8(const GM_U8*,GM_U8*,GM_U32*);
GM_U32 gm_speech_phonemes(const GM_U8*,GM_U32,GM_U8*,GM_U32*);
GM_U32 gm_speech_tone(const GM_U8*,GM_U32,GM_U8*);
#endif
