/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio-resource-gate.h"
static uint32_t arg_span(const void*p,uint32_t n){return p&&(uintptr_t)p<=UINTPTR_MAX-n;}
static uint32_t arg_overlap(const void*a,uint32_t an,const void*b,uint32_t bn){return (uintptr_t)a<(uintptr_t)b+bn&&(uintptr_t)b<(uintptr_t)a+an;}
void cp_audio_resource_gate_stop(CP_AUDIO_RESOURCE_GATE*c){uint32_t next;if(!c)return;next=c->next_generation;cp_crypto_wipe(c,sizeof(*c));c->next_generation=next;}
uint32_t cp_audio_resource_gate_begin(CP_AUDIO_RESOURCE_GATE*c,CP_AUDIO_RESOURCE*r,const uint32_t*factory){uint32_t next;
 if(!c||!r||!arg_span(factory,4)||c->active||c->resource||c->factory_lease||c->output_lease||arg_overlap(c,sizeof(*c),r,sizeof(*r))||arg_overlap(c,sizeof(*c),factory,4)||arg_overlap(r,sizeof(*r),factory,4))return CP_AUDIO_INVALID;
 if(!cp_audio_resource_valid(r))return CP_AUDIO_STALE;next=c->next_generation;if(next==0xffffffffu)return CP_AUDIO_LIMIT;cp_crypto_wipe(c,sizeof(*c));c->next_generation=next;c->resource=r;c->factory_lease=factory;c->epoch=r->epoch;c->generation=r->generation;c->active=1;return 0;
}
uint32_t cp_audio_resource_gate_step(CP_AUDIO_RESOURCE_GATE*c){uint32_t factory,wanted;if(!c||!c->active||!c->resource||!c->factory_lease)return CP_AUDIO_CLOSED;
 if(c->resource->epoch!=c->epoch||c->resource->generation!=c->generation){cp_audio_resource_gate_stop(c);return CP_AUDIO_STALE;}
 if(!cp_audio_resource_valid(c->resource)){cp_audio_resource_gate_stop(c);return CP_AUDIO_STALE;}
 factory=*c->factory_lease;wanted=factory&&cp_audio_resource_allowed(c->resource);
 if(c->output_lease&&(!wanted||factory!=c->factory_generation)){c->output_lease=0;c->factory_generation=0;if(c->revocations!=0xffffffffu)c->revocations++;}
 if(!wanted)return CP_AUDIO_WAIT;if(c->output_lease)return 0;
 if(c->next_generation==0xffffffffu||c->grants==0xffffffffu)return CP_AUDIO_LIMIT;
 c->output_lease=++c->next_generation;c->factory_generation=factory;c->grants++;return 0;
}
