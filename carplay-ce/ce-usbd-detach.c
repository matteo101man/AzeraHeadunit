/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original CE USBD lifetime adapter; see STATUS-carplay-usbd-detach.md. */
#include "ce-usbd-detach.h"
extern void*LoadLibraryW(const uint16_t*);
extern void*GetProcAddressW(void*,const uint16_t*);
extern int FreeLibrary(void*);
extern int32_t InterlockedCompareExchange(volatile int32_t*,int32_t,int32_t);
extern int32_t InterlockedExchange(volatile int32_t*,int32_t);
static uint32_t ud_word(const void*p){const uint8_t*b=p;return b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;}
int cp_ce_usbd_early(const CP_CE_FUNCS*api){
 static const uint32_t early[]={0xe1a00005,0xeb0002d0,0xe1a04005,0xe3a0601f,0xe594301c,0xe3530000,0x11a00003,0x1bfffe6c,0xe2844004,0xe2566001,0x1afffff8,0xe3a06001,0xea000009};
 static const uint32_t close_prefix[]={0xe92d47f0,0xe1a05000,0xeb000479,0xe3500000,0x1a000004,0xe3a00006,0xeb0005f2,0xe3a00000,0xe8bd47f0,0xe12fff1e,0xe595600c,0xe5969004,0xe2860008,0xeb00062f,0xe3a02000,0xe1a01006};
 void*module;uint8_t*code;uintptr_t at;uint32_t i;int ok=0;
 if(!api||api->bytes<148)return 0;module=LoadLibraryW((const uint16_t*)L"usbd.dll");if(!module)return 0;
 code=GetProcAddressW(module,(const uint16_t*)L"HcdDeviceDetached");at=(uintptr_t)code;
 if(!at||(at&3)||(uintptr_t)api->fn[25]!=at-0x60c||(uintptr_t)api->fn[31]!=at-0xc68||(uintptr_t)api->fn[32]!=at-0xb48||(uintptr_t)api->fn[35]!=at-0x94)goto done;
 for(i=0;i<13;i++)if(ud_word(code+0x20+i*4)!=early[i])goto done;
 for(i=0;i<16;i++)if(ud_word((const uint8_t*)api->fn[25]+i*4)!=close_prefix[i])goto done;
 ok=1;
done:FreeLibrary(module);return ok;
}
static int ud_pipe(CP_CE_IO*c,CPIO_HANDLE*p){int result;
 if(!*p)return 1;
 result=((int(*)(CPIO_HANDLE))c->api.fn[25])(*p);
 /* This original USBD puts the retired pipe on the device free list and
  * frees it only after this callback returns. FALSE can still consume it. */
 if(result||ud_word(*p)==0xdeaddead){*p=0;return 1;}return 0;
}
uint32_t cp_ce_usbd_detach(CP_CE_IO*c){uint32_t result=CPIO_RETAINED;
 if(!c||c->magic!=0x4f494341||InterlockedCompareExchange(&c->cancelled,0,0)!=2)return CPIO_INVALID;
 if(InterlockedCompareExchange(&c->busy,1,0))return CPIO_BUSY;
 if(!c->device||!cp_ce_usbd_early(&c->api)){result=CPIO_INVALID;goto done;}
 if(c->pending){
  if(!((int(*)(CPIO_HANDLE))c->api.fn[31])(c->pending))goto done;
  if(!((int(*)(CPIO_HANDLE))c->api.fn[35])(c->pending))goto done;
  c->pending=0;c->aborting=0;
 }
 if(!ud_pipe(c,&c->in_pipe)||!ud_pipe(c,&c->out_pipe))goto done;
 c->device=0;c->opened=0;c->retained=0;result=CPIO_OK;
done:if(result==CPIO_RETAINED)c->retained=1;InterlockedExchange(&c->busy,0);return result;
}
