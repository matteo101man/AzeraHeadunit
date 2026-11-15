/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "mirror-rgb565.h"
static uint32_t mr_word(const uint8_t*p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void mr_zero(uint8_t*p,uint32_t n){volatile uint8_t*v=p;while(n--)*v++=0;}
void cp_mirror_rgb565_stop(CP_MIRROR_RGB565*c){if(!c)return;if(c->pixels)mr_zero(c->pixels,c->capacity);c->pixels=0;c->capacity=c->epoch=c->active=c->used=c->width=c->height=c->ready=c->at=0;c->stamp=c->last_stamp=0;}
uint32_t cp_mirror_rgb565_begin(CP_MIRROR_RGB565*c,uint32_t epoch,uint8_t*p,uint32_t n){if(!c||!epoch||!p||n<512||n>768000||(uintptr_t)p>UINTPTR_MAX-n||(uintptr_t)c>UINTPTR_MAX-sizeof(*c)||((uintptr_t)p<(uintptr_t)c+sizeof(*c)&&(uintptr_t)c<(uintptr_t)p+n)||c->active||c->pixels)return CP_MIRROR_INVALID;mr_zero(p,n);c->pixels=p;c->capacity=n;c->epoch=epoch;c->active=1;c->used=c->width=c->height=c->ready=c->at=c->frames=0;c->stamp=c->last_stamp=0;return 0;}
static uint32_t mr_fail(CP_MIRROR_RGB565*c){cp_mirror_rgb565_stop(c);return CP_MIRROR_INVALID;}
uint32_t cp_mirror_rgb565_feed(CP_MIRROR_RGB565*c,uint32_t epoch,const uint8_t*p,uint32_t n,uint32_t now){uint32_t w,h,off,total,i;uint64_t stamp;
 if(!c||!c->active)return CP_MIRROR_CLOSED;if(c->epoch!=epoch)return CP_MIRROR_STALE;
 if((c->used||c->ready)&&(uint32_t)(now-c->at)>10000)return mr_fail(c);
 if(!p||n<25||n>32768||(uintptr_t)p>UINTPTR_MAX-n||((uintptr_t)p<(uintptr_t)c->pixels+c->capacity&&(uintptr_t)c->pixels<(uintptr_t)p+n)||((uintptr_t)p<(uintptr_t)c+sizeof(*c)&&(uintptr_t)c<(uintptr_t)p+n))return mr_fail(c);
 if(c->ready)return CP_MIRROR_WAIT;
 w=mr_word(p+4);h=mr_word(p+8);stamp=(uint64_t)mr_word(p+12)|(uint64_t)mr_word(p+16)<<32;off=mr_word(p+20);
 if(mr_word(p)!=3||!w||!h||(w&1)||(h&1)||w>800||h>480)return mr_fail(c);total=w*h*2;
 if(total>c->capacity||!stamp||stamp<=c->last_stamp||off>total||n-24>total-off)return mr_fail(c);
 if(off==0){if(c->used&&stamp<=c->stamp)return mr_fail(c);mr_zero(c->pixels,c->capacity);c->used=0;c->width=w;c->height=h;c->stamp=stamp;c->at=now;}
 if(off!=c->used||stamp!=c->stamp||w!=c->width||h!=c->height)return mr_fail(c);
 for(i=24;i<n;i++)c->pixels[c->used++]=p[i];if(c->used==total){c->ready=1;c->last_stamp=stamp;c->frames++;}return 0;
}
uint32_t cp_mirror_rgb565_consume(CP_MIRROR_RGB565*c,uint32_t epoch,uint32_t now){if(!c||!c->active)return CP_MIRROR_CLOSED;if(epoch!=c->epoch)return CP_MIRROR_STALE;if(!c->ready)return CP_MIRROR_WAIT;if((uint32_t)(now-c->at)>10000)return mr_fail(c);mr_zero(c->pixels,c->capacity);c->ready=c->used=0;return 0;}
