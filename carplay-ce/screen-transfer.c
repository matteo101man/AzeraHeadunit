/* SPDX-License-Identifier: GPL-3.0-or-later
 * Shape based on LIVI video_playback.rs by Lasse Heitgres. */
#include "screen-transfer.h"
uint32_t cp_screen_transfer(CP_SCREEN_RESOURCE*c,uint32_t borrow,const char*id,uint32_t now,uint32_t*sequence){CP_BP_ENTRY resource[5],param,fields[2];CP_BP_VALUE item,root;uint32_t n=0,count=3;if(sequence)*sequence=0;if(!c||!id||!sequence||borrow>1)return CP_EVENT_INVALID;
 while(n<96&&id[n]){if((uint8_t)id[n]<32||(uint8_t)id[n]>126)return CP_EVENT_INVALID;n++;}if(!n||n==96)return CP_EVENT_INVALID;
 (void)cp_screen_resource_allowed(c);if(!c->active)return CP_EVENT_STALE;
 resource[0]=(CP_BP_ENTRY){(const uint8_t*)"resourceID",10,{CP_BP_UINT,0,1,0}};resource[1]=(CP_BP_ENTRY){(const uint8_t*)"transferType",12,{CP_BP_UINT,0,borrow?3:4,0}};resource[2]=(CP_BP_ENTRY){(const uint8_t*)"borrowID",8,{CP_BP_STRING,n,0,id}};
 if(borrow){resource[3]=(CP_BP_ENTRY){(const uint8_t*)"transferPriority",16,{CP_BP_UINT,0,500,0}};resource[4]=(CP_BP_ENTRY){(const uint8_t*)"unborrowConstraint",18,{CP_BP_UINT,0,500,0}};count=5;}
 item=(CP_BP_VALUE){CP_BP_DICT,count,0,resource};param=(CP_BP_ENTRY){(const uint8_t*)"resources",9,{CP_BP_ARRAY,1,0,&item}};fields[0]=(CP_BP_ENTRY){(const uint8_t*)"type",4,{CP_BP_STRING,11,0,"changeModes"}};fields[1]=(CP_BP_ENTRY){(const uint8_t*)"params",6,{CP_BP_DICT,1,0,&param}};root=(CP_BP_VALUE){CP_BP_DICT,2,0,fields};return cp_event_service_command(c->service,&root,now,sequence);
}
