/* USB client for the experimental Azera BLE bridge; never accesses OEM UARTs. */
#include "ce_abi.h"
#include "mailbox.h"
#include "wifi_mailbox.h"

static HANDLE module, pin, mutex, mapping, device;
static ABMailbox *mail;
static HANDLE wifi_mapping;
static AWMailbox *wifi_mail;
static CEUSB api;
static volatile int32_t running, stopping;
static USBRequest request; /* Never stack-backed while an async transfer is live. */
static uint8_t wire[AW_COMMAND_BYTES];
static HANDLE abandoned;
static unsigned generation;

BOOL DllEntry(HANDLE h,DWORD reason,void *reserved) {
    (void)reserved;if(reason==1)module=h;return 1;
}
static int lock(void) {
    DWORD r=WaitForSingleObject(mutex,50);
    return r==0||r==0x80; /* WAIT_ABANDONED still acquires ownership */
}
static DWORD last_fault;
static void state(DWORD s,DWORD err) {
    if(err)last_fault=err;
    if(lock()){mail->state=s;mail->last_error=err;mail->heartbeat=GetTickCount();ReleaseMutex(mutex);}
}
static int stopped(void){return InterlockedCompareExchange(&stopping,0,0)!=0;}
/* Why the last vendor transfer failed: 1 = USBVendor returned no handle (error
 * = GetLastError), 2 = no completion in 500 ms (cancelled), 3 = status error or
 * short (error, bytes). Read by the lab driver's attach log. */
static DWORD xfer_why,xfer_error,xfer_bytes;
/* 2.0.14: one control transfer at a time on the device's endpoint 0, across the
 * base worker and AzeraBridgeNet's network worker. The car's MUSB host has a
 * single EP0 for every device; two workers overlapping requests is the prime
 * suspect for the corrupted SETUP (2.0.10) and the host wedging after ~1000
 * requests (2.0.12, 2.0.13). 3 s wait: a holder never keeps it longer than that. */
static HANDLE ep0;
static int ep0_take(void){DWORD r;if(!ep0)return 1;r=WaitForSingleObject(ep0,3000);return r==0||r==0x80;}
static void ep0_give(void){if(ep0)ReleaseMutex(ep0);}
static int transfer1_locked(int input,unsigned command,uint16_t value,unsigned at,unsigned size);
static int transfer1(int input,unsigned command,uint16_t value,unsigned at,unsigned size) {
    int ok;if(!ep0_take()){xfer_why=4;xfer_error=0;xfer_bytes=0;return 0;}
    ok=transfer1_locked(input,command,value,at,size);ep0_give();return ok;
}
static int transfer1_locked(int input,unsigned command,uint16_t value,unsigned at,unsigned size) {
    HANDLE t;DWORD start,bytes=0,error=0;int ok;
    if(stopped()||abandoned||at+size>sizeof(wire))return 0;
    request.type=input?0xc0:0x40;request.request=(uint8_t)command;
    request.value=value;request.index=0;request.length=(uint16_t)size;
    t=USB_FN(&api,14,USBVendor)(device,0,0,CE_USB_NO_WAIT|(input?CE_USB_IN:0),&request,wire+at,0);
    if(!t){xfer_why=1;xfer_error=GetLastError();xfer_bytes=0;return 0;}
    start=GetTickCount();
    while(!USB_FN(&api,32,USBComplete)(t)) {
        if(stopped()||(DWORD)(GetTickCount()-start)>1000)break;
        Sleep(5);
    }
    if(!USB_FN(&api,32,USBComplete)(t)) {
        xfer_why=2;xfer_error=0;xfer_bytes=0;
        USB_FN(&api,35,USBAbort)(t,CE_USB_NO_WAIT);start=GetTickCount();
        while(!USB_FN(&api,32,USBComplete)(t)&&(DWORD)(GetTickCount()-start)<500)Sleep(5);
        if(!USB_FN(&api,32,USBComplete)(t)) {
            /* Retain DMA buffer, context and pinned DLL until reboot. Do not
             * reuse/free memory if the original driver cannot finish abort. */
            abandoned=t;state(AB_FAULT,0x1001);return 0;
        }
        if(!USB_FN(&api,36,USBClose)(t)){abandoned=t;state(AB_FAULT,0x1007);}
        return 0;
    }
    ok=USB_FN(&api,33,USBStatus)(t,&bytes,&error)&&!error&&bytes==size;
    if(!ok){xfer_why=3;xfer_error=error;xfer_bytes=bytes;}
    if(!USB_FN(&api,36,USBClose)(t)){abandoned=t;state(AB_FAULT,0x1007);return 0;}
    return ok;
}
/* 2.0.8: over one 64-byte packet (only AW_COMMAND, 112 bytes, value 0), send numbered
 * 64-byte chunks (value = chunk + 1): a multi-packet control transfer hung the car's
 * USB stack in the 2.0.7 car run. The lab firmware accepts both forms. */
