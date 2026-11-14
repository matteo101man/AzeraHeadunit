#ifndef GM_SPEECH_RESULT_H
#define GM_SPEECH_RESULT_H
#include "speech-session.h"
enum {GM_RESULT_EMPTY,GM_RESULT_BOUND,GM_RESULT_CREATING,GM_RESULT_LIVE,GM_RESULT_UNKNOWN};
typedef struct {GM_U32 valid,epoch,length;char choice[512];} GM_SPEECH_CHOICE;
#define GM_RESULT_SLOT_VALUES 10u
typedef struct {GM_U32 valid,epoch,count,lengths[GM_RESULT_SLOT_VALUES];char key[64],values[GM_RESULT_SLOT_VALUES][512];} GM_SPEECH_SLOT;
typedef struct {
 GM_U32 phase,epoch,handle,error,cause_error;GM_SPEECH_SESSION*session;
 GM_U32(*create)(GM_U32,GM_U32*);GM_U32(*borrow)(GM_U32,const char**);GM_U32(*close)(GM_U32*);
 GM_U32(*slot)(GM_U32,const char*,const char***,GM_U32*);
} GM_SPEECH_RESULT;
void gm_speech_result_init(GM_SPEECH_RESULT*);
/* Serialized owner, after Run/Stop worker join. Session pins exact SDK module
 * until this binding is cleared; a live result prevents Run/dialogue close. */
GM_U32 gm_speech_result_bind(GM_SPEECH_RESULT*,GM_SPEECH_SESSION*);
GM_U32 gm_speech_result_create(GM_SPEECH_RESULT*,GM_U32);
GM_U32 gm_speech_result_choice(GM_SPEECH_RESULT*,GM_SPEECH_CHOICE*);
/* Copies the SDK array and every string; no borrowed pointers escape. */
GM_U32 gm_speech_result_slot(GM_SPEECH_RESULT*,const char*,GM_SPEECH_SLOT*);
GM_U32 gm_speech_result_close(GM_SPEECH_RESULT*);
GM_U32 gm_speech_result_clear(GM_SPEECH_RESULT*);
#endif
