#ifndef GM_SPEECH_EVENTS_H
#define GM_SPEECH_EVENTS_H
#include "protocol.h"
#define GM_SPEECH_EVENT_SLOTS 16u
/* Recovered wire identifiers. Dialogue/UI meaning remains a separate owner. */
enum { GM_SPEECH_STREAM_8006=0x8006, GM_SPEECH_STREAM_8007, GM_SPEECH_STREAM_8008 };
typedef struct { GM_U32 message,epoch,sequence; } GM_SPEECH_EVENT;
typedef struct {
 GM_U32 bound,armed,epoch,sequence,head,count,failed,error;
 GM_U32 table[6];GM_SPEECH_EVENT queue[GM_SPEECH_EVENT_SLOTS];
} GM_SPEECH_EVENTS;
void gm_speech_events_init(GM_SPEECH_EVENTS*);
/* Stable lifetime through engine close. All callback/pop/revoke calls must
 * serialize on one owner worker. SDK thread behavior is not yet established. */
GM_U32 gm_speech_events_bind(GM_SPEECH_EVENTS*,GM_U32 epoch);
GM_U32 gm_speech_events_pop(GM_SPEECH_EVENTS*,GM_U32 epoch,GM_SPEECH_EVENT*);
/* Permanent retirement: do not reinitialize until the SDK releases the table. */
void gm_speech_events_revoke(GM_SPEECH_EVENTS*);
#endif
