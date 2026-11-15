/* Explicit fixture control/phone identity. Actual protocol M1-M4 and media key. */
#include "control-channel.c"
#include "rtsp.c"
#include "receiver-info.c"
#include "bplist.c"
#include "pair-verify.c"
#include "pair-setup.c"
#include "tlv8.c"
#include "control-cipher.c"
#include "screen-stream.c"
#include "bplist-view.c"
#include "screen-offer.c"
#include "tests/control-channel-arm.c"
typedef void*H;typedef uint16_t W;
#define L(s) ((const W*)L##s)
extern H CreateFileW(const W*,uint32_t,uint32_t,void*,uint32_t,uint32_t,H);extern int ReadFile(H,void*,uint32_t,uint32_t*,void*);extern int WriteFile(H,const void*,uint32_t,uint32_t*,void*);extern int FlushFileBuffers(H);extern int CloseHandle(H);extern uint32_t GetTickCount(void);extern void ExitThread(uint32_t);
static CP_BP_VIEW parser;static CP_SCREEN_IDS_OWNER ids;static CP_SCREEN_OFFER offer;static CP_SCREEN_STREAM picture;
static uint8_t media_key[32],expected_key[32],body[1048576],plain[1048576],chunk[4093];static uint32_t info[32]={0x4f535a41,1};
static int save(const W*path,const void*p,uint32_t bytes){H f=CreateFileW(path,0x40000000u,0,0,2,0x80,0);uint32_t n=0;int ok;if(f==(H)0xffffffffu)return 0;ok=WriteFile(f,p,bytes,&n,0)&&n==bytes&&FlushFileBuffers(f);return CloseHandle(f)&&ok;}
static int load(const W*path,void*p,uint32_t cap,uint32_t*bytes){H f=CreateFileW(path,0x80000000u,1,0,3,0,0);int ok;if(f==(H)0xffffffffu)return 0;ok=ReadFile(f,p,cap,bytes,0);return CloseHandle(f)&&ok;}
static int empty(const void*p,uint32_t n){const uint8_t*b=p;uint32_t i;for(i=0;i<n;i++)if(b[i])return 0;return 1;}
static int prepare(const W*path,uint32_t expected){uint32_t n=0;if(!load(path,input,sizeof input,&n))return 0;return cp_screen_ids_prepare(&ids,&parser,input,n,&offer,media_key)==expected;}
static int video(void){H f=0;uint32_t n=0,at,used,r,t;const uint8_t*p;W path[]=L"\\DiskB\\frame-0.bin";int ok=0;
 if(cp_screen_begin(&picture,71,media_key,body,plain,sizeof body))return 0;f=CreateFileW(L("\\DiskB\\screen-wire.bin"),0x80000000u,1,0,3,0,0);if(f==(H)0xffffffffu){f=0;goto done;}
 for(;;){if(!ReadFile(f,chunk,sizeof chunk,&n,0))goto done;if(!n)break;info[21]+=n;at=0;while(at<n){r=cp_screen_feed(&picture,71,chunk+at,n-at,&used,GetTickCount());if(r!=0&&r!=1)goto done;at+=used;if(picture.ready){if(cp_screen_output(&picture,71,&p,&used,&t,GetTickCount()))goto done;if(picture.kind==CP_SCREEN_CONFIG){if(picture.codec!=CP_SCREEN_H264||!save(L("\\DiskB\\config.bin"),p,used))goto done;info[24]=used;}else{if(!picture.authenticated||info[20]>=6)goto done;info[20]++;path[13]=(W)('0'+info[20]);if(!save(path,p,used))goto done;}if(cp_screen_consume(&picture,71,t,GetTickCount()))goto done;}else if(!used)goto done;}}
 ok=info[20]==6&&cp_screen_eof(&picture,71,GetTickCount())==CP_SCREEN_CLOSED;
done:if(f&&!CloseHandle(f))ok=0;cp_screen_stop(&picture);return ok;
}
void CollectorEntry(void){uint32_t n=0,used=0,t=0,i,diff=0;const uint8_t*p;static const W done[]=L"\xfeffnative screen offer complete";
 if(!load(L("\\DiskB\\controller.pub"),controller_key,32,&n)||n!=32||Run(0)||cp_screen_ids_begin(&ids,&channel,71)!=CP_SCREEN_AUTH)goto finish;info[2]=1;
 if(!load(L("\\DiskB\\pair-M1.request"),input,sizeof input,&n)||cp_channel_feed(&channel,71,input,n,&used,GetTickCount())||used!=n||cp_channel_output(&channel,71,&p,&n,&t,GetTickCount())||cp_screen_ids_begin(&ids,&channel,71)!=CP_SCREEN_AUTH||!save(L("\\DiskB\\pair-M2.out"),p,n))goto finish;info[3]=1;
 if(cp_channel_advance(&channel,71,t,n,GetTickCount()))goto finish;info[4]=1;
 if(!load(L("\\DiskB\\pair-M3.request"),input,sizeof input,&n)||cp_channel_feed(&channel,71,input,n,&used,GetTickCount())||used!=n||cp_channel_output(&channel,71,&p,&n,&t,GetTickCount())||!save(L("\\DiskB\\pair-M4.out"),p,n))goto finish;info[5]=1;
 if(cp_screen_ids_begin(&ids,&channel,71)!=CP_SCREEN_AUTH)goto finish;info[6]=1;
 if(n<2||cp_channel_advance(&channel,71,t,n-1,GetTickCount())||cp_screen_ids_begin(&ids,&channel,71)!=CP_SCREEN_AUTH)goto finish;info[7]=1;
 if(cp_channel_advance(&channel,71,t,1,GetTickCount())||!channel.encrypted||channel.pair.state!=CP_PV_CLAIMED)goto finish;info[8]=1;
 if(cp_screen_ids_begin(&ids,&channel,71))goto finish;info[9]=1;
 if(!prepare(L("\\DiskB\\offer-71.bin"),0)||offer.type!=110||offer.id_bytes!=2||offer.id[0]!='7'||offer.id[1]!='1'||!save(L("\\DiskB\\key-71.out"),media_key,32))goto finish;info[10]=1;
 if(!video())goto finish;info[11]=1;
 if(!prepare(L("\\DiskB\\offer-string-71.bin"),CP_SCREEN_STALE)||!empty(media_key,32)||!empty(&offer,sizeof offer))goto finish;info[12]=1;
 cp_screen_ids_stop(&ids);if(cp_screen_ids_begin(&ids,&channel,71)||!prepare(L("\\DiskB\\offer-71.bin"),CP_SCREEN_STALE)||!empty(media_key,32))goto finish;info[13]=1;
 if(!prepare(L("\\DiskB\\offer-72.bin"),0)||!save(L("\\DiskB\\key-72.out"),media_key,32)||!load(L("\\DiskB\\key-71.expected"),expected_key,32,&n)||n!=32)goto finish;info[14]=1;for(i=0;i<32;i++)diff|=media_key[i]^expected_key[i];info[23]=diff!=0;
 cp_channel_stop(&channel);if(!prepare(L("\\DiskB\\offer-73.bin"),CP_SCREEN_STALE)||!empty(media_key,32)||!empty(&offer,sizeof offer)||ids.active||ids.control)goto finish;info[15]=1;info[22]=ids.used;
finish:
 cp_channel_stop(&channel);cp_screen_ids_stop(&ids);cp_screen_stop(&picture);cp_bpv_stop(&parser);cp_crypto_wipe(&ids,sizeof ids);cp_crypto_wipe(media_key,32);cp_crypto_wipe(expected_key,32);cp_crypto_wipe(input,sizeof input);cp_crypto_wipe(chunk,sizeof chunk);
 info[16]=Run(8)&&empty(&parser,sizeof parser)&&empty(&ids,sizeof ids)&&empty(media_key,32)&&empty(body,sizeof body)&&empty(plain,sizeof plain);info[17]=sizeof parser;info[18]=sizeof ids;info[19]=sizeof channel;
 save(L("\\DiskB\\offer-info.bin"),info,sizeof info);save(L("\\DiskB\\offer-result.txt"),done,sizeof done);ExitThread(0);
}
