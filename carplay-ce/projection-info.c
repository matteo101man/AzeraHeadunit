/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "projection-info.h"
static uint32_t pi_length(const char*p,uint32_t cap){uint32_t n=0;while(n<cap&&p[n])n++;return n;}
static int pi_uuid(const char*p){uint32_t i;for(i=0;i<36;i++){if(i==8||i==13||i==18||i==23){if(p[i]!='-')return 0;}else if(!((p[i]>='0'&&p[i]<='9')||(p[i]>='a'&&p[i]<='f')||(p[i]>='A'&&p[i]<='F')))return 0;}return !p[36];}
static CP_BP_ENTRY pi_entry(const char*key,CP_BP_VALUE value){CP_BP_ENTRY e={(const uint8_t*)key,0,{0}};e.bytes=pi_length(key,64);e.value=value;return e;}
static CP_BP_VALUE pi_uint(uint64_t n){CP_BP_VALUE v={CP_BP_UINT,0,n,0};return v;}
static CP_BP_VALUE pi_string(const char*p,uint32_t n){CP_BP_VALUE v={CP_BP_STRING,n,0,p};return v;}
uint32_t cp_projection_info(CP_BP_BUILD*b,const CP_RECEIVER_INFO*c,const CP_PROJECTION_INFO*p){
 CP_BP_ENTRY root[15],display[9],hid[7],resource[6],modes;CP_BP_VALUE d,h,r,s,empty={CP_BP_ARRAY,0,0,0};uint8_t descriptor[109];uint32_t n[5],i,required,count=14;
 const char*strings[5];static const uint32_t caps[5]={64,96,96,96,96};
 static const char*keys[12]={"sourceVersion","features","statusFlags","model","manufacturer","deviceID","name","bluetoothIDs","nightMode","rightHandDrive","displays","hidDevices"};
 if(!b)return CP_BP_INVALID;if(!p||(!p->enabled&&!p->backends))return cp_receiver_info(b,c);
 required=CP_PROFILE_VIDEO_BACKEND|CP_PROFILE_EVENT_BACKEND|CP_PROFILE_TIMING_BACKEND;if(p->enabled&CP_PROFILE_TOUCH)required|=CP_PROFILE_INPUT_BACKEND;
 if(!c||c->night>1||c->right_hand_drive>1||!(p->enabled&CP_PROFILE_DISPLAY)||(p->enabled&~7u)||(p->backends&~15u)||(p->backends&required)!=required||p->width<2||p->width>800||p->height<2||p->height>480||!p->width_mm||p->width_mm>2000||!p->height_mm||p->height_mm>2000||!p->max_fps||p->max_fps>60||!pi_uuid(p->display_uuid))return cp_bplist_encode(b,0);
 strings[0]=c->source_version;strings[1]=c->model;strings[2]=c->manufacturer;strings[3]=c->device_id;strings[4]=c->name;
 for(i=0;i<5;i++){n[i]=pi_length(strings[i],caps[i]);if(!n[i]||n[i]==caps[i])return cp_bplist_encode(b,0);}
 for(i=0;i<12;i++)root[i]=pi_entry(keys[i],empty);
 root[0].value=pi_string(strings[0],n[0]);
 /* SCREEN, CARPLAY, CARPLAY_CONTROL, COREUTILS_PAIRING only. */
 root[1].value=pi_uint(((uint64_t)1<<7)|((uint64_t)1<<32)|((uint64_t)1<<37)|((uint64_t)1<<38));root[2].value=pi_uint(4);
 for(i=0;i<4;i++)root[i+3].value=pi_string(strings[i+1],n[i+1]);
 root[8].value=(CP_BP_VALUE){CP_BP_BOOL,0,c->night,0};root[9].value=(CP_BP_VALUE){CP_BP_BOOL,0,c->right_hand_drive,0};
 display[0]=pi_entry("uuid",pi_string(p->display_uuid,36));display[1]=pi_entry("type",pi_uint(110));display[2]=pi_entry("maxFPS",pi_uint(p->max_fps));display[3]=pi_entry("widthPixels",pi_uint(p->width));display[4]=pi_entry("heightPixels",pi_uint(p->height));display[5]=pi_entry("widthPhysical",pi_uint(p->width_mm));display[6]=pi_entry("heightPhysical",pi_uint(p->height_mm));display[7]=pi_entry("features",pi_uint(p->enabled&CP_PROFILE_TOUCH?8:0));display[8]=pi_entry("cornerMasks",(CP_BP_VALUE){CP_BP_BOOL,0,0,0});
 d=(CP_BP_VALUE){CP_BP_DICT,9,0,display};root[10].value=(CP_BP_VALUE){CP_BP_ARRAY,1,0,&d};
 if(p->enabled&CP_PROFILE_TOUCH){if(cp_hid_touch_descriptor(descriptor,p->width,p->height))return cp_bplist_encode(b,0);
  hid[0]=pi_entry("hidProductID",pi_uint(1));hid[1]=pi_entry("hidVendorID",pi_uint(2));hid[2]=pi_entry("hidCountryCode",pi_uint(0));hid[3]=pi_entry("uuid",pi_string("2a2a2a2a",8));hid[4]=pi_entry("name",pi_string("Azera Touchscreen",17));hid[5]=pi_entry("displayUUID",pi_string(p->display_uuid,36));hid[6]=pi_entry("hidDescriptor",(CP_BP_VALUE){CP_BP_DATA,109,0,descriptor});h=(CP_BP_VALUE){CP_BP_DICT,7,0,hid};root[11].value=(CP_BP_VALUE){CP_BP_ARRAY,1,0,&h};
 }
 root[12]=pi_entry("keepAliveLowPower",(CP_BP_VALUE){CP_BP_BOOL,0,0,0});root[13]=pi_entry("keepAliveSendStatsAsBody",(CP_BP_VALUE){CP_BP_BOOL,0,0,0});
 if(p->enabled&CP_PROFILE_SCREEN_POLICY){
  resource[0]=pi_entry("resourceID",pi_uint(1));resource[1]=pi_entry("transferType",pi_uint(1));resource[2]=pi_entry("transferPriority",pi_uint(100));resource[3]=pi_entry("takeConstraint",pi_uint(100));resource[4]=pi_entry("borrowConstraint",pi_uint(100));resource[5]=pi_entry("unborrowConstraint",pi_uint(100));
  s=(CP_BP_VALUE){CP_BP_DICT,6,0,resource};modes=pi_entry("resources",(CP_BP_VALUE){CP_BP_ARRAY,1,0,&s});root[14]=pi_entry("modes",(CP_BP_VALUE){CP_BP_DICT,1,0,&modes});count=15;
 }
 r=(CP_BP_VALUE){CP_BP_DICT,count,0,root};return cp_bplist_encode(b,&r);
}
