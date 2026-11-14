/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ce-pair-store.h"
extern void* CreateFileW(const uint16_t*,uint32_t,uint32_t,void*,uint32_t,uint32_t,void*);
extern int ReadFile(void*,void*,uint32_t,uint32_t*,void*);
extern int WriteFile(void*,const void*,uint32_t,uint32_t*,void*);
extern int FlushFileBuffers(void*);
extern int CloseHandle(void*);
extern uint32_t GetLastError(void);
extern int CeGenRandom(uint32_t,void*);
static uint32_t cs_close(CP_CE_PAIR_STORE*c){if(c->file){if(!CloseHandle(c->file)){c->os_error=GetLastError();return CP_STORE_IO;}c->file=0;}return 0;}
uint32_t cp_ce_store_close(CP_CE_PAIR_STORE*c){uint32_t r;if(!c)return CP_STORE_INVALID;r=cs_close(c);if(!r)cp_crypto_wipe(c,sizeof(*c));return r;}
uint32_t cp_ce_store_init(CP_CE_PAIR_STORE*c,const uint16_t*d){uint32_t n,i,slot,start=1;static const char suffix[]="\\carplay-a.db";
 if(!c||!d||c->file||c->ready)return CP_STORE_INVALID;if(d[0]!='\\'||d[1]=='\\')return CP_STORE_INVALID;
 for(n=0;n<220&&d[n];n++);if(!n||n==220||d[n-1]=='\\')return CP_STORE_INVALID;
 for(i=1;i<=n;i++){uint16_t ch=d[i];if(ch=='\\'||!ch){if(i==start||d[i-1]=='.'||d[i-1]==' ')return CP_STORE_INVALID;start=i+1;}else if(ch<32||ch=='/'||ch==':'||ch=='*'||ch=='?'||ch=='"'||ch=='<'||ch=='>'||ch=='|')return CP_STORE_INVALID;}
 cp_crypto_wipe(c,sizeof(*c));for(slot=0;slot<2;slot++){for(i=0;i<n;i++)c->paths[slot][i]=d[i];for(i=0;suffix[i];i++)c->paths[slot][n+i]=(uint16_t)suffix[i];c->paths[slot][n+9]=(uint16_t)('a'+slot);}c->ready=1;return 0;
}
uint32_t cp_ce_store_read(void*user,uint32_t slot,uint8_t*out,uint32_t cap,uint32_t*bytes){CP_CE_PAIR_STORE*c=user;uint32_t n=0,got=0,error=0;uint8_t extra;int ok=1;
 if(bytes)*bytes=0;if(out&&cap<=CP_STORE_WIRE_BYTES)cp_crypto_wipe(out,cap);if(!c||!out||!bytes||cap!=CP_STORE_WIRE_BYTES||slot>1||!c->ready)return CP_STORE_INVALID;if(c->file)return CP_STORE_IO;
 c->os_error=0;c->file=CreateFileW(c->paths[slot],0x80000000u,0,0,3,0,0);if(c->file==(void*)0xffffffffu){c->file=0;c->os_error=GetLastError();return c->os_error==2?CP_STORE_MISSING:CP_STORE_IO;}
 while(n<cap){if(!ReadFile(c->file,out+n,cap-n,&got,0)||got>cap-n){ok=0;error=GetLastError();break;}n+=got;if(!got)break;}
 if(ok&&n==cap){if(!ReadFile(c->file,&extra,1,&got,0)||got>1){ok=0;error=GetLastError();}else n+=got;}
 if(cs_close(c)){cp_crypto_wipe(out,cap);return CP_STORE_IO;}if(!ok){c->os_error=error;cp_crypto_wipe(out,cap);return CP_STORE_IO;}*bytes=n;return 0;
}
uint32_t cp_ce_store_write(void*user,uint32_t slot,const uint8_t*p,uint32_t bytes){CP_CE_PAIR_STORE*c=user;uint32_t n=0,wrote=0,error=0;int ok=1;
 if(!c||!p||bytes!=CP_STORE_WIRE_BYTES||slot>1||!c->ready)return CP_STORE_INVALID;if(c->file)return CP_STORE_IO;c->os_error=0;
 c->file=CreateFileW(c->paths[slot],0x40000000u,0,0,2,0,0);if(c->file==(void*)0xffffffffu){c->file=0;c->os_error=GetLastError();return CP_STORE_IO;}
 while(n<bytes){if(!WriteFile(c->file,p+n,bytes-n,&wrote,0)||!wrote||wrote>bytes-n){ok=0;error=GetLastError();break;}n+=wrote;}
 if(ok&&!FlushFileBuffers(c->file)){ok=0;error=GetLastError();}if(cs_close(c))return CP_STORE_IO;if(!ok){c->os_error=error;return CP_STORE_IO;}return 0;
}
uint32_t cp_ce_pair_random(void*user,uint8_t*out,uint32_t bytes){(void)user;if(!out||!bytes||bytes>CP_CRYPTO_MAX)return CP_STORE_INVALID;cp_crypto_wipe(out,bytes);if(!CeGenRandom(bytes,out)){cp_crypto_wipe(out,bytes);return CP_STORE_IO;}return 0;}
