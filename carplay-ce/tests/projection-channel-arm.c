/* Original production-channel crypto fixture plus explicit media/profile policy. */
#include "control-channel-arm.c"
#include "projection-channel.h"
CP_PROJECTION_INFO projection={3,15,800,480,154,86,15,"b7e6c5a0-1111-4000-8000-000000000001"};
static uint32_t media_prepare(void*u,uint32_t e,const uint8_t*p,uint32_t n,uint32_t now,const uint8_t**out,uint32_t*bytes,uint32_t*cookie){(void)u;(void)e;(void)p;(void)n;(void)now;*out=0;*bytes=*cookie=0;return 500;}
static uint32_t media_commit(void*u,uint32_t e,uint32_t t,uint32_t now){(void)u;(void)e;(void)t;(void)now;return 0;}
static uint32_t media_teardown(void*u,uint32_t e,const uint8_t*p,uint32_t n,uint32_t now){(void)u;(void)e;(void)p;(void)n;(void)now;return 200;}
static void media_stop(void*u){(void)u;}
static const CP_CHANNEL_MEDIA media={media_prepare,media_commit,media_teardown,media_stop};
uint32_t Bind(uint32_t op){switch(op){case 0:return cp_channel_media_bind(&channel,&media,0);case 1:return cp_channel_projection_bind(&channel,&projection);case 2:return channel.info_encode!=0;case 3:return channel.info_build.bytes;case 4:return cp_channel_info_bind(&channel,0,0);case 5:return cp_channel_projection_bind(&channel,0);}return 99;}
