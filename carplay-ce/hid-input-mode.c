/* SPDX-License-Identifier: GPL-3.0-or-later
 * Command shape from public CarDeck AirPlayClient.kt, MIT, commit
 * 503ed3730d5a9365272294b79306cea5fcce115b; independently implemented. */
#include "hid-input-mode.h"
static uint32_t hm_current(const CP_HID_INPUT_MODE*c){CP_EVENT_SERVICE*s;if(!c||!c->active||!(s=c->service)||!s->active||s->epoch!=c->epoch||s->generation!=c->generation||!s->lease||*s->lease!=c->generation||!s->event||!s->event->active||s->event->epoch!=c->epoch||s->event->generation!=c->generation||!s->event->committed||!s->event->started||!s->event->control||!s->event->control->active||s->event->control->epoch!=c->epoch||!s->event->control->encrypted)return 0;return 1;}
void cp_hid_mode_stop(CP_HID_INPUT_MODE*c){if(c)cp_crypto_wipe(c,sizeof(*c));}
uint32_t cp_hid_mode_begin(CP_HID_INPUT_MODE*c,CP_EVENT_SERVICE*s){CP_HID_INPUT_MODE fresh={0};if(!c||!s||c->active||c->service||!s->epoch||!s->generation)return CP_EVENT_INVALID;fresh.service=s;fresh.epoch=s->epoch;fresh.generation=s->generation;fresh.active=1;if(!hm_current(&fresh))return CP_EVENT_STALE;*c=fresh;return 0;}
uint32_t cp_hid_mode_ready(CP_HID_INPUT_MODE*c){if(!hm_current(c)){cp_hid_mode_stop(c);return 0;}return c->armed;}
static int hm_span(CP_RTSP_SPAN s,uint32_t n){return s.offset<=n&&s.bytes<=n-s.offset;}
static int hm_text(const uint8_t*p,CP_RTSP_SPAN span,const char*s){uint32_t i;for(i=0;i<span.bytes;i++)if(!s[i]||p[span.offset+i]!=(uint8_t)s[i])return 0;return !s[span.bytes];}
static int hm_string(CP_BP_VIEW*v,uint32_t id,const char*s){uint8_t text[32];uint32_t n,i;if(cp_bpv_ascii(v,id,text,sizeof text,&n))return 0;for(i=0;i<n;i++)if(!s[i]||text[i]!=(uint8_t)s[i])return 0;return !s[n];}
uint32_t cp_hid_mode_request(CP_HID_INPUT_MODE*c,CP_BP_VIEW*parser,const uint8_t*p,const CP_EVENT_MESSAGE_VIEW*v){uint32_t status=400,id,params;uint64_t mode;if(!parser)return 400;cp_bpv_stop(parser);
 if(!hm_current(c)){cp_hid_mode_stop(c);return 470;}
 if(!p||!v||v->kind!=CP_MESSAGE_REQUEST||v->bytes>CP_RTSP_MAX||!hm_span(v->body,v->bytes)||!hm_span(v->request.method,v->bytes)||!hm_span(v->request.path,v->bytes)||!hm_span(v->content_type,v->bytes))return 400;
 if(!hm_text(p,v->request.method,"POST")||!hm_text(p,v->request.path,"/command"))return 404;
 if(!v->body.bytes||cp_bpv_open(parser,p+v->body.offset,v->body.bytes))goto done;
 if(cp_bpv_find(parser,parser->root,"type",&id))goto done;if(!hm_string(parser,id,"hidSetInputMode")){status=404;goto done;}
 if(v->body.bytes>CP_EVENT_COMMAND_MAX||!hm_text(p,v->content_type,"application/x-apple-binary-plist"))goto done;
 if(cp_bpv_find(parser,parser->root,"params",&params)||parser->nodes[params].type!=CP_BP_DICT||cp_bpv_find(parser,params,"uuid",&id))goto done;
 if(!hm_string(parser,id,"2a2a2a2a")){status=404;goto done;}
 if(cp_bpv_find(parser,params,"hidInputMode",&id)||parser->nodes[id].type!=CP_BP_UINT||cp_bpv_uint(parser,id,&mode)||mode!=0)goto done;
 if(c->accepted==0xffffffffu){status=500;goto done;}if(!c->armed){c->armed=1;c->changes++;}c->accepted++;status=200;
done:cp_bpv_stop(parser);return status;
}
