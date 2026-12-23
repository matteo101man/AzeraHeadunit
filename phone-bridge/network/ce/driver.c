/* Combined lab client: one USBD owner, separate persistent DMA buffers.
   The verified BLE/Wi-Fi source and its normal build remain unchanged. */
#define USBDeviceAttach AzeraBaseAttach
#include <stdint.h>
static void net_base_exit(int was_stopped,uint32_t fault);   /* below: logs, then stops the network worker */
#define AB_WORKER_EXIT_HOOK net_base_exit
#include "../../ce/driver.c"
#undef USBDeviceAttach
#include "../net_mailbox.h"
#include "../usb-client.h"
#include "../nowplay.h"   /* phone song info (AMS) -> AzeraBridgeLab.NowPlaying.v1 */
static HANDLE net_mutex,net_mapping,net_abandoned;
static ANMailbox*net_mail;
static volatile int32_t net_running;
static USBRequest net_request;
static uint8_t net_wire[AU_FRAME_BYTES];
static ACClient net_client;
static int net_lock(void){DWORD r=WaitForSingleObject(net_mutex,50);return r==0||r==0x80;}
static uint32_t net_session(void*unused){uint32_t id=0;(void)unused;if(net_lock()){id=net_mail->session;ReleaseMutex(net_mutex);}return id;}
static unsigned net_peek(void*unused,uint32_t id,uint8_t*p,unsigned max){unsigned i,n=0;(void)unused;
 if(net_lock()){if(net_mail->session==id&&an_ring_valid(&net_mail->to_net)){
  n=net_mail->to_net.count;if(n>max)n=max;for(i=0;i<n;i++)p[i]=net_mail->to_net.bytes[(net_mail->to_net.head+i)%AN_CAPACITY];}
  ReleaseMutex(net_mutex);}return n;}
static int net_consume(void*unused,uint32_t id,unsigned n){int ok=0;(void)unused;
 if(net_lock()){if(net_mail->session==id&&an_ring_valid(&net_mail->to_net)&&net_mail->to_net.count>=n){
  net_mail->to_net.head=(net_mail->to_net.head+n)%AN_CAPACITY;net_mail->to_net.count-=n;ok=1;}ReleaseMutex(net_mutex);}return ok;}
static int net_deliver(void*unused,uint32_t id,const uint8_t*p,unsigned n){int ok=0;(void)unused;
 if(net_lock()){if(net_mail->session==id&&an_ring_valid(&net_mail->from_net)&&AN_CAPACITY-net_mail->from_net.count>=n)ok=an_put(&net_mail->from_net,p,n)==n;
  ReleaseMutex(net_mutex);}return ok;}
static void net_publish(void*unused,uint32_t id,unsigned online,uint32_t error){(void)unused;
 if(net_lock()){if(net_mail->session==id){net_mail->online=online;net_mail->error=error;net_mail->heartbeat=GetTickCount();}ReleaseMutex(net_mutex);}}
static void net_dma_fault(HANDLE t,DWORD error){net_abandoned=t;net_client.error=error;InterlockedExchange(&stopping,1);}
/* One control transfer of n bytes at net_wire+at (n <= one packet when chunked). */
static int net_xfer1_locked(int input,unsigned op,unsigned value,unsigned at,unsigned n);
#define NET_SPIN 300u     /* completion checks (about 1 ms at most) before falling back to Sleep(1) */
#define NET_BUDGET 12u    /* frames moved per pass while data flows (was 4) */
/* 2.0.14: serialized with the base worker's transfers (ep0, ce/driver.c) */
static int net_xfer1(int input,unsigned op,unsigned value,unsigned at,unsigned n){int ok;
 if(!ep0_take())return 0;ok=net_xfer1_locked(input,op,value,at,n);ep0_give();return ok;}
