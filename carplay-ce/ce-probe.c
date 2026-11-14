/* SPDX-FileCopyrightText: 2025-2026 Lasse Heitgres
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)
 * Private original-ROM codec probe, 2026. Never installs a USB driver. */
#include "ntb.c"
typedef void*H;typedef unsigned short W;
#define L(s) ((const W*)L##s)
extern uint32_t GetFileAttributesW(const W*);
extern H CreateFileW(const W*,uint32_t,uint32_t,void*,uint32_t,uint32_t,H);
extern int WriteFile(H,const void*,uint32_t,uint32_t*,void*);
extern int FlushFileBuffers(H);extern int CloseHandle(H);extern void ExitThread(uint32_t);
static uint8_t payload[1514],block[1600];static CP_NTB_VIEW view;
static uint32_t info[16]={0x4e435a41,1};
static void finish(void){H f;uint32_t n,i=0;W text[160];const char*notice=cp_ntb_legal_notice();const W*prefix=L("\xfeffnative NTB complete - ");
 f=CreateFileW(L("\\DiskB\\ntb-info.bin"),0x40000000u,0,0,2,0x80,0);if(f==(H)0xffffffffu)return;
 if(!WriteFile(f,info,sizeof info,&n,0)||n!=sizeof info||!FlushFileBuffers(f)){CloseHandle(f);return;}if(!CloseHandle(f))return;
 while(*prefix)text[i++]=*prefix++;while(*notice&&i<159)text[i++]=(W)(uint8_t)*notice++;
 f=CreateFileW(L("\\DiskB\\ntb-result.txt"),0x40000000u,0,0,2,0x80,0);if(f==(H)0xffffffffu)return;
 WriteFile(f,text,i*2,&n,0);FlushFileBuffers(f);CloseHandle(f);
}
void CollectorEntry(void){uint32_t i,n,ok=1;
 if(GetFileAttributesW(L("\\DiskB\\AZERA-NTB-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(8);return;}
 for(i=0;i<1514;i++)payload[i]=(uint8_t)i;
 info[2]=cp_ntb_build(payload,1514,65535,block,sizeof block,&n)==CP_NTB_OK&&n==1542;
 info[3]=cp_ntb_parse(block,n,&view)==CP_NTB_OK&&view.count==1&&view.sequence==65535&&view.offset[0]==28&&view.length[0]==1514;
 info[4]=1;for(i=0;i<1514;i++)if(block[view.offset[0]+i]!=payload[i])info[4]=0;
 info[5]=cp_ntb_build(payload,484,1,block,sizeof block,&n)==CP_NTB_OK&&n==513&&block[512]==0&&cp_ntb_parse(block,n,&view)==CP_NTB_OK;
 block[18]=12;info[6]=cp_ntb_parse(block,n,&view)==CP_NTB_INVALID&&view.count==0;
 cp_ntb_build(payload,64,2,block,sizeof block,&n);block[15]='1';info[7]=cp_ntb_parse(block,n,&view)==CP_NTB_CRC_UNSUPPORTED&&view.count==0;
 cp_ntb_build(payload,64,2,block,sizeof block,&n);info[8]=cp_ntb_parse(block,n-1,&view)==CP_NTB_INVALID&&view.count==0;
 for(i=0;i<sizeof block;i++)block[i]=0xa5;
 info[9]=cp_ntb_build(payload,484,2,block,512,&n)==CP_NTB_LIMIT&&n==0;
 for(i=0;i<sizeof block;i++)if(block[i]!=0xa5)info[9]=0;
 info[10]=cp_ntb_build(payload,10,2,payload,sizeof payload,&n)==CP_NTB_INVALID&&n==0;
 for(i=2;i<=10;i++)if(!info[i])ok=0;info[11]=ok;finish();ExitThread(ok?0:8);
}
