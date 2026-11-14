/* Combined lab client: one USBD owner, separate persistent DMA buffers.
   The verified BLE/Wi-Fi source and its normal build remain unchanged. */
#define USBDeviceAttach AzeraBaseAttach
#include "../../ce/driver.c"
#undef USBDeviceAttach
#include "../net_mailbox.h"
#include "../usb-client.h"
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
static int net_transfer(void*unused,int input,unsigned op,uint8_t*p,unsigned n){HANDLE t;DWORD start,bytes=0,error=0;int ok;(void)unused;
 if(stopped()||net_abandoned||abandoned||n>sizeof(net_wire))return 0;
 if(!input)ab_copy(net_wire,p,n);else ab_zero(net_wire,n);
 net_request.type=input?0xc0:0x40;net_request.request=(uint8_t)op;net_request.value=net_request.index=0;net_request.length=(uint16_t)n;
 t=USB_FN(&api,14,USBVendor)(device,0,0,CE_USB_NO_WAIT|(input?CE_USB_IN:0),&net_request,net_wire,0);if(!t)return 0;
 start=GetTickCount();while(!USB_FN(&api,32,USBComplete)(t)){if(stopped()||GetTickCount()-start>500)break;Sleep(1);}
 if(!USB_FN(&api,32,USBComplete)(t)){
  USB_FN(&api,35,USBAbort)(t,CE_USB_NO_WAIT);start=GetTickCount();
  while(!USB_FN(&api,32,USBComplete)(t)&&GetTickCount()-start<500)Sleep(1);
  if(!USB_FN(&api,32,USBComplete)(t)){net_dma_fault(t,0x1001);return 0;}
  if(!USB_FN(&api,36,USBClose)(t))net_dma_fault(t,0x1007);return 0;
 }
 ok=USB_FN(&api,33,USBStatus)(t,&bytes,&error)&&!error&&bytes==n;
 if(!USB_FN(&api,36,USBClose)(t)){net_dma_fault(t,0x1007);return 0;}
 if(ok&&input)ab_copy(p,net_wire,n);return ok;
}
static DWORD network_worker(void*unused){ACIO io={0,net_session,net_peek,net_consume,net_deliver,net_publish,net_transfer};unsigned budget;int result;(void)unused;
 while(!stopped()&&!abandoned&&!net_abandoned){
  result=0;for(budget=0;budget<4&&!stopped()&&!abandoned&&!net_abandoned;budget++){result=ac_tick(&net_client,&io);if(result<=0)break;}
  if(result<0)break;Sleep(result?1:5);
 }
 net_publish(0,net_session(0),0,net_client.error);InterlockedExchange(&net_running,0);return 0;
}
BOOL USBDeviceAttach(HANDLE h,const CEUSB*u,const void*iface,LPCWSTR id,BOOL*accept,const USBSettings*s,DWORD unused){HANDLE thread;
 if(!accept)return 0;*accept=0;
 if(net_abandoned||InterlockedCompareExchange(&net_running,1,0))return 0;
 if(!AzeraBaseAttach(h,u,iface,id,accept,s,unused)){InterlockedExchange(&net_running,0);return 0;}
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