static int net_xfer1_locked(int input,unsigned op,unsigned value,unsigned at,unsigned n){HANDLE t;DWORD start,bytes=0,error=0;int ok;
 if(stopped()||net_abandoned||abandoned)return 0;
 net_request.type=input?0xc0:0x40;net_request.request=(uint8_t)op;net_request.value=(uint16_t)value;net_request.index=0;net_request.length=(uint16_t)n;
 t=USB_FN(&api,14,USBVendor)(device,0,0,CE_USB_NO_WAIT|(input?CE_USB_IN:0),&net_request,net_wire+at,0);if(!t)return 0;
 /* 2.0.17: a control transfer finishes in well under a millisecond, but Sleep(1)
  * waits for the next scheduler tick: six transfers per 236-byte frame held the
  * link near 10 KB/s (2.0.16 car run: a 128 kbit/s station played at 47%). Check
  * a few times with Sleep(0) (yields to equal-priority threads only) first. */
 {unsigned spin;for(spin=0;spin<NET_SPIN&&!USB_FN(&api,32,USBComplete)(t);spin++)Sleep(0);}
 start=GetTickCount();while(!USB_FN(&api,32,USBComplete)(t)){if(stopped()||GetTickCount()-start>1000)break;Sleep(1);}
 if(!USB_FN(&api,32,USBComplete)(t)){
  USB_FN(&api,35,USBAbort)(t,CE_USB_NO_WAIT);start=GetTickCount();
  while(!USB_FN(&api,32,USBComplete)(t)&&GetTickCount()-start<500)Sleep(1);
  if(!USB_FN(&api,32,USBComplete)(t)){net_dma_fault(t,0x1001);return 0;}
  if(!USB_FN(&api,36,USBClose)(t))net_dma_fault(t,0x1007);return 0;
 }
 ok=USB_FN(&api,33,USBStatus)(t,&bytes,&error)&&!error&&bytes==n;
 if(!USB_FN(&api,36,USBClose)(t)){net_dma_fault(t,0x1007);return 0;}
 return ok;
}
/* 2.0.8: payloads over one 64-byte packet go as numbered 64-byte chunks
 * (wValue = chunk + 1), never as one multi-packet control transfer: the 2.0.7 car
 * run stalled after the first packet of a 192-byte read and hung the car's USB
 * stack. The board accepts both forms (network/firmware/main/main.c usb_chunk). */
#define NET_CHUNK 64u
static int net_transfer(void*unused,int input,unsigned op,uint8_t*p,unsigned n){unsigned at,len,k;(void)unused;
 if(stopped()||net_abandoned||abandoned||n>sizeof(net_wire))return 0;
 if(!input)ab_copy(net_wire,p,n);else ab_zero(net_wire,n);
 if(n<=NET_CHUNK){if(!net_xfer1(input,op,0,0,n))return 0;}
 else for(k=0,at=0;at<n;k++,at+=len){len=n-at<NET_CHUNK?n-at:NET_CHUNK;if(!net_xfer1(input,op,k+1,at,len))return 0;}
 if(input)ab_copy(p,net_wire,n);return 1;
}
static DWORD network_worker(void*unused){ACIO io={0,net_session,net_peek,net_consume,net_deliver,net_publish,net_transfer};unsigned budget;int result;(void)unused;
 while(!stopped()&&!abandoned&&!net_abandoned){
  result=0;for(budget=0;budget<NET_BUDGET&&!stopped()&&!abandoned&&!net_abandoned;budget++){result=ac_tick(&net_client,&io);if(result<=0)break;}
  if(result<0)break;
  if(!stopped()&&!abandoned&&!net_abandoned)np_poll(net_transfer);   /* at most once a second; backs off on old firmware */
  /* 2.0.11: idle (no PPP traffic): poll every 100 ms, not 5 ms. The 2.0.10 car run sent a
   * status request every 5-60 ms on top of the base worker's, and the board fell over. */
  /* 2.0.14: no PPP session (Wi-Fi not online): one status read a second; a session
   * idle for 2 s: every 250 ms; traffic: at once */
  {static unsigned idle;idle=result?0:idle+1;
   Sleep(result?1:!net_session(0)?1000:idle>=20?250:100);}
 }
 net_publish(0,net_session(0),0,net_client.error);InterlockedExchange(&net_running,0);return 0;
}
/* 2.0.6: one text line per USBDeviceAttach call, appended to
 * AzeraBridgeNet-attach.log next to the DLL (G Market copies it with the logs,
 * capped at 8 KB). 2.0.5 car run: the board was configured (yellow LED) but no
 * mailbox appeared, and nothing showed whether CE ever offered it to us. */
