#ifndef GM_SPEECH_SESSION_H
#define GM_SPEECH_SESSION_H
#include "speech-library.h"
enum {GM_SESSION_EMPTY,GM_SESSION_BOUND,GM_SESSION_CREATING,GM_SESSION_LIVE,GM_SESSION_UNKNOWN,GM_SESSION_RUNNING};
typedef struct {
 volatile GM_U32 phase,armed;GM_U32 epoch,handle,error,cause_error,orphaned;
 volatile GM_U32 run_active,stop_active;GM_U32 stop_requested,run_error,stop_error;
 GM_U32 completed,result_live;void*result_owner;
 void*control;GM_U32(*enter)(void*);void(*leave)(void*);void*module;
 GM_SPEECH_LIBRARY*library;GM_SPEECH_ENGINE*engine;
 GM_U32(*create)(GM_U32,const char*,GM_U32*);GM_U32(*close)(GM_U32*);GM_U32(*run)(GM_U32);GM_U32(*stop)(GM_U32);
} GM_SPEECH_SESSION;
void gm_speech_session_init(GM_SPEECH_SESSION*);
GM_U32 gm_speech_session_open(GM_SPEECH_SESSION*,GM_SPEECH_LIBRARY*,const unsigned short*,GM_U32);
/* Serialized owner only. First supported factory phone dialogue. */
GM_U32 gm_speech_session_phone_main(GM_SPEECH_SESSION*);
/* Bind a lifetime-stable gate before creating the dialogue. Only Stop may run
 * from another control thread; all close/create/name work stays on owner/join.
 * enter returns GM_OK after acquiring; leave releases. Never hold gate in SDK. */
GM_U32 gm_speech_session_control(GM_SPEECH_SESSION*,void*,GM_U32(*)(void*),void(*)(void*));
GM_U32 gm_speech_session_stop(GM_SPEECH_SESSION*,GM_U32);
/* Blocking SDK call, dedicated worker only. Storage/module remain pinned while
 * it runs; close refuses during Run. Stop uses the bound control gate. */
GM_U32 gm_speech_session_run(GM_SPEECH_SESSION*);
GM_U32 gm_speech_session_current(void*,GM_U32*);
void gm_speech_session_revoke(GM_SPEECH_SESSION*);
/* Close dialogue BEFORE engine_close; retain module through engine shutdown.
 * Caller must serialize these operations and never close engine with a live
 * session. Run is blocking and must use a dedicated worker. */
GM_U32 gm_speech_session_close_dialogue(GM_SPEECH_SESSION*);
/* Coordinated close refuses while a dialogue can still be referenced. */
GM_U32 gm_speech_session_engine_close(GM_SPEECH_SESSION*);
GM_U32 gm_speech_session_close(GM_SPEECH_SESSION*);
#endif
