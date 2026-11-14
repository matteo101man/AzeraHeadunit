#ifndef GM_SPEECH_NAME_H
#define GM_SPEECH_NAME_H
#include "speech-library.h"
enum {GM_NAME_EMPTY,GM_NAME_READY,GM_NAME_UNKNOWN};
typedef struct {
 GM_U32 phase,armed,epoch,error,cause_error;void*module;
 GM_SPEECH_LIBRARY*library;GM_SPEECH_ENGINE*owner;
 const char*(*borrow)(GM_U32);
 void*dialogue_context;GM_U32(*current_dialogue)(void*,GM_U32*);
} GM_SPEECH_NAME;
void gm_speech_name_init(GM_SPEECH_NAME*);
/* Bind before creation, pinning the exact library with a second loader ref. */
GM_U32 gm_speech_name_open(GM_SPEECH_NAME*,GM_SPEECH_LIBRARY*,const unsigned short*,GM_U32);
/* Bind a serialized provider of the current SDK-created dialogue handle.
 * The provider must own/track its handle through the entire name call, and
 * refuse when absent, closed or retiring. Never return the engine root/VDE.
 * Provider context must survive through provider revocation and SDK close. */
GM_U32 gm_speech_name_dialogue_source(GM_SPEECH_NAME*,void*,GM_U32(*)(void*,GM_U32*),GM_U32);
/* Fully initialized engine plus a live dialogue source. A root/PPL/VDE
 * alone cannot service this getter. GM_OK/null means no current name.
 * Nonzero result stops caller.
 * Returned SDK memory is borrowed: copy immediately, never free it. */
GM_U32 gm_speech_name_borrow(void*,const char**);
void gm_speech_name_revoke(GM_SPEECH_NAME*);
/* Requires revocation plus successful engine close. Do not retire storage
 * while any SDK/generic callback retains this context. */
GM_U32 gm_speech_name_close(GM_SPEECH_NAME*);
#endif