extern HANDLE CreateFileW(LPCWSTR,DWORD,DWORD,void*,DWORD,DWORD,HANDLE);
extern BOOL WriteFile(HANDLE,const void*,DWORD,DWORD*,void*);
extern DWORD SetFilePointer(HANDLE,int32_t,int32_t*,DWORD);
extern DWORD GetFileSize(HANDLE,DWORD*);
static DWORD net_wake_ms;static int net_wake_ok;   /* the attach-time first read (net_wake, below) */
static char*att_hex(char*p,DWORD v,int digits){int i;for(i=digits-1;i>=0;i--)*p++="0123456789abcdef"[(v>>(i*4))&15];return p;}
static char*att_str(char*p,const char*s){while(*s)*p++=*s++;return p;}
static void att_write(const char*line,DWORD len){WCHAR path[272];DWORD n,i,got=0;HANDLE f;const WCHAR*tail=W("AzeraBridgeNet-attach.log");
 n=GetModuleFileNameW(module,path,240);while(n&&path[n-1]!='\\')n--;if(!n)return;for(i=0;tail[i];i++)path[n+i]=tail[i];path[n+i]=0;
 f=CreateFileW(path,0x40000000u,1,0,4,0x80,0);if(f==(HANDLE)0xffffffffu)return;
 if(GetFileSize(f,0)<8192){SetFilePointer(f,0,0,2);WriteFile(f,line,len,&got,0);}CloseHandle(f);}
/* 2.0.7: the base worker exits (first request failed, detach, ...): log why, then
 * stop the network worker too. 2.0.6 car run: the base worker gave up, the network
 * worker kept running, so net_running stayed set and every later attach was refused. */
static void net_base_exit(int was_stopped,uint32_t fault){char line[160],*p=line;
 p=att_str(p,"t=");p=att_hex(p,GetTickCount(),8);p=att_str(p,was_stopped?" worker end: detached":" worker end: gave up");
 p=att_str(p," fault=");p=att_hex(p,fault,4);p=att_str(p," last transfer why=");p=att_hex(p,xfer_why,1);
 p=att_str(p," error=");p=att_hex(p,xfer_error,8);p=att_str(p," bytes=");p=att_hex(p,xfer_bytes,4);p=att_str(p,"\r\n");
 att_write(line,(DWORD)(p-line));InterlockedExchange(&stopping,1);}
static void attach_log(const CEUSB*u,const void*iface,const USBSettings*s,DWORD step,BOOL result){
 char line[160],*p=line;
 p=att_str(p,"t=");p=att_hex(p,GetTickCount(),8);
 if(s&&s->bytes>=40){p=att_str(p," vid=");p=att_hex(p,s->vid,4);p=att_str(p," pid=");p=att_hex(p,s->pid,4);p=att_str(p," rel=");p=att_hex(p,s->release,4);
  p=att_str(p," dev=");p=att_hex(p,s->dc,2);p=att_hex(p,s->ds,2);p=att_hex(p,s->dp,2);p=att_str(p," if=");p=att_hex(p,s->ic,2);p=att_hex(p,s->is,2);p=att_hex(p,s->ip,2);}
 else p=att_str(p," settings=none");
 p=att_str(p,iface?" interface":" device");p=att_str(p," api=");p=att_hex(p,u?u->bytes:0,4);
 p=att_str(p," step=");p=att_hex(p,step,1);
 p=att_str(p,net_wake_ok?" first-read=ok ":" first-read=failed ");p=att_hex(p,net_wake_ms,4);p=att_str(p,"ms");
 p=att_str(p,result?" accepted\r\n":" refused\r\n");
 att_write(line,(DWORD)(p-line));}
/* step: 1 = busy/abandoned, 2 = base attach refused (IDs, interface call, API size, descriptor), 3 = network mailbox, 4 = worker thread, 5 = running */
/* 2.0.10: the car's OTG host suspends an idle bus about 20 ms after it configures
 * the board (ESP32 USB trace, car run 2.0.9) and never resumes it, so every later
 * request fails. The one run that worked sent its first request 47 ms after setup.
 * So the first thing attach does is one bridge-info read, before any file, mapping
 * or thread work, to keep the bus busy. Its answer is not needed. */
