/* SPDX-License-Identifier: GPL-3.0-or-later
 * Public modesChanged schema: CarDeck, MIT, AirPlayClient.kt at
 * 503ed3730d5a9365272294b79306cea5fcce115b; independent bounded adaptation. */
#include "screen-resource.h"
static uint32_t sr_current(const CP_SCREEN_RESOURCE*c){CP_EVENT_SERVICE*s;if(!c||!c->active||!(s=c->service)||!s->active||s->epoch!=c->epoch||s->generation!=c->generation||!s->lease||*s->lease!=c->generation||!s->event||!s->event->active||s->event->epoch!=c->epoch||s->event->generation!=c->generation||s->event->config.lease!=s->lease||!s->event->committed||!s->event->started||!s->event->control||!s->event->control->active||s->event->control->epoch!=c->epoch||!s->event->control->encrypted)return 0;return 1;}
void cp_screen_resource_stop(CP_SCREEN_RESOURCE*c){if(c)cp_crypto_wipe(c,sizeof(*c));}
uint32_t cp_screen_resource_begin(CP_SCREEN_RESOURCE*c,CP_EVENT_SERVICE*s){CP_SCREEN_RESOURCE fresh={0};if(!c||!s||c->active||c->service||!s->epoch||!s->generation)return CP_EVENT_INVALID;fresh.service=s;fresh.epoch=s->epoch;fresh.generation=s->generation;fresh.active=1;if(!sr_current(&fresh))return CP_EVENT_STALE;*c=fresh;return 0;}
uint32_t cp_screen_resource_allowed(CP_SCREEN_RESOURCE*c){if(!sr_current(c)){cp_screen_resource_stop(c);return 0;}return c->known&&c->entity==CP_SCREEN_PHONE;}
static int sr_span(CP_RTSP_SPAN s,uint32_t n){return s.offset<=n&&s.bytes<=n-s.offset;}
static int sr_text(const uint8_t*p,CP_RTSP_SPAN v,const char*s){uint32_t i;for(i=0;i<v.bytes;i++)if(!s[i]||p[v.offset+i]!=(uint8_t)s[i])return 0;return !s[v.bytes];}
static int sr_type(CP_BP_VIEW*p,uint32_t id){uint8_t s[32];uint32_t n,i;static const char type[]="modesChanged";if(cp_bpv_ascii(p,id,s,sizeof s,&n)||n!=sizeof type-1)return 0;for(i=0;i<n;i++)if(s[i]!=(uint8_t)type[i])return 0;return 1;}
static int sr_uint(CP_BP_VIEW*p,uint32_t id,uint64_t*out){return p->nodes[id].type==CP_BP_UINT&&!cp_bpv_uint(p,id,out);}
uint32_t cp_screen_resource_request(CP_SCREEN_RESOURCE*c,CP_BP_VIEW*p,const uint8_t*raw,const CP_EVENT_MESSAGE_VIEW*v){uint32_t status=400,id,params,array,item,i,found=0,entity=0,permanent=0;uint64_t n;if(!p)return 400;cp_bpv_stop(p);if(!sr_current(c)){cp_screen_resource_stop(c);return 470;}
 if(!raw||!v||v->kind!=CP_MESSAGE_REQUEST||v->bytes>CP_RTSP_MAX||!sr_span(v->body,v->bytes)||!sr_span(v->request.method,v->bytes)||!sr_span(v->request.path,v->bytes)||!sr_span(v->content_type,v->bytes))return 400;
 if(!sr_text(raw,v->request.method,"POST")||!sr_text(raw,v->request.path,"/command"))return 404;
 if(!v->body.bytes||cp_bpv_open(p,raw+v->body.offset,v->body.bytes)||cp_bpv_find(p,p->root,"type",&id))goto done;
 if(!sr_type(p,id)){status=404;goto done;}
 if(v->body.bytes>CP_EVENT_COMMAND_MAX||!sr_text(raw,v->content_type,"application/x-apple-binary-plist")||cp_bpv_find(p,p->root,"params",&params)||p->nodes[params].type!=CP_BP_DICT)goto done;
 status=cp_bpv_find(p,params,"resources",&array);if(status==CP_BPV_MISSING){status=404;goto done;}if(status||p->nodes[array].type!=CP_BP_ARRAY||p->nodes[array].count>16){status=400;goto done;}status=400;
 for(i=0;i<p->nodes[array].count;i++){if(cp_bpv_item(p,array,i,&item)||p->nodes[item].type!=CP_BP_DICT||cp_bpv_find(p,item,"resourceID",&id)||!sr_uint(p,id,&n))goto done;if(n!=1)continue;if(found++)goto done;
  if(cp_bpv_find(p,item,"entity",&id)||!sr_uint(p,id,&n)||n>2)goto done;entity=(uint32_t)n;
  id=0;status=cp_bpv_find(p,item,"permanentEntity",&id);if(!status){if(!sr_uint(p,id,&n)||n>2){status=400;goto done;}permanent=(uint32_t)n;}else if(status!=CP_BPV_MISSING){status=400;goto done;}else permanent=c->known?c->permanent:0;status=400;
 }
 if(!found){status=404;goto done;}if(c->accepted==0xffffffffu||((!c->known||entity!=c->entity||permanent!=c->permanent)&&c->revision==0xffffffffu)){status=500;goto done;}
 if(!c->known||entity!=c->entity||permanent!=c->permanent)c->revision++;c->known=1;c->entity=entity;c->permanent=permanent;c->accepted++;status=200;
done:cp_bpv_stop(p);return status;
}
