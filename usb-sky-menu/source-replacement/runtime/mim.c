/* Retained MIM stream-driver backend. The controller worker calls open/write/
 * close; its reader only copies completed packets into a bounded private ring.
 * This module alone does not grant initialization or audio/display authority. */
#include "stream.h"
typedef void* GM_MH;
typedef unsigned short GM_MW;
#define GM_ML(s) ((const GM_MW*)L##s)
extern GM_MH CreateFileW(const GM_MW*,GM_U32,GM_U32,void*,GM_U32,GM_U32,GM_MH);
extern int ReadFile(GM_MH,void*,GM_U32,GM_U32*,void*);
extern int WriteFile(GM_MH,const void*,GM_U32,GM_U32*,void*);
extern GM_MH CreateMutexW(void*,int,const GM_MW*);
extern GM_MH CreateEventW(void*,int,int,const GM_MW*);
extern GM_MH CreateThread(void*,GM_U32,GM_U32(*)(void*),void*,GM_U32,GM_U32*);
extern GM_U32 WaitForSingleObject(GM_MH,GM_U32);
extern int ReleaseMutex(GM_MH);
extern int CloseHandle(GM_MH);
extern int EventModify(GM_MH,GM_U32);
extern GM_U32 GetLastError(void);
#define GM_MIM_RING 16
typedef struct {GM_U32 size;GM_U8 bytes[GM_MAX_PACKET];} GM_MIM_PACKET;
typedef struct {
 GM_MH port,owner,lock,stop,reader;
 GM_U32 opened,head,count,fault,error,received;
 GM_STREAM assembler;
 GM_MIM_PACKET ring[GM_MIM_RING];
} GM_MIM;
static void gm_mim_zero(GM_MIM*m){GM_U32 i;GM_U8*p=(GM_U8*)m;for(i=0;i<sizeof *m;i++)p[i]=0;}
static GM_U32 gm_mim_reader(void*context){
 GM_MIM*m=context;GM_U32 n,i,j,error;GM_U8 buffer[GM_MAX_PACKET] __attribute__((aligned(4)));int parsed,ok;
 for(;;){
  if(WaitForSingleObject(m->stop,0)==0)return 0;
  n=0;ok=ReadFile(m->port,buffer,sizeof buffer,&n,0);
  error=ok?0:GetLastError();
  if(WaitForSingleObject(m->stop,0)==0)return 0;
  if(WaitForSingleObject(m->lock,100)!=0)return 4;
  if(!ok||!n||n>sizeof buffer){m->fault=1;m->error=error;ReleaseMutex(m->lock);return 1;}
  for(i=0;i<n;i++){
   parsed=gm_stream_byte(&m->assembler,buffer[i]);
   if(parsed<0||m->count==GM_MIM_RING){m->fault=1;m->error=parsed<0?13:111;ReleaseMutex(m->lock);return 2;}
   if(parsed){GM_MIM_PACKET*p=&m->ring[(m->head+m->count)%GM_MIM_RING];
    p->size=m->assembler.needed;for(j=0;j<p->size;j++)p->bytes[j]=m->assembler.packet[j];m->count++;m->received++;
   }
  }
  ReleaseMutex(m->lock);
 }
}
static int gm_mim_open(GM_MIM*m){
 /* Caller must retain a failed-close context. Never reset a live reader. */
 if(m->port||m->reader||m->owner)return 0;
 gm_mim_zero(m);m->owner=CreateMutexW(0,0,GM_ML("GMarket-MIM1-owner-v1"));
 if(!m->owner)return 0;
 if(WaitForSingleObject(m->owner,0)!=0){CloseHandle(m->owner);m->owner=0;return 0;}
 m->lock=CreateMutexW(0,0,0);m->stop=CreateEventW(0,1,0,0);
 if(!m->lock||!m->stop)goto failed;
 /* Original UComH 14470: MIM1:, R/W, exclusive, OPEN_EXISTING, flags zero. */
 m->port=CreateFileW(GM_ML("MIM1:"),0xc0000000u,0,0,3,0,0);
 if(!m->port||m->port==(GM_MH)0xffffffffu){m->error=GetLastError();m->port=0;goto failed;}
 m->opened=1;return 1;
 failed:
 if(m->stop)CloseHandle(m->stop);if(m->lock)CloseHandle(m->lock);
 m->stop=m->lock=0;ReleaseMutex(m->owner);CloseHandle(m->owner);m->owner=0;return 0;
}
static int gm_mim_start(GM_MIM*m){
 if(!m->opened||m->reader)return 0;
 m->reader=CreateThread(0,0,gm_mim_reader,m,0,0);return m->reader!=0;
}
static GM_U32 gm_mim_take(GM_MIM*m,GM_U8*out,GM_U32*length){GM_U32 i;GM_MIM_PACKET*p;
 if(m->reader&&WaitForSingleObject(m->reader,0)==0&&WaitForSingleObject(m->stop,0)!=0){*length=0;return GM_UNKNOWN;}
 *length=0;if(!m->lock||WaitForSingleObject(m->lock,0)!=0)return GM_BUSY;
 if(m->fault){ReleaseMutex(m->lock);return GM_UNKNOWN;}
 if(!m->count){ReleaseMutex(m->lock);return GM_UNAVAILABLE;}
 p=&m->ring[m->head];*length=p->size;for(i=0;i<p->size;i++)out[i]=p->bytes[i];
 m->head=(m->head+1)%GM_MIM_RING;m->count--;ReleaseMutex(m->lock);return GM_OK;
}
static GM_U32 gm_mim_write(GM_MIM*m,const GM_U8*p,GM_U32 length,GM_U32*actual){int ok;
 *actual=0;if(!m->opened||!m->port||m->fault||WaitForSingleObject(m->stop,0)==0)return GM_UNAVAILABLE;
 if(!p||length<3||length>GM_MAX_PACKET||!p[1]||length!=(GM_U32)p[1]+2)return GM_INVALID;
 ok=WriteFile(m->port,p,length,actual,0);
 if(!ok){m->error=GetLastError();return GM_UNKNOWN;}
 /* A successful API with an invalid count does not set a new last-error.
  * Preserve the unknown outcome using a local invalid-data classification. */
 if(*actual!=length){m->error=13;return GM_UNKNOWN;}
 return GM_SUBMITTED; /* Driver completion is not a hardware function ACK. */
}
static GM_U32 gm_mim_close(GM_MIM*m){GM_U32 waited;
 /* Same controller thread that acquired owner invokes this. PreClose must wake
  * a blocked ReadFile before the join. Never free context or kill the reader
  * after a failed close/join. Caller records failure and retains the context. */
 if(m->stop)EventModify(m->stop,3);
 if(m->port){if(!CloseHandle(m->port)){m->error=GetLastError();return GM_UNKNOWN;}m->port=0;m->opened=0;}
 if(m->reader){waited=WaitForSingleObject(m->reader,2000);if(waited!=0){m->error=waited==258?1460:GetLastError();return GM_UNKNOWN;}CloseHandle(m->reader);m->reader=0;}
 if(m->stop)CloseHandle(m->stop);if(m->lock)CloseHandle(m->lock);m->stop=m->lock=0;
 if(m->owner){ReleaseMutex(m->owner);CloseHandle(m->owner);m->owner=0;}
 return GM_OK;
}