static USBRequest net_wake_request;static uint8_t net_wake_buf[16];
static void net_wake(HANDLE h,const CEUSB*u){HANDLE t;DWORD st=GetTickCount();
 if(!u||u->bytes<148||!u->fn[13]||!u->fn[31]||!u->fn[32]||!u->fn[34]||!u->fn[35])return;
 net_wake_request.type=0xc0;net_wake_request.request=AB_INFO;net_wake_request.value=0;net_wake_request.index=0;net_wake_request.length=16;
 t=USB_FN(u,14,USBVendor)(h,0,0,CE_USB_NO_WAIT|CE_USB_IN,&net_wake_request,net_wake_buf,0);if(!t)return;
 while(!USB_FN(u,32,USBComplete)(t)&&GetTickCount()-st<300)Sleep(1);
 if(!USB_FN(u,32,USBComplete)(t)){DWORD a=GetTickCount();USB_FN(u,35,USBAbort)(t,CE_USB_NO_WAIT);while(!USB_FN(u,32,USBComplete)(t)&&GetTickCount()-a<300)Sleep(1);}
 if(!USB_FN(u,32,USBComplete)(t))return;   /* cannot cancel: leave the handle (and the static buffer) alone */
 {DWORD bytes=0,error=0;net_wake_ok=USB_FN(u,33,USBStatus)(t,&bytes,&error)&&!error&&bytes==16;}
 USB_FN(u,36,USBClose)(t);net_wake_ms=GetTickCount()-st;}
BOOL USBDeviceAttach(HANDLE h,const CEUSB*u,const void*iface,LPCWSTR id,BOOL*accept,const USBSettings*s,DWORD unused){HANDLE thread;
 if(accept&&!iface&&s&&s->bytes>=40&&s->vid==AB_VID&&s->pid==AB_PID)net_wake(h,u);
 if(!accept){attach_log(u,iface,s,0,0);return 0;}*accept=0;
 /* 2.0.7: an earlier instance that is already stopping (detached, or its base worker
  * gave up) may still be winding down: give it 3 s. A live instance is never stopped
  * here; it fences the reconnect as before. */
 {DWORD waited=0;while(!net_abandoned&&InterlockedCompareExchange(&net_running,1,0)){if(!stopped()||waited>=3000){attach_log(u,iface,s,1,0);return 0;}
   Sleep(100);waited+=100;}}
 if(net_abandoned){InterlockedExchange(&net_running,0);attach_log(u,iface,s,1,0);return 0;}
 if(!AzeraBaseAttach(h,u,iface,id,accept,s,unused)){InterlockedExchange(&net_running,0);attach_log(u,iface,s,2,0);return 0;}
 attach_log(u,iface,s,5,1);
 if(!net_mutex)net_mutex=CreateMutexW(0,0,W("AzeraBridgeLab.NetLock.v1"));
 if(!net_mapping)net_mapping=CreateFileMappingW((HANDLE)0xffffffffu,0,4,0,sizeof(ANMailbox),W("AzeraBridgeLab.Net.v1"));
 if(net_mapping&&!net_mail)net_mail=(ANMailbox*)MapViewOfFile(net_mapping,2,0,0,sizeof(ANMailbox));
 if(!net_mutex||!net_mail||!net_lock()){InterlockedExchange(&net_running,0);return 1;}
 if(net_mail->magic!=AN_MAGIC||net_mail->size!=sizeof(*net_mail)){an_zero(net_mail,sizeof(*net_mail));net_mail->magic=AN_MAGIC;net_mail->size=sizeof(*net_mail);}
 net_mail->generation++;net_mail->online=0;net_mail->error=0;net_mail->heartbeat=GetTickCount();
 ab_zero(&net_client,sizeof(net_client));
 /* A port that predates attach must redial; never resume an old PPP stream. */
 if(net_mail->session){net_client.failed_session=net_mail->session;net_client.error=AC_IO;}
 ReleaseMutex(net_mutex);
 thread=CreateThread(0,0,network_worker,0,0,0);
 if(!thread){net_publish(0,net_session(0),0,0x1006);InterlockedExchange(&net_running,0);return 1;}
 CloseHandle(thread);return 1;
}
DWORD AzeraNetworkState(void){return (InterlockedCompareExchange(&running,0,0)?1u:0u)|(InterlockedCompareExchange(&net_running,0,0)?2u:0u)|((abandoned||net_abandoned)?4u:0u);}
