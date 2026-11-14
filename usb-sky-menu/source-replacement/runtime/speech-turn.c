#include "speech-turn.h"
static void gm_turn_zero(void*p,GM_U32 n){GM_U8*b=p;while(n--)*b++=0;}
void gm_speech_turn_init(GM_SPEECH_TURN*t){if(t)gm_turn_zero(t,sizeof *t);}
GM_U32 gm_speech_turn_clear(GM_SPEECH_TURN*t){if(!t)return GM_INVALID;if(t->phase==GM_TURN_CAPTURING)return GM_BUSY;if(t->phase==GM_TURN_UNKNOWN)return GM_UNKNOWN;gm_turn_zero(t,sizeof *t);return GM_OK;}
GM_U32 gm_speech_turn_collect(GM_SPEECH_TURN*t,GM_SPEECH_RESULT*r,GM_U32 epoch,GM_U32 context,GM_SPEECH_SLOT*scratch){GM_U32 e,closed;GM_SPEECH_SESSION*s;
 if(!t||!r||!epoch||!scratch||context<GM_FLOW_PHONE||context>GM_FLOW_MENU)return GM_INVALID;
 if(t->phase==GM_TURN_UNKNOWN||r->phase==GM_RESULT_UNKNOWN)return GM_UNKNOWN;
 if(t->phase!=GM_TURN_EMPTY)return GM_BUSY;
 s=r->session;if(epoch!=r->epoch||!s||epoch!=s->epoch)return GM_REJECTED;
 if(s->phase==GM_SESSION_UNKNOWN)return GM_UNKNOWN;
 if(r->phase!=GM_RESULT_BOUND||r->handle||s->result_live||s->run_active||s->stop_active)return GM_BUSY;
 if(!s->completed||s->run_error||s->stop_error||!r->create||!r->borrow||!r->slot||!r->close||r->error)return GM_UNAVAILABLE;
 gm_turn_zero(scratch,sizeof *scratch);t->phase=GM_TURN_CAPTURING;t->epoch=epoch;
 e=gm_speech_result_create(r,epoch);
 if(e!=GM_OK){t->error=r->error;t->phase=e==GM_UNKNOWN?GM_TURN_UNKNOWN:GM_TURN_EMPTY;return e;}
 e=gm_speech_frame_from_result(r,epoch,context,&t->frame,scratch);t->error=r->error;t->disposition=e;
 closed=gm_speech_result_close(r);
 if(closed!=GM_OK){gm_turn_zero(&t->frame,sizeof t->frame);t->error=r->error;t->phase=GM_TURN_UNKNOWN;return GM_UNKNOWN;}
 t->phase=GM_TURN_READY;
 /* A getter error is not an unsupported command. Known live result is closed
  * first; the SDK diagnostic remains attached to both result and turn. */
 if(t->error)return e==GM_OK?GM_UNAVAILABLE:e;
 return e==GM_OK||e==GM_UNAVAILABLE?GM_OK:e;
}
