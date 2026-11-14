#ifndef GM_SPEECH_VDE_H
#define GM_SPEECH_VDE_H
#include "protocol.h"
#define GM_VDE_SLOTS 10u
typedef struct {
 GM_U32 epoch,sequence,count,mask;
 char command[512],slots[GM_VDE_SLOTS][512];
} GM_SPEECH_VDE_COMMAND;
typedef struct {
 void*context;
 /* Serialized synchronous provider: interpret/reject the copied command.
  * GM_OK confirms processing, not hardware completion. No default sink. */
 GM_U32(*command)(void*,const GM_SPEECH_VDE_COMMAND*);
} GM_SPEECH_VDE_API;
typedef struct {
 GM_U32 bound,armed,epoch,busy,failed,error,cause_error,sequence;
 GM_U32 table[7];GM_SPEECH_VDE_API api;GM_SPEECH_VDE_COMMAND record;
} GM_SPEECH_VDE;
void gm_speech_vde_init(GM_SPEECH_VDE*);
/* Keep owner/table/path/record storage alive through confirmed SDK close.
 * All calls, provider execution and retirement require one owner worker. */
GM_U32 gm_speech_vde_bind(GM_SPEECH_VDE*,const GM_SPEECH_VDE_API*,GM_U32);
void gm_speech_vde_revoke(GM_SPEECH_VDE*);
#endif
