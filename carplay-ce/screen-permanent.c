/* SPDX-License-Identifier: GPL-3.0-or-later
 * Resource vocabulary follows pinned public receiver/phone implementations;
 * separate permanent and borrow ownership follows Apple's WWDC16/723 model. */
#include "screen-permanent.h"
uint32_t cp_screen_permanent(CP_SCREEN_RESOURCE*c,uint32_t take,uint32_t now,uint32_t*sequence){
 CP_BP_ENTRY resource[5],param,fields[2];CP_BP_VALUE item,root;uint32_t count=2;
 if(sequence)*sequence=0;if(!c||!sequence||take>1)return CP_EVENT_INVALID;
 (void)cp_screen_resource_allowed(c);if(!c->active)return CP_EVENT_STALE;
 resource[0]=(CP_BP_ENTRY){(const uint8_t*)"resourceID",10,{CP_BP_UINT,0,1,0}};
 resource[1]=(CP_BP_ENTRY){(const uint8_t*)"transferType",12,{CP_BP_UINT,0,take?1:2,0}};
 if(take){resource[2]=(CP_BP_ENTRY){(const uint8_t*)"transferPriority",16,{CP_BP_UINT,0,500,0}};resource[3]=(CP_BP_ENTRY){(const uint8_t*)"takeConstraint",14,{CP_BP_UINT,0,500,0}};resource[4]=(CP_BP_ENTRY){(const uint8_t*)"borrowConstraint",16,{CP_BP_UINT,0,100,0}};count=5;}
 item=(CP_BP_VALUE){CP_BP_DICT,count,0,resource};param=(CP_BP_ENTRY){(const uint8_t*)"resources",9,{CP_BP_ARRAY,1,0,&item}};
 fields[0]=(CP_BP_ENTRY){(const uint8_t*)"type",4,{CP_BP_STRING,11,0,"changeModes"}};fields[1]=(CP_BP_ENTRY){(const uint8_t*)"params",6,{CP_BP_DICT,1,0,&param}};root=(CP_BP_VALUE){CP_BP_DICT,2,0,fields};return cp_event_service_command(c->service,&root,now,sequence);
}