static int transfer(int input,unsigned command,uint16_t value,unsigned size) {
    unsigned at,len,k;
    if(size<=64||value)return transfer1(input,command,value,0,size);
    for(k=0,at=0;at<size;k++,at+=len){len=size-at<64?size-at:64;if(!transfer1(input,command,(uint16_t)(k+1),at,len))return 0;}
    return 1;
}
#include "wifi_worker.h"
static DWORD worker(void *unused) {
    uint32_t epoch=0,next_info=0;unsigned failures=0,waiting=1;uint8_t outgoing[20],incoming[20];int have,phone_ready=0;
    (void)unused;
    last_fault=0;state(AB_PROBING,0);
    while(!stopped()&&!abandoned) {
        if(!next_info||(int32_t)(GetTickCount()-next_info)>=0) {
            /* 2.0.7: the first request right after attach may fail (car run 2.0.6:
             * attached, no request ever reached the board): retry ~2 s first. */
            {int tries,good=0;for(tries=0;tries<10&&!stopped()&&!abandoned;tries++){ab_zero(wire,20);
              if(transfer(1,AB_INFO,0,16)&&wire[0]=='A'&&wire[1]=='Z'&&wire[2]=='B'&&wire[3]=='R'&&wire[4]==1&&wire[5]==20){good=1;break;}
              if(abandoned)break;
              Sleep(200);}
             if(!good){state(AB_FAULT,0x1002);break;}}
            phone_ready=wire[6]&1;
            /* 2.0.14: firmware that sets bit 1 reports the frames waiting in byte 7;
             * older firmware: keep peeking every pass as before. */
            waiting=(wire[6]&2)?wire[7]:1u;
            if(lock()) {
                if(epoch!=ab_u32(wire+8)) {
                    epoch=ab_u32(wire+8);mail->phone_epoch=epoch;
                    ab_zero(&mail->to_phone,sizeof(mail->to_phone));
                    ab_zero(&mail->from_phone,sizeof(mail->from_phone));
                }
                mail->state=(wire[6]&1)?AB_READY:AB_NO_PHONE;
                mail->heartbeat=GetTickCount();mail->last_error=0;ReleaseMutex(mutex);
            }
            next_info=GetTickCount()+(phone_ready?200:500);   /* 2.0.14: was 250 always */
            wifi_poll();
            if(stopped()||abandoned)break;
        }
        if(!phone_ready){Sleep(100);continue;}
        have=0;
        if(lock()){if(mail->state==AB_READY)have=ab_peek(&mail->to_phone,outgoing);ReleaseMutex(mutex);}
        if(have) {
            ab_copy(wire,outgoing,20);
            if(transfer(0,AB_PUT,0,20)) {
                if(lock()){ab_ack(&mail->to_phone,ab_u16(outgoing+4));ReleaseMutex(mutex);}
                failures=0;
            } else if(++failures>=10){state(AB_FAULT,0x1003);break;}
        }
        if(!waiting){Sleep(have?5:50);continue;}   /* nothing for the car: no empty AB_PEEK */
        ab_zero(wire,20);
        if(!transfer(1,AB_PEEK,0,20)){if(++failures>=10){state(AB_FAULT,0x1004);break;}Sleep(100);continue;}
        ab_copy(incoming,wire,20);
        if(!incoming[0]&&!incoming[1])waiting=0;   /* empty: wait for the next AB_INFO count */
        if(incoming[0]||incoming[1]) {
            if(!ab_valid(incoming)){state(AB_FAULT,0x1005);break;}
            have=0;if(lock()){have=ab_push(&mail->from_phone,incoming);ReleaseMutex(mutex);}
            if(have){if(!transfer(0,AB_ACK,ab_u16(incoming+4),0))failures++;else failures=0;}
        }
        Sleep(50);
    }
    if(stopped()&&!last_fault)state(AB_OFFLINE,0);   /* a fault this run (e.g. 0x1002) is kept */
    wifi_mark(AW_LINK_OFFLINE,0);
#ifdef AB_WORKER_EXIT_HOOK
    AB_WORKER_EXIT_HOOK(stopped(),last_fault);
#endif
    /* The explicit self-reference is retained for the lab driver's lifetime:
     * USBD may unload its reference while this worker is cancelling a transfer.
     * Memory/handles are bounded, reused on reconnect, and released by reboot. */
    InterlockedExchange(&running,0);return 0;
}
BOOL BridgeNotify(void *ctx,DWORD code,void *a,void *b,void *c,void *d) {
    (void)ctx;(void)a;(void)b;(void)c;(void)d;
    if(code!=CE_USB_CLOSE_DEVICE)return 0;
    InterlockedExchange(&stopping,1);return 1;
}
BOOL USBDeviceAttach(HANDLE h,const CEUSB *u,const void *iface,LPCWSTR id,BOOL *accept,const USBSettings *s,DWORD unused) {
    WCHAR path[260];HANDLE thread;const uint8_t *info;
    typedef const void *(*GetInfo)(HANDLE);
    (void)id;(void)unused;
    if(!accept)return 0;*accept=0;
    if(!s||s->bytes<40||s->vid!=AB_VID||s->pid!=AB_PID||s->release!=AB_RELEASE||iface||!u||u->bytes<148)return 0;
    if(!u->fn[2]||!u->fn[3]||!u->fn[12]||!u->fn[13]||!u->fn[31]||!u->fn[32]||!u->fn[34]||!u->fn[35])return 0;
    info=(const uint8_t*)USB_FN(u,13,GetInfo)(h);
    /* USB_DEVICE begins with dwCount then an 18-byte USB device descriptor. */
    if(!info||ab_u32(info)<22||info[4]!=18||info[5]!=1||info[8]!=0xff||
       ab_u16(info+12)!=AB_VID||ab_u16(info+14)!=AB_PID||ab_u16(info+16)!=AB_RELEASE)return 0;
    if(abandoned||InterlockedCompareExchange(&running,1,0))return 0;
    if(!pin) {
        DWORD n=GetModuleFileNameW(module,path,260);
        if(!n||n>=260||(pin=LoadLibraryW(path))==0)goto fail;
    }
    if(!mutex)mutex=CreateMutexW(0,0,AB_LOCK_NAME);
    if(!ep0)ep0=CreateMutexW(0,0,0);
    if(!mutex)goto fail;
    if(!mapping)mapping=CreateFileMappingW((HANDLE)0xffffffffu,0,4,0,sizeof(ABMailbox),AB_MAIL_NAME);
    if(!mapping)goto fail;
    if(!mail)mail=(ABMailbox*)MapViewOfFile(mapping,2,0,0,sizeof(ABMailbox));
    if(!mail||!lock())goto fail;
    ab_zero(mail,sizeof(*mail));mail->magic=AB_MAIL_MAGIC;mail->size=sizeof(*mail);
    mail->generation=++generation;mail->state=AB_PROBING;ReleaseMutex(mutex);
    /* Optional service cannot change the BLE mailbox size or readiness. */
    if(!wifi_mapping)wifi_mapping=CreateFileMappingW((HANDLE)0xffffffffu,0,4,0,sizeof(AWMailbox),AW_MAIL_NAME);
    if(wifi_mapping&&!wifi_mail)wifi_mail=(AWMailbox*)MapViewOfFile(wifi_mapping,2,0,0,sizeof(AWMailbox));
    if(wifi_mail&&lock()) {
        ab_zero(wifi_mail,sizeof(*wifi_mail));wifi_mail->magic=AW_MAIL_MAGIC;wifi_mail->size=sizeof(*wifi_mail);
        wifi_mail->generation=generation;wifi_mail->link=AW_LINK_PROBING;ReleaseMutex(mutex);
    }
    wifi_next=wifi_revision=wifi_ap_next=wifi_failures=0;ab_zero(wifi_aps,sizeof(wifi_aps));
    ab_zero(&api,sizeof(api));ab_copy(&api,u,u->bytes<sizeof(api)?u->bytes:sizeof(api));device=h;
    InterlockedExchange(&stopping,0);
    if(!USB_FN(&api,3,USBRegister)(h,BridgeNotify,0))goto fail;
    thread=CreateThread(0,0,worker,0,0,0);
    if(!thread){USB_FN(&api,4,USBRegister)(h,BridgeNotify,0);goto fail;}
    CloseHandle(thread);*accept=1;return 1;
fail:
    if(mail&&mutex)state(AB_FAULT,0x1006);
    InterlockedExchange(&running,0);return 0;
}
