/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "media-resources.h"
void cp_media_resources_stop(CP_MEDIA_RESOURCES*c){if(c){cp_screen_resource_stop(&c->screen);cp_audio_resource_stop(&c->audio);}}
uint32_t cp_media_resources_begin(CP_MEDIA_RESOURCES*c,CP_EVENT_SERVICE*s){uint32_t r;if(!c||c->screen.active||c->screen.service||c->audio.active||c->audio.service)return CP_EVENT_INVALID;r=cp_screen_resource_begin(&c->screen,s);if(r)return r;r=cp_audio_resource_begin(&c->audio,s);if(r)cp_media_resources_stop(c);return r;}
uint32_t cp_media_resources_request(CP_MEDIA_RESOURCES*c,CP_BP_VIEW*p,const uint8_t*raw,const CP_EVENT_MESSAGE_VIEW*v){CP_SCREEN_RESOURCE screen;CP_AUDIO_RESOURCE audio;uint32_t sr,ar;
 if(!p)return 400;cp_bpv_stop(p);if(!c||!cp_audio_resource_valid(&c->audio)){if(c)cp_media_resources_stop(c);return 470;}
 /* allowed also withdraws a stale screen binding, without touching its event. */
 cp_screen_resource_allowed(&c->screen);if(!c->screen.active||c->screen.service!=c->audio.service||c->screen.epoch!=c->audio.epoch||c->screen.generation!=c->audio.generation){cp_media_resources_stop(c);return 470;}
 screen=c->screen;audio=c->audio;sr=cp_screen_resource_request(&screen,p,raw,v);ar=cp_audio_resource_request(&audio,p,raw,v);
 if(sr==470||ar==470){cp_media_resources_stop(c);return 470;}
 if(sr!=200&&sr!=404)return sr;if(ar!=200&&ar!=404)return ar;
 if(sr==200)c->screen=screen;if(ar==200)c->audio=audio;return sr==200||ar==200?200:404;
}
