#ifndef GM_CAMERA_SIGNAL_H
#define GM_CAMERA_SIGNAL_H
#include "protocol.h"
/* Parse an owned, initialized CAM1 query result only. A signal bit is not a
 * frame, presentation confirmation, or camera-resource ownership grant. */
GM_U32 gm_camera_signal_parse(GM_U32,const void*,GM_U32,int*);
#endif
