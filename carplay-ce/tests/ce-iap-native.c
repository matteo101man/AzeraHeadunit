/* Private native CE link-layer interoperability with the unchanged Rust peer. */
#include "iap-link.c"
typedef uint16_t W;typedef void*H;
#define IW(s) ((const W*)L##s)
extern uint32_t GetFileAttributesW(const W*);
extern H CreateFileW(const W*,uint32_t,uint32_t,void*,uint32_t,uint32_t,H);
extern int ReadFile(H,void*,uint32_t,uint32_t*,void*);
extern int WriteFile(H,const void*,uint32_t,uint32_t*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern int MoveFileW(const W*,const W*);
extern int DeleteFileW(const W*);
extern uint32_t GetTickCount(void);
extern void Sleep(uint32_t);
extern void ExitThread(uint32_t);
static struct{uint8_t before[16];CP_IAP_LINK c;uint8_t after[16];} guarded;
static CP_IAP_CONFIG cfg;static uint32_t info[32]={0x32495a41,1},tx,rx,rx_bytes,rx_offset;
static uint8_t wire[CP_IAP_WIRE],chunk[512],data_out[CP_IAP_DATA],data_in[CP_IAP_DATA];
static void path(W*out,const W*prefix,uint32_t number,const W*suffix){uint32_t k,i=0;while(*prefix)out[i++]=*prefix++;
 for(k=0;k<8;k++){uint32_t d=number>>((7-k)*4)&15;out[i++]=(W)(d<10?'0'+d:'a'+d-10);}while(*suffix)out[i++]=*suffix++;out[i]=0;}
static int write(const W*name,const void*p,uint32_t n){H f;uint32_t got;int ok;
 f=CreateFileW(name,0x40000000u,0,0,2,0x80,0);if(f==(H)0xffffffffu)return 0;ok=WriteFile(f,p,n,&got,0)&&got==n&&FlushFileBuffers(f);if(!CloseHandle(f))ok=0;return ok;}
static int pump(void){uint32_t now=GetTickCount(),r,n,i,used;H f;W name[80],tmp[80];CP_IAP_LINK*c=&guarded.c;
 r=cp_iap_tick(c,23,now);if(r!=CP_IAP_OK&&r!=CP_IAP_WAIT)return 0;
 for(i=0;i<16;i++){r=cp_iap_output(c,wire,sizeof wire,&n);if(r==CP_IAP_WAIT)break;if(r)return 0;
  path(name,IW("\\DiskB\\iap-tx-"),tx,IW(".bin"));path(tmp,IW("\\DiskB\\iap-tx-"),tx,IW(".tmp"));
  if(!write(tmp,wire,n)||!MoveFileW(tmp,name))return 0;tx++;
 }
 r=cp_iap_feed(c,23,0,0,now,&used);if(r!=CP_IAP_OK&&r!=CP_IAP_WAIT)return 0;
 for(i=0;i<8;i++){
  if(!rx_bytes){path(name,IW("\\DiskB\\iap-rx-"),rx,IW(".bin"));f=CreateFileW(name,0x80000000u,1,0,3,0,0);if(f==(H)0xffffffffu)break;
   n=0;r=ReadFile(f,chunk,sizeof chunk,&n,0);CloseHandle(f);if(!r||!n||n>sizeof chunk)return 0;rx_bytes=n;rx_offset=0;}
  r=cp_iap_feed(c,23,chunk+rx_offset,rx_bytes-rx_offset,now,&used);rx_offset+=used;
  if(r!=CP_IAP_OK&&r!=CP_IAP_WAIT)return 0;
  if(rx_offset==rx_bytes){path(name,IW("\\DiskB\\iap-rx-"),rx,IW(".bin"));if(!DeleteFileW(name))return 0;rx++;rx_bytes=rx_offset=0;}
  if(r==CP_IAP_WAIT)break;
 }
 Sleep(2);return 1;
}
static void finish(void){W done[160];uint32_t i=0;const W*prefix=IW("\xfeffnative iAP2 link complete - ");const char*notice=cp_iap_legal_notice();
 info[7]=guarded.c.retransmissions;info[8]=guarded.c.bad_frames;info[9]=sizeof(CP_IAP_LINK);info[16]=tx;info[17]=rx;info[21]=guarded.c.tx_count;
 info[23]=guarded.c.duplicates;
 while(*prefix)done[i++]=*prefix++;while(*notice&&i<159)done[i++]=(W)(uint8_t)*notice++;
 if(write(IW("\\DiskB\\iap-info.bin"),info,sizeof info))write(IW("\\DiskB\\iap-result.txt"),done,i*2);
}
void CollectorEntry(void){static const uint32_t lengths[]={0,1,17,511,512,4086,2,259,1026,1000};static const uint8_t sessions[]={10,10,10,10,10,10,11,11,11,12};uint32_t i,j,r,n,start,consumed;uint8_t session;CP_IAP_LINK*c=&guarded.c;
 if(GetFileAttributesW(IW("\\DiskB\\AZERA-IAP-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(1);return;}
 for(i=0;i<16;i++)guarded.before[i]=guarded.after[i]=0xa5;
 cp_iap_defaults(&cfg);info[2]=cp_iap_init(c,&cfg,23)==0;if(!info[2])goto done;
 info[3]=cp_iap_start(c,23,0,GetTickCount())==0;if(!info[3])goto done;
 start=GetTickCount();while(c->state!=CP_IAP_NORMAL&&GetTickCount()-start<10000)if(!pump())break;
 info[4]=c->state==CP_IAP_NORMAL;if(!info[4])goto done;
 for(i=0;i<sizeof lengths/sizeof lengths[0];i++){
  for(j=0;j<lengths[i];j++)data_out[j]=(uint8_t)(j+i*29);
  start=GetTickCount();do{r=cp_iap_send(c,23,sessions[i],data_out,lengths[i],GetTickCount());if(!r)break;if(r!=CP_IAP_WAIT||!pump())goto done;}while(GetTickCount()-start<7000);
  if(r)goto done;start=GetTickCount();r=CP_IAP_WAIT;
  while(GetTickCount()-start<7000){if(!pump())goto done;r=cp_iap_event(c,&session,data_in,sizeof data_in,&n);if(!r)break;if(r!=CP_IAP_WAIT)goto done;}
  if(r||session!=sessions[i]||n!=lengths[i])goto done;for(j=0;j<n;j++)if(data_in[j]!=data_out[j])goto done;
  info[5]++;info[6]+=n;if(session==10)info[18]++;else if(session==11)info[19]++;else if(session==12)info[20]++;
 }
 info[10]=1;consumed=99;info[11]=cp_iap_feed(c,24,data_out,1,GetTickCount(),&consumed)==CP_IAP_STALE&&consumed==0;
done:
 info[22]=1;for(i=0;i<16;i++)if(guarded.before[i]!=0xa5||guarded.after[i]!=0xa5)info[22]=0;
 cp_iap_eof(c,23);info[12]=c->state==CP_IAP_STOPPED;info[13]=cp_iap_output(c,wire,sizeof wire,&n)==CP_IAP_WAIT&&n==0;info[15]=c->reason;
 finish();ExitThread(0);
}
