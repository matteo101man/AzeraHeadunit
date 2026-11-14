#ifndef GM_BRIGHTNESS_CE_H
#define GM_BRIGHTNESS_CE_H
#include "protocol.h"
typedef struct {
 void*window;
 GM_U32 action,wanted,actual,valid,error,write_attempted;
 int set_return,get_return,release_return;
} GM_BRIGHTNESS_JOB;
GM_U32 gm_brightness_ce_run(void*);
#endif
