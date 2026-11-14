/* SPDX-License-Identifier: GPL-3.0-or-later
 * Field names based on LIVI info.rs by Lasse Heitgres. */
#include "receiver-info.h"
static uint32_t info_length(const char*p,uint32_t cap){uint32_t n=0;while(n<cap&&p[n])n++;return n;}
uint32_t cp_receiver_info(CP_BP_BUILD*b,const CP_RECEIVER_INFO*c){CP_BP_ENTRY entries[12];CP_BP_VALUE root,empty={CP_BP_ARRAY,0,0,0};const char*strings[5];uint32_t caps[5]={64,96,96,96,96},lengths[5],i;
 static const char*keys[12]={"sourceVersion","features","statusFlags","model","manufacturer","deviceID","name","bluetoothIDs","nightMode","rightHandDrive","displays","hidDevices"};
 if(!b)return CP_BP_INVALID;if(!c||c->night>1||c->right_hand_drive>1)return cp_bplist_encode(b,0);
 strings[0]=c->source_version;strings[1]=c->model;strings[2]=c->manufacturer;strings[3]=c->device_id;strings[4]=c->name;
 for(i=0;i<5;i++){lengths[i]=info_length(strings[i],caps[i]);if(!lengths[i]||lengths[i]==caps[i])return cp_bplist_encode(b,0);}
 for(i=0;i<12;i++){entries[i].key=(const uint8_t*)keys[i];entries[i].bytes=info_length(keys[i],32);entries[i].value=empty;}
 entries[0].value=(CP_BP_VALUE){CP_BP_STRING,lengths[0],0,strings[0]};entries[1].value=(CP_BP_VALUE){CP_BP_UINT,0,0,0};entries[2].value=(CP_BP_VALUE){CP_BP_UINT,0,4,0};
 for(i=0;i<4;i++)entries[i+3].value=(CP_BP_VALUE){CP_BP_STRING,lengths[i+1],0,strings[i+1]};
 entries[8].value=(CP_BP_VALUE){CP_BP_BOOL,0,c->night,0};entries[9].value=(CP_BP_VALUE){CP_BP_BOOL,0,c->right_hand_drive,0};root=(CP_BP_VALUE){CP_BP_DICT,12,0,entries};return cp_bplist_encode(b,&root);
}
