/* SPDX-License-Identifier: GPL-3.0-or-later
 * Portable directory launcher: start independent service, then standalone UI. */
#include <stdint.h>
extern uint32_t GetModuleFileNameW(void*,uint16_t*,uint32_t);extern int CreateProcessW(const uint16_t*,uint16_t*,void*,void*,int,uint32_t,void*,const uint16_t*,void*,void*);
extern int CloseHandle(void*);extern void Sleep(uint32_t);extern void ExitThread(uint32_t);extern void OutputDebugStringW(const uint16_t*);
static uint16_t path[260];
static void release(uint32_t*pi){uint32_t i;for(i=0;i<2;i++)while(pi[i]){if(CloseHandle((void*)pi[i]))pi[i]=0;else Sleep(20);}}
static int name(uint32_t prefix,const uint16_t*text){uint32_t i=0;while(text[i]){if(prefix+i>=259)return 0;path[prefix+i]=text[i];i++;}path[prefix+i]=0;return 1;}
void CollectorEntry(void){uint32_t pi[4]={0},n,i,prefix=0,result=0;n=GetModuleFileNameW(0,path,260);if(!n||n>=260||path[0]!='\\'){ExitThread(1);return;}for(i=0;i<n;i++)if(path[i]=='\\')prefix=i+1;
 if(name(prefix,(const uint16_t*)L"AzeraCarPlayService.exe")){if(!CreateProcessW(path,0,0,0,0,0,0,0,0,pi))OutputDebugStringW((const uint16_t*)L"AZERA START: CarPlay service could not launch");release(pi);}
 if(!name(prefix,(const uint16_t*)L"GMarket.exe")||!CreateProcessW(path,0,0,0,0,0,0,0,0,pi))result=2;release(pi);ExitThread(result);
}
