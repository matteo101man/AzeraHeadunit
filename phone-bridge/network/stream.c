/* Experimental, isolated serial stream for a PPP data path. No OEM port IO.
   Not included in the car package or registered outside disposable CE boots. */
#include "ce_abi.h"
#include "net_mailbox.h"
static HANDLE module,pin,mutex,mapping;
static ANMailbox *mail;
static volatile int32_t active,opened,stopping;
typedef struct {volatile DWORD id,mask,modem;} Control;
static Control controls[16];static DWORD control_generation,data_modem;
static DWORD token,wait_mask;static volatile int32_t read_epoch,write_epoch,tx_paused,tx_pending;
static uint8_t dcb[28]={28,0,0,0,0,0xc2,1,0,1,0,0,0,0,0,0,0,0,0,8,0,0,17,19,0,0,0,0,0};
static DWORD timeouts[5]={0xffffffffu,0,100,0,1000};
BOOL DllEntry(HANDLE h,DWORD reason,void *unused){(void)unused;if(reason==1)module=h;return 1;}
static int lock(void){DWORD r=WaitForSingleObject(mutex,50);return r==0||r==0x80;}
static int current(DWORD context){return active&&!stopping&&opened&&context==token;}
static Control *control(DWORD context){unsigned i;if(!(context&0x80000000u)||!active||stopping)return 0;
 for(i=0;i<16;i++)if(controls[i].id==context)return &controls[i];return 0;}
static int valid_io(DWORD context){return current(context)||control(context)!=0;}
static volatile DWORD *mask_for(DWORD context){Control*c=control(context);if(c)return &c->mask;if(current(context))return &wait_mask;return 0;}
static void lifecycle(DWORD code,DWORD a,DWORD b){if(mail&&mutex&&lock()){
 if(mail->trace_count<AN_TRACE){DWORD i=mail->trace_count++;mail->trace[i][0]=code;mail->trace[i][1]=a;mail->trace[i][2]=b;}ReleaseMutex(mutex);}}
DWORD AZN_Init(DWORD context){WCHAR path[260];DWORD n;(void)context;
 if(InterlockedCompareExchange(&active,1,0))return 0;
 if(!pin){n=GetModuleFileNameW(module,path,260);if(!n||n>=260||!(pin=LoadLibraryW(path)))goto fail;}
 if(!mutex)mutex=CreateMutexW(0,0,W("AzeraBridgeLab.NetLock.v1"));if(!mutex)goto fail;
 if(!mapping)mapping=CreateFileMappingW((HANDLE)0xffffffffu,0,4,0,sizeof(ANMailbox),W("AzeraBridgeLab.Net.v1"));
 if(mapping&&!mail)mail=(ANMailbox*)MapViewOfFile(mapping,2,0,0,sizeof(ANMailbox));
 if(!mail||!lock())goto fail;
 if(mail->magic!=AN_MAGIC||mail->size!=sizeof(*mail)){an_zero(mail,sizeof(*mail));mail->magic=AN_MAGIC;mail->size=sizeof(*mail);mail->generation=1;}
 ReleaseMutex(mutex);InterlockedExchange(&stopping,0);return 1;
fail:InterlockedExchange(&active,0);return 0;
}
BOOL AZN_Deinit(DWORD context){unsigned i;(void)context;InterlockedExchange(&stopping,1);InterlockedExchange(&opened,0);InterlockedExchange(&active,0);
 for(i=0;i<16;i++)controls[i].id=0;
 /* Pin and bounded handles stay until reboot, including any in-flight caller. */
 return 1;}
DWORD AZN_Open(DWORD context,DWORD access,DWORD share){(void)context;(void)access;(void)share;
 lifecycle(0xffff0001u,access,share);
 /* Unimodem opens a second, zero-access handle to query the serial port while
    its data handle is live. It must not take ownership of that data session. */
 if(!access){unsigned i;DWORD id;if(!active||stopping||!lock())return 0;
  for(i=0;i<16;i++)if(!controls[i].id)break;
  if(i==16){ReleaseMutex(mutex);SetLastError(170);return 0;}
  if(!++control_generation||control_generation>=0x80000000u)control_generation=1;
  id=control_generation|0x80000000u;controls[i].mask=0;controls[i].modem=mail->online?0xb0:0;controls[i].id=id;
  ReleaseMutex(mutex);return id;}
 if(!active||stopping||InterlockedCompareExchange(&opened,1,0)){SetLastError(170);return 0;}
 if(!lock()){InterlockedExchange(&opened,0);SetLastError(170);return 0;}
 if(!++token||token>=0x80000000u)token=1;mail->session=token;wait_mask=0;InterlockedExchange(&tx_paused,0);
 data_modem=mail->online?0xb0:0;
 InterlockedExchange(&tx_pending,0);
 InterlockedExchange(&read_epoch,read_epoch+1);InterlockedExchange(&write_epoch,write_epoch+1);
 an_zero(&mail->to_net,sizeof mail->to_net);an_zero(&mail->from_net,sizeof mail->from_net);
 ReleaseMutex(mutex);return token;}
