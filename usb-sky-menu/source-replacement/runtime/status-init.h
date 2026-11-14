#ifndef GM_STATUS_INIT_H
#define GM_STATUS_INIT_H
#include "protocol.h"
/* Factory media-registration status requests. Submission is not initialization
 * readiness and these packets have no transaction IDs or correlated replies. */
enum { GM_INIT_DETACHED,GM_INIT_PENDING,GM_INIT_SUBMITTED,GM_INIT_UNKNOWN,GM_INIT_CANCELLED };
typedef struct {GM_U32 phase,epoch,next,inflight,submitted,error,started_at,deadline_ms;} GM_STATUS_INIT;
void gm_init_reset(GM_STATUS_INIT*);
void gm_init_detach(GM_STATUS_INIT*);
int gm_init_begin(GM_STATUS_INIT*,GM_U32,GM_U32);
int gm_init_next(GM_STATUS_INIT*,GM_U8*,GM_U32*,GM_U32*);
int gm_init_written(GM_STATUS_INIT*,GM_U32,GM_U32,int,GM_U32,GM_U32);
void gm_init_tick(GM_STATUS_INIT*,GM_U32);
void gm_init_abort(GM_STATUS_INIT*,GM_U32);
#endif
