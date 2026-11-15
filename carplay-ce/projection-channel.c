/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "projection-channel.h"
static uint32_t pc_info(CP_BP_BUILD*b,const CP_RECEIVER_INFO*c,void*p){return cp_projection_info(b,c,(const CP_PROJECTION_INFO*)p);}
uint32_t cp_channel_projection_bind(CP_CONTROL_CHANNEL*c,const CP_PROJECTION_INFO*p){uint32_t r;if(!c||!p||!c->active||!c->media||c->info_encode||c->requests||c->responses||c->stream.bytes||c->response.bytes||c->pair.epoch||c->setup.epoch||c->encrypted||c->input_closed)return CP_CHANNEL_INVALID;
 r=cp_projection_info(&c->info_build,&c->info,p);cp_crypto_wipe(&c->info_build,sizeof c->info_build);if(r)return CP_CHANNEL_INVALID;return cp_channel_info_bind(c,pc_info,(void*)p);
}