BOOL AZN_Close(DWORD context){lifecycle(0xffff0002u,context,token);
 if(context&0x80000000u){Control*c;if(!lock())return 0;c=control(context);if(c)c->id=0;ReleaseMutex(mutex);return c!=0;}
 if(context!=token)return 0;InterlockedExchange(&opened,0);
 if(lock()){if(mail->session==context)mail->session=0;ReleaseMutex(mutex);}return 1;}
static DWORD total_timeout(DWORD multiple,DWORD constant,DWORD size){uint64_t limit=(uint64_t)multiple*size+constant;
 return limit>0x7fffffffu?0x7fffffffu:(DWORD)limit;}
DWORD AZN_Read(DWORD context,void *data,DWORD size){DWORD start=GetTickCount(),last=start,n,used=0,t[5],limit,epoch=(DWORD)read_epoch;int any,immediate;
 if(size>AN_CAPACITY){SetLastError(87);return 0xffffffffu;}if(!lock()){SetLastError(170);return 0xffffffffu;}
 an_copy(t,timeouts,sizeof(t));ReleaseMutex(mutex);
 immediate=t[0]==0xffffffffu&&!t[1]&&!t[2];any=t[0]==0xffffffffu;
 limit=any?t[2]:total_timeout(t[1],t[2],size);
 while(current(context)&&(DWORD)read_epoch==epoch){
  if(lock()){n=an_get(&mail->from_net,(uint8_t*)data+used,size-used);ReleaseMutex(mutex);if(n){used+=n;last=GetTickCount();}}
  if(used==size||(any&&used)||immediate||(limit&&GetTickCount()-start>=limit)||(!any&&used&&t[0]&&GetTickCount()-last>=t[0])){
   if(!used)lifecycle(0xffff0003u,size,limit);SetLastError(0);return used;}
  Sleep(5);
 }SetLastError(995);return 0xffffffffu;}
DWORD AZN_Write(DWORD context,const void*data,DWORD size){DWORD start=GetTickCount(),used=0,n,epoch=(DWORD)write_epoch;
 if(size>AN_CAPACITY){SetLastError(87);return 0xffffffffu;}
 while(used<size&&current(context)&&(DWORD)write_epoch==epoch){
  if(!tx_paused&&lock()){n=an_put(&mail->to_net,(const uint8_t*)data+used,size-used);if(n)InterlockedExchange(&tx_pending,1);ReleaseMutex(mutex);used+=n;}
  if(used==size||GetTickCount()-start>=1000)break;Sleep(5);
 }return used;}
DWORD AZN_Seek(DWORD context,int32_t move,DWORD kind){(void)context;(void)move;(void)kind;SetLastError(50);return 0xffffffffu;}
static int output(void*out,DWORD capacity,DWORD*actual,const void*data,DWORD n){if(!out||capacity<n)return 0;
 an_copy(out,data,n);if(actual)*actual=n;return 1;}
