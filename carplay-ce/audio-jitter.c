/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio-jitter.h"
static void aj_zero(void*p,uint32_t n){uint32_t i;volatile uint8_t*b=p;for(i=0;i<n;i++)b[i]=0;}
void cp_jitter_stop(CP_AUDIO_JITTER*c){if(c)aj_zero(c,sizeof *c);}
uint32_t cp_jitter_begin(CP_AUDIO_JITTER*c,uint32_t epoch,uint32_t rate,uint32_t channels,uint32_t frames,uint32_t target){if(!c||c->active||!epoch||(rate!=8000&&rate!=16000&&rate!=22050&&rate!=24000&&rate!=44100&&rate!=48000)||!channels||channels>2||!frames||frames>rate/20||frames*channels*2>CP_JITTER_BYTES||target<20||target>120)return 2;
 cp_jitter_stop(c);c->active=1;c->epoch=epoch;c->rate=rate;c->channels=channels;c->frames=frames;c->bytes=frames*channels*2;c->target_ms=target;return 0;}
uint32_t cp_jitter_push(CP_AUDIO_JITTER*c,uint32_t epoch,uint32_t sample,const uint8_t*p,uint32_t bytes,uint32_t now){int32_t delta;uint32_t slot,i,index;
 if(!c||!c->active||c->epoch!=epoch||!p||bytes!=c->bytes)return 2;
 if(!c->started){c->anchor=sample;c->at=now;c->next=0;c->started=1;}
 delta=(int32_t)(sample-c->anchor);if(delta<0||((uint32_t)delta%c->frames)){c->late++;return 3;}index=(uint32_t)delta/c->frames;
 if(index<c->next){c->late++;return 3;}if(index-c->next>=CP_JITTER_SLOTS)return 6;
 slot=index%CP_JITTER_SLOTS;if(c->slots[slot].valid){c->duplicates++;return 8;}
 /* Reject packets already more than one duration behind their playout time. */
 if((int32_t)(now-c->at)>(int32_t)(c->target_ms+(uint64_t)(index+1)*c->frames*1000/c->rate)){c->late++;return 3;}
 c->slots[slot].sample=sample;for(i=0;i<bytes;i++)c->slots[slot].pcm[i]=p[i];c->slots[slot].valid=1;c->queued++;return 0;
}
uint32_t cp_jitter_pop(CP_AUDIO_JITTER*c,uint32_t epoch,uint8_t*out,uint32_t cap,uint32_t*bytes,uint32_t*sample,uint32_t now){uint32_t due,slot,i;if(bytes)*bytes=0;if(sample)*sample=0;
 if(!c||!c->active||c->epoch!=epoch||!out||!bytes||!sample||cap<c->bytes||cap>CP_JITTER_BYTES)return 2;if(!c->started)return 1;
 due=c->at+c->target_ms+(uint32_t)((uint64_t)c->next*c->frames*1000/c->rate);if((int32_t)(now-due)<0)return 1;
 /* A stalled consumer drops expired timeline slots instead of bursting audio. */
 if((uint32_t)(now-due)>250){cp_jitter_stop(c);return 3;}
 slot=c->next%CP_JITTER_SLOTS;*sample=c->anchor+c->next*c->frames;*bytes=c->bytes;
 if(c->slots[slot].valid){for(i=0;i<c->bytes;i++)out[i]=c->slots[slot].pcm[i];aj_zero(&c->slots[slot],sizeof c->slots[slot]);c->queued--;}
 else{aj_zero(out,c->bytes);c->underruns++;}if(c->next>=0x7fffffffu/c->frames){cp_jitter_stop(c);return 6;}c->next++;return 0;
}
