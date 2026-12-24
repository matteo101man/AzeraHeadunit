/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AZPC_AGENT_H
#define AZPC_AGENT_H
#include "ce-files.h"
enum {AZPC_LIST_DIR=1,AZPC_READ,AZPC_BEGIN,AZPC_WRITE,AZPC_COMMIT,AZPC_CANCEL,AZPC_CAPTURE,AZPC_PIXELS,AZPC_INPUT,AZPC_RELEASE,AZPC_CLOSE,AZPC_EXEC};
typedef struct {AZPC_FILES files;void*dc,*memory,*bitmap,*previous;uint8_t*pixels;uint32_t width,height,frame,selected;uint8_t keys[256];uint32_t buttons;} AZPC_AGENT;
/* Authenticated single owner only. Request op/id followed by bounded binary
 * arguments; response op|0x80000000/id/status/CE-error then payload. */
uint32_t azpc_dispatch(AZPC_AGENT*,const uint8_t*,uint32_t,uint8_t*,uint32_t*);
uint32_t azpc_agent_close(AZPC_AGENT*);
#endif