BOOL AZN_IOControl(DWORD context,DWORD code,void *input,DWORD in_size,void *out,DWORD out_size,DWORD *actual){
 DWORD fn=(code>>2)&0xfff,value;
 if(actual)*actual=0;if(!valid_io(context)){SetLastError(6);return 0;}
 if(lock()){
  if(mail->trace_count<AN_TRACE){DWORD i=mail->trace_count++;mail->trace[i][0]=code;mail->trace[i][1]=in_size;mail->trace[i][2]=out_size;}
  ReleaseMutex(mutex);
 }
 if((code>>16)!=0x1b||(code&3)){SetLastError(50);return 0;}
 /* Numeric ABI observed from this ROM's actual Coredll comm APIs. Unsupported
    requests fail; a getter must never succeed without returning its data. */
 if(fn==15&&input&&in_size==20){if(!lock())return 0;an_copy(timeouts,input,20);ReleaseMutex(mutex);
  lifecycle(0xffff0010u,timeouts[0],timeouts[1]);lifecycle(0xffff0011u,timeouts[2],timeouts[4]);return 1;}
 if(fn==16){int ok;if(!lock())return 0;ok=output(out,out_size,actual,timeouts,20);ReleaseMutex(mutex);return ok;}
 if(fn==10&&input&&in_size==4){volatile DWORD*p;if(!lock())return 0;p=mask_for(context);if(!p){ReleaseMutex(mutex);return 0;}an_copy(&value,input,4);*p=value;ReleaseMutex(mutex);return 1;}
 if(fn==9){volatile DWORD*p;if(!lock())return 0;p=mask_for(context);if(!p){ReleaseMutex(mutex);return 0;}value=*p;ReleaseMutex(mutex);return output(out,out_size,actual,&value,4);}
 if(fn==11){volatile DWORD*p=mask_for(context);DWORD mask;if(!p||!out||out_size<4)return 0;mask=*p;
  while(valid_io(context)&&*p==mask&&mask){
   value=0;if(lock()){Control*c=control(context);DWORD modem=mail->online?0xb0:0,old=c?c->modem:data_modem;
    if(mail->from_net.count)value|=1;if(tx_pending&&!mail->to_net.count)value|=4;if(mail->error)value|=0x80;
    if((modem^old)&0x10)value|=8;if((modem^old)&0x20)value|=16;if((modem^old)&0x80)value|=32;
    if(c)c->modem=modem;else data_modem=modem;ReleaseMutex(mutex);}
   value&=mask;if(value){if(value&4)InterlockedExchange(&tx_pending,0);return output(out,out_size,actual,&value,4);}Sleep(10);
  }
  value=0;if(valid_io(context))return output(out,out_size,actual,&value,4);SetLastError(995);return 0;
 }
 if(fn==12){DWORD values[4];if(!out||out_size<16||!lock())return 0;
  values[0]=mail->error;values[1]=0;values[2]=mail->from_net.count;values[3]=mail->to_net.count;
  an_copy(out,values,16);mail->error=0;ReleaseMutex(mutex);if(actual)*actual=16;return 1;}
 if(fn==13){if(!lock())return 0;value=mail->online?0xb0:0;ReleaseMutex(mutex);return output(out,out_size,actual,&value,4);}
 if(fn==14){static const DWORD properties[16]={0x00020040u,1,0,AN_CAPACITY,AN_CAPACITY,0x10000000u,1,0xc7,0x1f,0x10022000u,0x01010008u,AN_CAPACITY,AN_CAPACITY,0,0,0};
  return output(out,out_size,actual,properties,sizeof(properties));}
 if(fn==20){int ok;if(!lock())return 0;ok=output(out,out_size,actual,dcb,28);ReleaseMutex(mutex);return ok;}
 if(fn==21&&input&&in_size==28){if(!lock())return 0;an_copy(dcb,input,28);ReleaseMutex(mutex);return 1;}
 if(fn==17&&input&&in_size==4){an_copy(&value,input,4);if(value&~15u)return 0;if(!lock())return 0;
  if(value&1)InterlockedExchange(&write_epoch,write_epoch+1);
  if(value&2)InterlockedExchange(&read_epoch,read_epoch+1);
  if(value&4)an_zero(&mail->to_net,sizeof mail->to_net);
  if(value&8)an_zero(&mail->from_net,sizeof mail->from_net);
  ReleaseMutex(mutex);return 1;}
 if(fn==18)return input&&in_size==8; /* Queue-size hints; storage stays bounded. */
 if(fn>=1&&fn<=6)return !in_size&&!out_size; /* Virtual break/DTR/RTS controls. */
 if(fn==7){InterlockedExchange(&tx_paused,1);return 1;}
 if(fn==8){InterlockedExchange(&tx_paused,0);return 1;}
 if(fn==19&&input&&in_size==1){int ok=0;if(lock()){ok=an_put(&mail->to_net,(const uint8_t*)input,1)==1;ReleaseMutex(mutex);}return ok;}
 SetLastError(50);return 0;
}
void AZN_PowerUp(DWORD context){(void)context;}
void AZN_PowerDown(DWORD context){(void)context;}
