#include "camera-signal.h"
GM_U32 gm_camera_signal_parse(GM_U32 read_ok,const void*data,GM_U32 bytes,int*present){GM_U8 raw;
 if(!present)return GM_INVALID;*present=-1;
 if(!read_ok)return GM_UNKNOWN;
 if(!data||bytes!=1)return GM_INVALID;
 raw=*(const GM_U8*)data;
 /* LibVideo 0x101d64: 0x4B is explicitly absent even though bit0 is set. */
 *present=raw!=0x4b&&(raw&1)!=0;return GM_OK;
}
