#ifndef GM_MODE_H
#define GM_MODE_H
#include "protocol.h"
/* Source/mode coordinator recovered from original LibSystem 10224C/102374/
 * 102B4C/102F5C/102800/10302C/102D08/102D90. Subsystem effects go through the
 * port; ModeStart results are the subsystem's own synchronous answer. */
enum { GM_MODE_NONE=0,GM_MODE_RADIO=1,GM_MODE_IPOD=5,GM_MODE_XM=6,GM_MODE_CD=9,
       GM_MODE_AUX=0x12,GM_MODE_USB=0x14,GM_MODE_LOCAL=0x20,GM_MODE_TMU=0x21 };
#define GM_MODE_NO_ARGUMENT (-1)
typedef struct {
 void*context;
 int (*start)(void*,GM_U32 mode,int argument);
 void (*end)(void*,GM_U32 mode,GM_U32 handoff);
 /* Controller notification E0 02 <code> <value>; return value ignored as in OEM. */
 void (*send)(void*,GM_U32 code,GM_U32 value);
 void (*authority)(void*,GM_U32 value);
 void (*refresh)(void*);
 void (*backup)(void*);
 void (*lcd_save)(void*,GM_U32);
} GM_MODE_PORT;
typedef struct { int selected; GM_U32 acc,restart,previous_power,power,authority; } GM_MODE;
void gm_mode_reset(GM_MODE*);
void gm_mode_set_authority(GM_MODE*,const GM_MODE_PORT*,GM_U32);
int gm_mode_start(GM_MODE*,const GM_MODE_PORT*,GM_U32,int);
void gm_mode_end(GM_MODE*,const GM_MODE_PORT*,GM_U32,GM_U32);
int gm_mode_switch(GM_MODE*,const GM_MODE_PORT*,GM_U32,int);
int gm_mode_dispatch(GM_MODE*,const GM_MODE_PORT*,GM_U32);
void gm_mode_power(GM_MODE*,GM_U32);
int gm_mode_source_on(GM_MODE*,const GM_MODE_PORT*,GM_U32);
int gm_mode_acc_off(GM_MODE*,const GM_MODE_PORT*);
int gm_mode_power_off(GM_MODE*,const GM_MODE_PORT*,GM_U32,GM_U32);
/* Complete E0 application packet: 0x14 source-on, 0x15 power-off, 0x11 ACC-off.
 * Returns GM_UNAVAILABLE for other packets, GM_INVALID for malformed ones;
 * otherwise stores the original signed handler return in *out. */
GM_U32 gm_mode_receive(GM_MODE*,const GM_MODE_PORT*,const GM_U8*,GM_U32,int*);
#endif
