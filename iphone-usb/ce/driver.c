/* Direct iPhone USB laboratory client. No OEM media/controller calls. */
#include "ce_abi.h"
#include "status.h"
#include "probe.h"
#include "transfer_trace.h"
#include "../core/lockdown.h"
#include "../core/pair.h"
#include "../core/tls.h"
#include "../core/pairing.h"   /* 2.0.1: the car pairs with the iPhone itself */
#include "../core/qt.h"
#include "mirror.h"
#include "video.h"
#include "audio.h"
#include "phone-time.h"
static HANDLE module,pin,mutex,mapping,device,in_pipe,out_pipe,abandoned;
static IPStatus *status;static CEUSB api;static unsigned abandoned_transfer;
static volatile int32_t running,stopping;static unsigned generation;
static uint8_t control[IP_CONFIG_MAX],rx[16384],packet[IP_PACKET_MAX],tx[4096],app[IP_LOCKDOWN_BIG+4];
static uint8_t tcp_buf[18432],pair_raw[IP_PAIR_MAX];static unsigned tcp_have,have_ids,have_pair;
static char host_id[40],system_buid[40];static IPPair pair;static IPTls tls_state;static unsigned trust_code,tls_cipher;
static uint8_t in_desc[7],out_desc[7];static USBRequest request;
static HANDLE pending_wait;
static unsigned investigate_phase,plist_read,read_hint,tls_active,tls_framed,drain_read;static DWORD visit_tick,visit_device;
static int mirror_lock(void);
static void rx_toggle_resync(void);
static void investigation(unsigned,HANDLE,unsigned,DWORD);
static void mirror_record(unsigned,const uint8_t*,unsigned);
static void mux_step(unsigned,unsigned,unsigned);
static unsigned packet_used;static DWORD usb_error,last_bytes,observed_pid;
static IPMux mux;
/* Screen-capture probe. Counters persist across re-enumeration (DLL pinned). */
#define QT_BUF (1u<<20)
#define QT_CHUNK 16384u     /* whole-packet request cap, like the car's usbmsc.dll */
#define QT_START_WAIT 60u   /* frame start: a short (under one packet) message never completes, cancel */
#define QT_EXACT_WAIT 1500u /* exact rest of a known frame: completes as soon as it arrives */
#define QT_NEED_RETRY 700u  /* no FEED this long after our NEED: ask again (the FEED was lost) */
#define QT_FIRST_SILENT 4000u /* capture read first: give up after this long with no byte at all */
static uint8_t qt_in[7],qt_out[7],qbuf[QT_BUF],qout[1024];static unsigned qt_value,qt_active,qt_number,qused,qlens[QT_OUT_MAX];
static unsigned enable_count,qt_sessions,mux_values;static QTSession qs;
/* G Market continuous capture (command 7): stream until command 8 or detach.
 * qt_enabled_by_us persists across re-enumeration (the DLL stays loaded): a
 * capture configuration this driver did not just enable is a stale session
 * that stays silent, so it is disabled first and re-enabled on the next attach. */
static unsigned qt_continuous,qt_enabled_by_us;
static HANDLE mirror_mutex,mirror_mapping;static IPMirror *mirror;
static HANDLE transfer_mutex,transfer_mapping;static IPTransferTrace *transfers;
static IPTransferTrace archived_trace;
static DWORD trace_kind,trace_flags,trace_requested;static uint8_t *trace_buffer;
static void transfer_log(DWORD start,DWORD count,DWORD error,DWORD result){
    DWORD r;IPTransferRecord *entry;if(!transfers||!transfer_mutex)return;
    r=WaitForSingleObject(transfer_mutex,50);if(r!=0&&r!=0x80)return;
    if(transfers->count>=IP_TRACE_RECORDS){transfers->dropped++;ReleaseMutex(transfer_mutex);return;}
    entry=&transfers->records[transfers->count++];ip_zero(entry,sizeof(*entry));
    entry->kind=trace_kind;entry->tick=start;entry->elapsed=GetTickCount()-start;entry->flags=trace_flags;entry->requested=trace_requested;
    entry->returned=count;entry->error=error;entry->result=result;
    if(trace_buffer&&count<=trace_requested)ip_copy(entry->data,trace_buffer,count>64?64:count);
    ReleaseMutex(transfer_mutex);
}
static HANDLE probe_mutex,probe_mapping;static IPProbe *probe;
static void trace_attach(DWORD reason,const USBSettings *s,const CEUSB *u,const void *iface,DWORD detail){
    DWORD r;if(!probe_mutex)probe_mutex=CreateMutexW(0,0,IP_PROBE_LOCK);if(!probe_mutex)return;
    if(!probe_mapping)probe_mapping=CreateFileMappingW((HANDLE)0xffffffffu,0,4,0,sizeof(IPProbe),IP_PROBE_NAME);
    if(!probe&&probe_mapping)probe=(IPProbe*)MapViewOfFile(probe_mapping,2,0,0,sizeof(IPProbe));if(!probe)return;
    r=WaitForSingleObject(probe_mutex,50);if(r!=0&&r!=0x80)return;
    if(probe->magic!=IP_PROBE_MAGIC||probe->size!=sizeof(*probe)){ip_zero(probe,sizeof(*probe));probe->magic=IP_PROBE_MAGIC;probe->size=sizeof(*probe);}
    if(reason==0)probe->calls++;
    probe->reason=reason;probe->tick=GetTickCount();probe->vid=s&&s->bytes>=40?s->vid:0;
    probe->pid=s&&s->bytes>=40?s->pid:0;probe->api_bytes=u?u->bytes:0;probe->interface_driver=iface!=0;probe->detail=detail;
    ReleaseMutex(probe_mutex);
}
BOOL DllEntry(HANDLE h,DWORD reason,void *reserved){(void)reserved;if(reason==1)module=h;return 1;}
static int lock(void){DWORD r=WaitForSingleObject(mutex,50);return r==0||r==0x80;}
static int stopped(void){return InterlockedCompareExchange(&stopping,0,0)!=0;}
static void state(unsigned s,unsigned err){if(lock()){status->state=s;status->error=err;status->heartbeat=GetTickCount();status->last_usb_error=usb_error;status->last_bytes=last_bytes;ReleaseMutex(mutex);}}
static HANDLE issue_bulk(HANDLE pipe,DWORD flags,unsigned n,uint8_t *buffer){
    HANDLE t;DWORD error;investigation(1,pipe,n,0);
    SetLastError(0);t=USB_FN(&api,29,USBBulk)(pipe,0,0,flags,n,buffer,0);error=GetLastError();
    investigation(2,t,n,error);SetLastError(error);return t;
}
static int close_transfer(HANDLE t){
    int ok;DWORD error;SetLastError(0);ok=USB_FN(&api,36,USBClose)(t);error=GetLastError();
    investigation(4,t,ok,error);SetLastError(error);return ok;
}
static void probe_pending(HANDLE t,unsigned limit){
    DWORD count=0,error=0,raw;int ok;SetLastError(0);ok=USB_FN(&api,33,USBStatus)(t,&count,&error);raw=GetLastError();
    investigation(13,t,(count&0x7fffffffu)|(ok?0x80000000u:0),error?error:raw);
    if(ok&&count&&count<=limit&&trace_kind==4)mirror_record(10,rx,count);
}
/* Owned buffers remain static and the DLL stays pinned if cancellation fails. */
/* 2.0.18: bulk transfers poll fast. With Sleep(5) every 512-byte read cost at
 * least 5 ms (about 100 KB/s), far below the phone's screen video. Spin with
 * Sleep(0) first (it only yields to equal priority; the decoder runs below
 * normal), then Sleep(1). Control transfers keep the old 5 ms polling. */
#define IP_FAST_SPIN 400u
static int finish(HANDLE t,unsigned timeout,unsigned limit,unsigned *bytes){
    DWORD start=GetTickCount(),begun=start,count=0,error=0,seen=0;int ok,early=0;unsigned checkpoint=0,reason,spin=0;
    if(!t){usb_error=GetLastError();transfer_log(start,0,usb_error,1);pending_wait=0;return 0;}
    pending_wait=t;
    while(!USB_FN(&api,32,USBComplete)(t)){
        if(stopped()||(DWORD)(GetTickCount()-start)>=timeout)break;
        if(trace_kind==4&&(DWORD)(GetTickCount()-start)>=(checkpoint+1)*1000u&&checkpoint<4){checkpoint++;probe_pending(t,limit);}
        /* 2.0.5: reads are one packet at most (see read_packet), so bytes on a
         * still-pending read mean the phone's short packet has arrived: cancel
         * now instead of after the full wait (same bytes, kept after cancel). */
        if(trace_kind==4&&limit<=512&&(trace_flags&CE_USB_SHORT_OK)){DWORD c=0,e=0;
            if(USB_FN(&api,33,USBStatus)(t,&c,&e)&&c&&c<limit){if(c==seen){early=1;break;}seen=c;}}
        if(trace_kind==3||trace_kind==4){if(spin<IP_FAST_SPIN){spin++;Sleep(0);}else Sleep(1);}
        else Sleep(5);
    }
    if(!USB_FN(&api,32,USBComplete)(t)){
        reason=stopped()?1:early?3:2;if(mirror&&mirror_lock()){mirror->reserved[2]=(mirror->reserved[2]&0xffffu)|(reason<<16);ReleaseMutex(mirror_mutex);}
        if(!early){investigation(11,t,reason,0);probe_pending(t,limit);}
        {int ok;DWORD error;SetLastError(0);ok=USB_FN(&api,35,USBAbort)(t,CE_USB_NO_WAIT);error=GetLastError();investigation(3,t,ok,error);}start=GetTickCount();
        while(!USB_FN(&api,32,USBComplete)(t)&&(DWORD)(GetTickCount()-start)<500)Sleep(5);
        if(!USB_FN(&api,32,USBComplete)(t)){abandoned=t;abandoned_transfer=1;usb_error=0x2001;probe_pending(t,limit);investigation(14,t,reason,usb_error);transfer_log(begun,0,usb_error,4);pending_wait=0;return 0;}
        /* Capture status after completed cancellation, before closing. Never
         * accept cancelled payload as a successful protocol response. */
        if(!USB_FN(&api,33,USBStatus)(t,&count,&error)){count=0;error=GetLastError();}
        last_bytes=count;*bytes=count;
        transfer_log(begun,count,error,3);
        if(!close_transfer(t)){abandoned=t;abandoned_transfer=1;}
        usb_error=0x2002;pending_wait=0;return 0;
    }
    ok=USB_FN(&api,33,USBStatus)(t,&count,&error)&&!error&&count<=limit;
    usb_error=error;last_bytes=count;
    transfer_log(start,count,error,ok?0:2);
    if(!close_transfer(t)){abandoned=t;abandoned_transfer=1;usb_error=0x2003;pending_wait=0;return 0;}
    if(ok)*bytes=count;pending_wait=0;return ok;
}
static int descriptor(unsigned type,unsigned index,unsigned n){
    unsigned got=0;HANDLE t;if(abandoned||stopped())return 0;
    ip_zero(control,sizeof(control));
    trace_kind=1;trace_flags=CE_USB_NO_WAIT|CE_USB_IN;trace_requested=n;trace_buffer=control;
    t=USB_FN(&api,17,USBDescriptor)(device,0,0,CE_USB_NO_WAIT,(uint8_t)type,(uint8_t)index,0,(uint16_t)n,control);
    return finish(t,1000,n,&got)&&got==n;
}
static int collect(void){
    unsigned i,n,current=0,got=0;IPInterface found,qtf;const uint8_t *info,*native,*cached;
    qt_value=qt_active=qt_number=mux_values=0;ip_zero(qt_in,7);ip_zero(qt_out,7);
    if(!descriptor(1,0,18)||control[0]!=18||control[1]!=1||ip_le16(control+8)!=0x05ac||ip_le16(control+10)!=observed_pid)return 0;
    if(lock()){
        ip_copy(status->device_descriptor,control,18);status->release=ip_le16(control+12);
        status->config_count=control[17];ReleaseMutex(mutex);
    }
    n=control[17];if(!n||n>IP_CONFIGS)return 0;
    request.type=0x80;request.request=8;request.value=request.index=0;request.length=1;
    trace_kind=2;trace_flags=CE_USB_NO_WAIT|CE_USB_IN;trace_requested=1;trace_buffer=control;
    if(!finish(USB_FN(&api,14,USBVendor)(device,0,0,CE_USB_NO_WAIT|CE_USB_IN,&request,control,0),1000,1,&got)||got!=1)return 0;
    current=control[0];if(lock()){status->active_config=current;ReleaseMutex(mutex);}
    for(i=0;i<n;i++){
        unsigned total;if(!descriptor(2,i,9)||control[0]!=9||control[1]!=2)return 0;
        total=ip_le16(control+2);if(total<9||total>IP_CONFIG_MAX)return 0;
        if(!descriptor(2,i,total))return 0;
        if(lock()){status->config_lengths[i]=total;ip_copy(status->configs[i],control,total);ReleaseMutex(mutex);}
        if(!ip_config(control,total,256,&found))return 0;
        if(found.found&&control[5]<32)mux_values|=1u<<control[5];
        if(ip_qt_config(control,total,&qtf)&&qtf.found){qt_value=control[5];
            if(control[5]==current){qt_active=1;qt_number=qtf.number;ip_copy(qt_in,qtf.in,7);ip_copy(qt_out,qtf.out,7);}}
        if(control[5]==current&&found.found){
            /* Confirm CE's native active-interface cache agrees with raw descriptors. */
            info=(const uint8_t*)USB_FN(&api,13,USBInfo)(device);
            if(!info||ip_le32(info)<32||!ip_le32(info+28))return 0;
            cached=(const uint8_t*)(uintptr_t)ip_le32(info+28);
            if(ip_le32(cached)<13||cached[4]!=9||cached[5]!=2||cached[9]!=current)return 0;
            native=(const uint8_t*)USB_FN(&api,7,USBFindInterface)(info,(uint8_t)found.number,0);
            if(!native||ip_le32(native)<13||native[4]!=9||native[5]!=4||native[6]!=found.number||native[7]||native[8]!=2||native[9]!=255||native[10]!=254||native[11]!=2)return 0;
            ip_copy(in_desc,found.in,7);ip_copy(out_desc,found.out,7);
            if(lock()){status->interface_number=found.number;status->ep_in=in_desc[2];status->ep_out=out_desc[2];ReleaseMutex(mutex);}
        }
    }
    return 1;
}
static int write_packet(unsigned n){
    unsigned got=0,mps=ip_le16(out_desc+4);HANDLE t;
    if(stopped()||abandoned||n>sizeof(tx)||!mps){investigation(6,out_pipe,n,0);return 0;}
    /* 2.0.11: one USB packet (wMaxPacketSize) per transfer. The 2.0.10 car run timed
     * out writing the ~5 KB Pair request as one multi-packet transfer: the car's HCD
     * fails multi-packet bulk OUT like it fails multi-packet IN (read_packet). The
     * usbmux packet is still one packet to the phone, which reads by its length. */
    {unsigned at=0;while(at<n){unsigned len=n-at>mps?mps:n-at;
      trace_kind=3;trace_flags=CE_USB_NO_WAIT;trace_requested=len;trace_buffer=tx+at;
      t=issue_bulk(out_pipe,CE_USB_NO_WAIT,len,tx+at);
      if(!finish(t,1500,len,&got)||got!=len)return 0;
      at+=len;}}
    if(n%mps==0){trace_requested=0;t=issue_bulk(out_pipe,CE_USB_NO_WAIT,0,tx);if(!finish(t,1500,0,&got))return 0;}
    if(lock()){status->tx_packets++;ReleaseMutex(mutex);}return 1;
}
/* Read framing survives USB fragmentation and coalescing. Surplus bytes retained. */
static int read_packet(unsigned *n){
    DWORD start=GetTickCount();unsigned got,target,limit,profile=0,request_bytes,timeout;int success;
    while(!stopped()&&!abandoned){
        if(packet_used>=8){target=ip_be32(packet+4);
            limit=mux.version==2?16:8;if(target<limit||target>IP_PACKET_MAX)return 0;
            if(packet_used>=target){*n=target;if(lock()){status->rx_packets++;ReleaseMutex(mutex);}return 1;}
        }
        if((DWORD)(GetTickCount()-start)>=(mux.version?5000u:26000u))return 0;
        got=0;
        /* The car completes exact version reads but stalled on the first
         * 512-byte socket read. Read the base SYN reply (v2:36/v1:28)
         * before using endpoint-sized reads for connected traffic. */
        request_bytes=mux.version?((mux.connected&&read_hint)?(packet_used>=8?ip_be32(packet+4)-packet_used:packet_used?8-packet_used:read_hint):!mux.connected?(packet_used>=8?ip_be32(packet+4):((mux.version==2?16u:8u)+20u))-packet_used:ip_le16(in_desc+4)):profile==0?(packet_used<20?20-packet_used:20):profile==1?512:sizeof(rx);timeout=mux.version?5000:8000;
        /* Connected lockdown/TLS reads: the phone sends header and body in one
         * short packet (e.g. 337 bytes), so an exact header-sized read cannot
         * complete, and the original HCD never completes a short packet into a
         * larger buffer. Use a large buffer with a short wait, then keep the
         * bytes already received after a clean cancellation. */
        /* 2.0.5: but never more than one packet (wMaxPacketSize). On a read that
         * spans packets and ends short (car run: DevicePublicKey, 954 bytes), the
         * car's HCD kept only the last 442 bytes, at the buffer start, so the
         * reply could not be parsed and pairing never started. */
        drain_read=mux.connected&&read_hint;if(drain_read){request_bytes=ip_le16(in_desc+4);if(!request_bytes||request_bytes>sizeof(rx))request_bytes=sizeof(rx);timeout=250;}
        if(request_bytes>sizeof(rx))request_bytes=sizeof(rx);
        trace_kind=4;trace_flags=CE_USB_NO_WAIT|CE_USB_IN|CE_USB_SHORT_OK;trace_requested=request_bytes;trace_buffer=rx;ip_zero(rx,sizeof(rx));
        success=finish(issue_bulk(in_pipe,trace_flags,request_bytes,rx),timeout,request_bytes,&got);
        if(drain_read){drain_read=0;
            if(!success&&usb_error==0x2002&&!abandoned&&!stopped()){rx_toggle_resync();if(!got)continue;if(got>request_bytes)return 0;success=1;usb_error=0;}
        }
        if(!success){
            /* A completed clean cancellation with zero bytes can be followed
             * by a different read size, without resending or resetting mux.
             * Partial cancelled data is logged, then stops the attempt. */
            if(!mux.version&&!stopped()&&!abandoned&&usb_error==0x2002&&!got&&profile<2){profile++;continue;}return 0;
        }
        if(!got)return 0;usb_error=0;
        if(mux.version)mirror_record(2,rx,got);
        if(packet_used+got>IP_PACKET_MAX)return 0;
        ip_copy(packet+packet_used,rx,got);packet_used+=got;
    }
    return 0;
}
static void consume(unsigned n){unsigned i;for(i=n;i<packet_used;i++)packet[i-n]=packet[i];packet_used-=n;}
static int exchange(unsigned command){
    unsigned n,len,used=0;const uint8_t *payload;int v,result;DWORD start;uint32_t nonce;
    if(!in_desc[0]||!out_desc[0]){state(IP_FAULT,0x2101);return 0;}
    in_pipe=USB_FN(&api,23,USBOpenPipe)(device,in_desc);
    out_pipe=USB_FN(&api,23,USBOpenPipe)(device,out_desc);
    if(!in_pipe||!out_pipe){state(IP_FAULT,0x2102);return 0;}
    ip_zero(&mux,sizeof(mux));packet_used=0;state(IP_VERSION,0);
    if(!write_packet(ip_hello(tx))||!read_packet(&n)||(v=ip_version(packet,n))==0){state(IP_FAULT,0x2103);return 0;}
    consume(n);mux.version=(unsigned)v;mux.target_port=command==3?62078:IP_APP_PORT;
    if(lock()){status->mux_version=mux.version;ReleaseMutex(mutex);}
    if(mux.version==2&&!write_packet(ip_setup(&mux,tx))){state(IP_FAULT,0x2104);return 0;}
    if(command==1){state(IP_MUX_READY,0);return 1;}
    state(IP_CONNECT,0);
    if(!write_packet(ip_tcp(&mux,tx,2,0,0))||!read_packet(&n)){state(IP_FAULT,0x2105);return 0;}
    if(ip_tcp_refused(&mux,packet,n)){state(IP_FAULT,0x2110);return 0;}
    if(!ip_tcp_input(&mux,packet,n,1,&payload,&len)){state(IP_FAULT,0x2105);return 0;}
    consume(n);if(!write_packet(ip_tcp(&mux,tx,16,0,0))){state(IP_FAULT,0x2106);return 0;}
    nonce=GetTickCount()^generation*0x9e3779b9u;
    if(lock()){status->nonce=nonce;ReleaseMutex(mutex);}
    len=command==3?ip_query_type(app):ip_ping(app,nonce);
    if(len>mux.peer_window){state(IP_FAULT,0x2111);return 0;}
    n=ip_tcp(&mux,tx,16,app,len);
    if(!write_packet(n)){state(IP_FAULT,0x2107);return 0;}mux.tx_tcp+=len;
    state(IP_REPLY,0);start=GetTickCount();
    while(!stopped()&&!abandoned&&(DWORD)(GetTickCount()-start)<5000){
        if(!read_packet(&n)||(result=ip_tcp_input(&mux,packet,n,0,&payload,&len))==0){state(IP_FAULT,0x2108);return 0;}
        if(result==1&&len){if(used+len>sizeof(app)){state(IP_FAULT,0x2109);return 0;}ip_copy(app+used,payload,len);used+=len;}
        consume(n);if(!write_packet(ip_tcp(&mux,tx,16,0,0))){state(IP_FAULT,0x210a);return 0;}
        if(command==3&&used>=4){unsigned total=4+ip_be32(app);
            if(ip_be32(app)>IP_LOCKDOWN_MAX||total<4||used>total){state(IP_FAULT,0x2112);return 0;}
            if(used==total){
                static const char message[]="iPhone service confirmed over USB";
                if(!ip_lockdown_type(app+4,total-4)){state(IP_FAULT,0x2113);return 0;}
                if(lock()){status->text_bytes=sizeof(message)-1;ip_copy(status->text,message,sizeof(message));ReleaseMutex(mutex);}
                state(IP_SERVICE_READY,0);return 1;
            }
        }
        if(command!=3&&used>=12){unsigned total=12+ip_be16(app+6);
            if(total>12+IP_TEXT_MAX||used>total){state(IP_FAULT,0x210b);return 0;}
            if(used==total){
                if(!ip_pong(app,used,nonce)){state(IP_FAULT,0x210c);return 0;}
                if(lock()){status->text_bytes=total-12;ip_copy(status->text,app+12,total-12);status->text[total-12]=0;ReleaseMutex(mutex);}
                state(IP_CONFIRMED,0);return 1;
            }
        }
    }
    state(IP_FAULT,0x210d);return 0;
}
/* ---- Screen-capture probe (mode 4) ---- */
static int mirror_lock(void){DWORD r=WaitForSingleObject(mirror_mutex,50);return r==0||r==0x80;}
static void mirror_sync(unsigned s,unsigned err){
    if(!mirror||!mirror_lock())return;
    mirror->state=s;mirror->error=err;mirror->steps=qs.steps;mirror->width=qs.width;mirror->height=qs.height;mirror->codec=qs.codec;
    mirror->profile=qs.profile;mirror->level=qs.level;mirror->pings=qs.pings;mirror->syncs=qs.syncs;mirror->asyns=qs.asyns;
    mirror->feeds=qs.feeds;mirror->eats=qs.eats;mirror->rels=qs.rels;mirror->unknown=qs.unknown;mirror->feed_bytes=qs.feed_bytes;
    mirror->max_feed=qs.max_feed;mirror->end_tick=GetTickCount();mirror->last_usb_error=usb_error;mirror->enable_count=enable_count;
    ReleaseMutex(mirror_mutex);
}
static void mirror_state(unsigned s,unsigned err){mirror_sync(s,err);state(s,err);}
static void mirror_record(unsigned flags,const uint8_t *p,unsigned n){
    unsigned keep,need,at,feed=n>=20&&ip_le32(p+4)==QT_ASYN&&ip_le32(p+16)==QT_FEED,eat=n>=20&&ip_le32(p+4)==QT_ASYN&&ip_le32(p+16)==QT_EAT;
    if(!mirror||!mirror_lock())return;at=mirror->capture_used;
    /* Video frames in full while space remains; control traffic up to 4 KB;
     * audio and host frames as headers only. The last 64 KB stay for control. */
    keep=flags&16?(n<4096?n:4096):flags&1?(n<64?n:64):eat?(n<32?n:32):feed?n:(n<4096?n:4096);
    if(keep>64&&at+16+keep+3>IP_MIRROR_CAPTURE-(feed?65536u:0u)){keep=64;mirror->capture_truncated++;}
    need=16+((keep+3)&~3u);
    if(at+need<=IP_MIRROR_CAPTURE){uint8_t *r=mirror->capture+at;qt_w32(r,flags);qt_w32(r+4,GetTickCount());qt_w32(r+8,n);qt_w32(r+12,keep);
        ip_copy(r+16,p,keep);mirror->capture_used=at+need;mirror->capture_records++;}else mirror->capture_truncated++;
    ReleaseMutex(mirror_mutex);
}
enum {QE_ATTACH=1,QE_SETCFG=2,QE_ENABLE=3,QE_DETACHED=4,QE_NO_DETACH=5,QE_SESSION=6,QE_END=7,QE_GET_MODE=8,QE_SET_MODE=9,QE_TRUST=10,QE_TLS=11,QE_ENABLE_BLOCKED=12,QE_MUX=13,QE_ARCHIVE_ERROR=14,QE_RESYNC=15,QE_QT_SILENT=16};
static void mirror_event(unsigned code,uint32_t a,uint32_t b){uint32_t *r;
    if(!mirror||!mirror_lock())return;
    if(mirror->log_count<IP_MIRROR_LOG){r=mirror->log[mirror->log_count++];r[0]=GetTickCount();r[1]=code|mirror->generation<<16;r[2]=a;r[3]=b;}
    ReleaseMutex(mirror_mutex);
}
static int mirror_open(void){
    if(!mirror_mutex)mirror_mutex=CreateMutexW(0,0,IP_MIRROR_LOCK);
    if(!mirror_mapping)mirror_mapping=CreateFileMappingW((HANDLE)0xffffffffu,0,4,0,sizeof(IPMirror),IP_MIRROR_NAME);
    if(!mirror&&mirror_mapping)mirror=(IPMirror*)MapViewOfFile(mirror_mapping,2,0,0,sizeof(IPMirror));
    if(!mirror_mutex||!mirror||!mirror_lock())return 0;
    /* Keep the attempt log from earlier attachments of this boot. */
    ip_zero(mirror,mirror->magic==IP_MIRROR_MAGIC&&mirror->size==sizeof(IPMirror)?(unsigned)((uint8_t*)&mirror->log_count-(uint8_t*)mirror):(unsigned)(mirror->capture-(uint8_t*)mirror));
    mirror->magic=IP_MIRROR_MAGIC;mirror->size=sizeof(IPMirror);mirror->mux_values=mux_values;
    if(lock()){mirror->generation=status->generation;mirror->config_count=status->config_count;mirror->active_config=status->active_config;ReleaseMutex(mutex);}
    mirror->qt_config=qt_value;mirror->qt_interface=qt_active?qt_number:256;mirror->ep_in=qt_in[2];mirror->ep_out=qt_out[2];
    mirror->enable_count=enable_count;mirror->session=qt_sessions;mirror->start_tick=GetTickCount();ReleaseMutex(mirror_mutex);
    investigation(12,(HANDLE)(uintptr_t)visit_tick,generation,visit_device);
    mirror_event(QE_ATTACH,mirror->config_count|mirror->active_config<<8|qt_value<<16|qt_active<<24,mux_values);return 1;
}
static int control_out(uint8_t type,uint8_t req,uint16_t value,uint16_t index){
    unsigned got=0;HANDLE t;if(abandoned||stopped())return 0;
    request.type=type;request.request=req;request.value=value;request.index=index;request.length=0;
    trace_kind=5;trace_flags=CE_USB_NO_WAIT;trace_requested=0;trace_buffer=0;
    t=USB_FN(&api,14,USBVendor)(device,0,0,CE_USB_NO_WAIT,&request,0,0);
    return finish(t,2000,0,&got);
}
/* 2.0.18: the car's musbhcd.dll AbortTransfer sets RxCSR ClrDataTog, so after
 * every cancelled IN read the host expects DATA0 while the phone keeps its own
 * toggle: the phone's next packet is then ACKed and silently dropped as a
 * duplicate (car run 2.0.16: the first 512 bytes of the 950-byte
 * DevicePublicKey reply vanished). CLEAR_FEATURE(ENDPOINT_HALT) on the IN
 * endpoint resets the phone's toggle to DATA0 too. Keeps the read's error and
 * byte count for the caller. */
static unsigned rx_toggle_resets;
static void rx_toggle_resync(void){
    DWORD e=usb_error,b=last_bytes;unsigned k=trace_kind,f=trace_flags,r=trace_requested;uint8_t *buf=trace_buffer;
    if(abandoned||stopped()||!in_desc[2])return;
    if(control_out(2,1,0,in_desc[2]))rx_toggle_resets++;
    usb_error=e;last_bytes=b;trace_kind=k;trace_flags=f;trace_requested=r;trace_buffer=buf;
}
/* Vendor IN request with a short data stage, into control[]. */
static int control_in(uint8_t req,uint16_t value,uint16_t index,unsigned n,unsigned *got){
    HANDLE t;*got=0;if(abandoned||stopped()||n>16)return 0;ip_zero(control,16);
    request.type=0xc0;request.request=req;request.value=value;request.index=index;request.length=(uint16_t)n;
    trace_kind=6;trace_flags=CE_USB_NO_WAIT|CE_USB_IN;trace_requested=n;trace_buffer=control;
    t=USB_FN(&api,14,USBVendor)(device,0,0,CE_USB_NO_WAIT|CE_USB_IN,&request,control,0);
    return finish(t,2000,n,got);
}
/* libimobiledevice usbmuxd (src/usb.c, 2024) mode protocol: GET_MODE 0x45
 * returns 4 bytes (3:3:3:0 initial, 5:3:3:0 otherwise); SET_MODE 0x52 with
 * wIndex = mode (2 = Valeria screen capture) returns one byte, 0 = accepted. */
static void mirror_get_mode(void){unsigned got=0,ok=control_in(0x45,0,0,4,&got);
    mirror_event(QE_GET_MODE,ok?ip_le32(control):0,ok|got<<8|(usb_error&0xffff)<<16);usb_error=0;}
static void close_pipes(void);
static int dll_sibling(WCHAR *path,LPCWSTR name){
    unsigned i;DWORD n=GetModuleFileNameW(module,path,260);if(!n||n>=230)return 0;
    while(n&&path[n-1]!='\\'&&path[n-1]!='/')n--;
    for(i=0;name[i]&&n+i<259;i++)path[n+i]=name[i];if(name[i])return 0;path[n+i]=0;return 1;
}
static int read_sibling(LPCWSTR name,uint8_t *p,unsigned cap,unsigned *got){
    WCHAR path[260];HANDLE f;DWORD n=0;*got=0;if(!dll_sibling(path,name))return 0;
    f=CreateFileW(path,0x80000000u,1,0,3,0,0);if(f==(HANDLE)0xffffffffu)return 0;
    if(!ReadFile(f,p,cap,&n,0)||n>=cap){CloseHandle(f);return 0;}CloseHandle(f);*got=n;return 1;
}
static void load_identity(void){
    unsigned n=0;have_ids=have_pair=0;host_id[0]=system_buid[0]=0;ip_zero(&pair,sizeof(pair));
    if(read_sibling(W("AzeraIPhone.pair"),pair_raw,sizeof(pair_raw),&n)&&ip_pair_parse(pair_raw,n,&pair)){
        have_pair=have_ids=1;ip_copy(host_id,pair.host_id,37);ip_copy(system_buid,pair.system_buid,37);
    }else if(read_sibling(W("AzeraIPhone.host"),pair_raw,sizeof(pair_raw),&n)&&ip_host_file(pair_raw,n,host_id,system_buid))have_ids=1;
}
static int tcp_put(const uint8_t *p,unsigned n){
    while(n){unsigned chunk=n,room=sizeof(tx)-40,pkt;if(chunk>room)chunk=room;
        pkt=ip_tcp(&mux,tx,16,p,chunk);if(!write_packet(pkt))return 0;mux.tx_tcp+=chunk;p+=chunk;n-=chunk;}
    return 1;
}
/* 2.0.6: a segment ip_tcp_input rejects is saved (first 4 per load) as
 * AzeraIPhone-tcp-reject-N.bin: tick, length, rx_tcp, acked, tx_tcp, version,
 * then the packet. The 2.0.5 car run lost a split QueryType reply this way, and
 * the run record holding it was overwritten by the phone's later re-attaches. */
static int archive_file(LPCWSTR name,const void *data,DWORD size);
static void tcp_reject_dump(unsigned n){static unsigned dumped;uint32_t head[6];static uint8_t out[24+IP_PACKET_MAX];WCHAR name[40];
    LPCWSTR base=W("AzeraIPhone-tcp-reject-");unsigned i=0,k;if(dumped>=4||n>IP_PACKET_MAX)return;dumped++;
    head[0]=GetTickCount();head[1]=n;head[2]=mux.rx_tcp;head[3]=mux.acked;head[4]=mux.tx_tcp;head[5]=mux.version;
    ip_copy(out,head,24);ip_copy(out+24,packet,n);
    while(base[i]){name[i]=base[i];i++;}name[i++]=(WCHAR)('0'+dumped);for(k=0;W(".bin")[k];k++)name[i++]=W(".bin")[k];name[i]=0;
    archive_file(name,out,24+n);}
static int tcp_fill(unsigned need){
    unsigned n,len,empty_acks=0,read_phase=investigate_phase;const uint8_t *payload;int result;DWORD start=GetTickCount();
    while(tcp_have<need&&!stopped()&&!abandoned&&(DWORD)(GetTickCount()-start)<8000){
        read_hint=tls_framed?(mux.version==2?36u:28u):plist_read?(mux.version==2?36u:28u)+need-tcp_have:0;
        {int received=read_packet(&n);unsigned h=mux.version==2?16:8;read_hint=0;if(!received){investigation(26,0,need,packet_used);return 0;}
         if(ip_tcp_refused(&mux,packet,n)){investigation(23,0,n,0x2110);mux_step(tls_active?25:10,1,0x2110);return 0;}
         result=ip_tcp_input(&mux,packet,n,0,&payload,&len);
         investigation(19,(HANDLE)(uintptr_t)(n>=h+20?packet[h+13]:0),len,result);
         if(!result){tcp_reject_dump(n);return 0;}}
        if(!len){consume(n);investigation(20,0,++empty_acks,mux.acked);
            /* ACK-only packets update ack/window state but have no TLS bytes.
             * Do not generate another ACK in response to an empty ACK. */
            if(empty_acks>64){mux_step(tls_active?26:15,1,64);return 0;}continue;}
        empty_acks=0;
        /* 2.0.6: copy the payload before consume(): payload points into packet[], and
         * with a second mux packet already buffered (2.0.5 car run: QueryType's 4-byte
         * length and plist in one USB read) consume() shifts it over this one. */
        if(result==1&&len){if(tcp_have+len>sizeof(tcp_buf))return 0;ip_copy(tcp_buf+tcp_have,payload,len);tcp_have+=len;}
        consume(n);
        investigate_phase=tls_active?24:16;investigation(7,out_pipe,n,0);
        n=ip_tcp(&mux,tx,16,0,0);mirror_record(3,tx,n);
        if(!write_packet(n)){mux_step(tls_active?24:16,1,usb_error);investigation(8,out_pipe,0,usb_error);return 0;}
        investigation(8,out_pipe,1,usb_error);investigate_phase=read_phase;
    }
    return tcp_have>=need;
}
static int tcp_take(uint8_t *p,unsigned n){
    unsigned i;if(!tcp_fill(n))return 0;ip_copy(p,tcp_buf,n);for(i=n;i<tcp_have;i++)tcp_buf[i-n]=tcp_buf[i];tcp_have-=n;return 1;
}
static int tls_bio_read(void *ctx,uint8_t *p,unsigned n){int ok;(void)ctx;investigate_phase=tls_state.stage==4?22:23;
    tls_framed=1;ok=tcp_take(p,n);tls_framed=0;return ok;}
static int tls_bio_write(void *ctx,const uint8_t *p,unsigned n){int ok;(void)ctx;investigate_phase=21;
    investigation(21,out_pipe,n,0);mirror_record(19,p,n);
    ok=tcp_put(p,n);investigation(22,out_pipe,ok,usb_error);return ok;}
static int tls_random(void *ctx,uint8_t *p,unsigned n){DWORD provider=0,error;int ok;(void)ctx;
    SetLastError(0);if(!CryptAcquireContextW(&provider,0,0,1,0xf0000000u))return 0;
    ok=CryptGenRandom(provider,n,p);error=GetLastError();CryptReleaseContext(provider,0);SetLastError(error);return ok;
}
static void tls_trace(void *ctx,unsigned stage,unsigned detail){(void)ctx;
    investigation(17,(HANDLE)(uintptr_t)stage,detail,tls_state.cipher);
    investigation(18,(HANDLE)(uintptr_t)tls_state.record_type,tls_state.record_length,tls_state.alert_level<<8|tls_state.alert_description);
    mux_step(100+stage,(detail>>31)!=0,detail&0x7fffffffu);
}
static int plist_fill(unsigned n){int ok;plist_read=1;ok=tcp_fill(n);plist_read=0;return ok;}
static int lockdown_app(const uint8_t *req,unsigned req_len,unsigned *used){
    DWORD start;unsigned total,i;*used=0;
    investigate_phase=14;
    if(req_len>mux.peer_window||!tcp_put(req,req_len)){mux_step(14,1,usb_error);return 0;}
    investigate_phase=15;
    start=GetTickCount();
    while(!stopped()&&!abandoned&&(DWORD)(GetTickCount()-start)<5000){
        if(!plist_fill(4)){if(investigate_phase!=16)mux_step(15,1,usb_error);return 0;}total=4+ip_be32(tcp_buf);
        if(ip_be32(tcp_buf)>IP_LOCKDOWN_BIG||total<4)return 0;
        investigation(24,(HANDLE)(uintptr_t)total,tcp_have,packet_used);   /* lockdown length read: total, bytes held */
        if(!plist_fill(total)){investigation(25,(HANDLE)(uintptr_t)total,tcp_have,packet_used);if(investigate_phase!=16)mux_step(15,1,usb_error);return 0;}ip_copy(app,tcp_buf,total);*used=total;
        for(i=total;i<tcp_have;i++)tcp_buf[i-total]=tcp_buf[i];tcp_have-=total;return 1;
    }
    return 0;
}
/* Stage and outcome are separate from trust: code 2 alone was ambiguous. */
static void mux_step(unsigned stage,unsigned failed,unsigned detail){
    if(mirror&&mirror_lock()){mirror->reserved[3]=stage|(failed<<16);mirror->reserved[4]=detail;ReleaseMutex(mirror_mutex);}
    if(failed||stage==13)mirror_event(QE_MUX,stage|(failed<<16),detail);
}
static int mirror_mux(void){
    unsigned n,len,stage=1;const uint8_t *payload;int v;usb_error=0;
    mux_step(stage,0,0);if(!in_desc[0]||!out_desc[0])goto fail;
    stage=2;mux_step(stage,0,0);in_pipe=USB_FN(&api,23,USBOpenPipe)(device,in_desc);
    if(!in_pipe){usb_error=GetLastError();goto fail;}
    stage=3;mux_step(stage,0,0);out_pipe=USB_FN(&api,23,USBOpenPipe)(device,out_desc);
    if(!out_pipe){usb_error=GetLastError();goto fail;}
    ip_zero(&mux,sizeof(mux));packet_used=0;tcp_have=0;
    /* 2.0.6: right after a re-attach the phone can complete the first write with
     * 0 bytes (2.0.5 car run, 2 ms after attach): wait and retry a few times. */
    stage=4;mux_step(stage,0,0);
    {int k;for(k=0;!write_packet(ip_hello(tx));k++){if(k>=5||stopped()||abandoned||usb_error)goto fail;Sleep(200);}}
    stage=5;mux_step(stage,0,0);if(!read_packet(&n))goto fail;
    stage=6;mux_step(stage,0,0);if((v=ip_version(packet,n))==0)goto fail;
    consume(n);mux.version=(unsigned)v;mux.target_port=62078;
    if(lock()){status->mux_version=mux.version;ReleaseMutex(mutex);}
    if(mux.version==2){stage=7;mux_step(stage,0,0);if(!write_packet(ip_setup(&mux,tx)))goto fail;}
    stage=8;mux_step(stage,0,0);if(!write_packet(ip_tcp(&mux,tx,2,0,0)))goto fail;
    stage=9;mux_step(stage,0,0);if(!read_packet(&n))goto fail;
    if(ip_tcp_refused(&mux,packet,n)){stage=10;goto fail;}
    stage=11;mux_step(stage,0,0);if(!ip_tcp_input(&mux,packet,n,1,&payload,&len))goto fail;
    consume(n);stage=12;mux_step(stage,0,0);if(!write_packet(ip_tcp(&mux,tx,16,0,0)))goto fail;
    mux_step(13,0,0);return 1;
fail:
    mux_step(stage,1,usb_error);return 0;
}
static void trust_store(unsigned code,unsigned extra){
    unsigned tag=0;trust_code=code;
    if(code==IP_TRUST_INVALID||code==IP_TRUST_ERROR)tag=host_id[0];
    if(mirror&&mirror_lock()){mirror->reserved[0]=code;mirror->reserved[1]=extra;mirror->reserved[2]=(mirror->reserved[2]&0xffff0000u)|have_pair|(have_ids<<8);ReleaseMutex(mirror_mutex);}
    mirror_event(QE_TRUST,code|have_ids<<8|have_pair<<16,extra);(void)tag;
}
/* ---- Phone clock for G Market (1.9.4) ---- */
static HANDLE time_mapping;static unsigned time_done;
static void phone_time_publish(int64_t utc,int64_t tz,unsigned source){IPPhoneTime *t;
    if(utc<1700000000||utc>0xffffffffll||tz<-14*3600||tz>14*3600)return;
    if(!time_mapping)time_mapping=CreateFileMappingW((HANDLE)0xffffffffu,0,4,0,sizeof(IPPhoneTime),IP_TIME_NAME);
    if(!time_mapping||!(t=(IPPhoneTime*)MapViewOfFile(time_mapping,2,0,0,sizeof(IPPhoneTime))))return;
    t->magic=0;t->size=sizeof(IPPhoneTime);t->utc_low=(uint32_t)utc;t->utc_high=0;t->tz_seconds=(int32_t)tz;t->tick=GetTickCount();t->source=source;
    t->sequence++;if(!t->sequence)t->sequence=1;t->magic=IP_TIME_MAGIC;UnmapViewOfFile(t);time_done=1;
    mirror_event(QE_TRUST,0x7100|source,(uint32_t)utc);
}
static int tls_lockdown(IPBio *bio,unsigned len,unsigned *used){unsigned total=0,m,k;uint8_t type;
    if(!ip_tls_send(&tls_state,bio,23,app,len,1))return 0;
    for(k=0;k<8;k++){m=sizeof(app)-total;if(!m||!ip_tls_recv(&tls_state,bio,&type,app+total,&m,1)||type!=23)return 0;total+=m;
        if(total>=4&&ip_be32(app)<=IP_LOCKDOWN_MAX&&total>=4+ip_be32(app)){*used=total;return 1;}}
    return 0;
}
static void phone_time_tls(IPBio *bio){int64_t utc=0,tz=0;unsigned used=0,len;
    len=ip_get_value(app,"TimeIntervalSince1970");if(!tls_lockdown(bio,len,&used)||!ip_lockdown_value(app+4,used-4,&utc))return;
    len=ip_get_value(app,"TimeZoneOffsetFromUTC");if(!tls_lockdown(bio,len,&used)||!ip_lockdown_value(app+4,used-4,&tz))return;
    phone_time_publish(utc,tz,2);
}
/* ---- 2.0.1: car-side pairing (core/pairing.h) ----
 * AzeraIPhone.identity: the car's root/host keys and certificates, made once.
 * AzeraIPhone.pair: written after the phone accepts Pair (pair.h v1 format), so the
 * next plug-in goes straight to StartSession + TLS and the phone does not ask again. */
static uint8_t ident_raw[IP_IDENT_MAX],pair_req[IP_LOCKDOWN_BIG+4],pair_out[IP_PAIR_MAX],device_der[1400];
static int archive_file(LPCWSTR name,const void *data,DWORD size);
static int car_identity(IPIdentity *id){
    unsigned n=0;
    if(read_sibling(W("AzeraIPhone.identity"),ident_raw,sizeof(ident_raw),&n)&&ip_identity_parse(ident_raw,n,id))return 1;
    trust_store(IP_TRUST_KEYGEN,0);
    n=ip_identity_generate(ident_raw,tls_random,0);if(!n||stopped())return 0;
    if(!archive_file(W("AzeraIPhone.identity"),ident_raw,n))return 0;
    return ip_identity_parse(ident_raw,n,id);
}
/* 1 = paired and AzeraIPhone.pair reloaded. Runs on the open, sessionless lockdown connection. */
static int mirror_pair(void){
    IPIdentity id;IPInt mod,exp;unsigned len,used=0,dn,res=0,n;DWORD start;char error[40];
    /* The phone's key first: cheap, and a phone (or test peer) that cannot pair costs no key generation. */
    len=ip_get_value(app,"DevicePublicKey");
    if(!lockdown_app(app,len,&used)||used<4||!ip_device_public_key(app+4,used-4,&mod,&exp)){trust_store(IP_TRUST_NONE,0x100);return 0;}
    if(!car_identity(&id)){trust_store(IP_TRUST_PAIR_FAIL,1);return 0;}
    dn=ip_device_cert(device_der,&id,&mod,&exp);if(!dn){trust_store(IP_TRUST_PAIR_FAIL,2);return 0;}
    len=ip_pair_request(pair_req,&id,device_der,dn);
    start=GetTickCount();
    for(;;){
        if(!lockdown_app(pair_req,len,&used)||used<4){trust_store(IP_TRUST_PAIR_FAIL,3);return 0;}
        res=ip_pair_result(app+4,used-4,error,sizeof(error));
        if(res==IP_PAIR_OK)break;
        if(res!=IP_PAIR_PENDING&&res!=IP_PAIR_LOCKED){trust_store(res==IP_PAIR_DENIED?IP_TRUST_PAIR_DENIED:IP_TRUST_PAIR_FAIL,0x400|(error[0]?(unsigned)(uint8_t)error[0]<<8:0));return 0;}
        trust_store(res==IP_PAIR_PENDING?IP_TRUST_PAIR_WAIT:IP_TRUST_PAIR_LOCKED,(GetTickCount()-start)>>10);
        if((DWORD)(GetTickCount()-start)>90000){trust_store(IP_TRUST_PAIR_FAIL,5);return 0;}   /* G Market retries the capture later */
        {DWORD w=GetTickCount();while(!stopped()&&!abandoned&&(DWORD)(GetTickCount()-w)<1500)Sleep(100);}   /* 100 ms: tests key the SET_MODE detach wait on Sleep(50) */
        if(stopped()||abandoned)return 0;
    }
    n=ip_pair_record(pair_out,&id,device_der,dn);
    if(!archive_file(W("AzeraIPhone.pair"),pair_out,n)){trust_store(IP_TRUST_PAIR_FAIL,6);return 0;}
    load_identity();trust_store(IP_TRUST_PAIRED,have_pair);return have_pair;
}
static void mirror_trust(void){
    unsigned used=0,len;IPLockdownReply r;IPBio bio;int paired_now=0;
    load_identity();
    if(!in_desc[0]){trust_store(IP_TRUST_NO_MUX,0);return;}
    if(!mirror_mux()){trust_store(IP_TRUST_QUERY,1);close_pipes();return;}
    len=ip_query_type(app);if(!lockdown_app(app,len,&used)||used<4||!ip_lockdown_type(app+4,used-4)){trust_store(IP_TRUST_QUERY,2);return;}
    if(!have_pair){if(mirror_pair())paired_now=1;else if(!have_ids||stopped()||abandoned)return;}   /* a lab HostID file still gets its plain StartSession */
    len=ip_start_session(app,host_id,system_buid);if(!len||!lockdown_app(app,len,&used)||used<4||!ip_lockdown_parse(app+4,used-4,&r)){trust_store(IP_TRUST_START,0);return;}
    /* A saved pairing the phone no longer knows (phone reset, "Reset Location & Privacy", other phone): pair again. */
    if(!paired_now&&ip_string_equal(r.error,"InvalidHostID")){trust_store(IP_TRUST_INVALID,0);
        if(!mirror_pair())return;
        len=ip_start_session(app,host_id,system_buid);if(!len||!lockdown_app(app,len,&used)||used<4||!ip_lockdown_parse(app+4,used-4,&r)){trust_store(IP_TRUST_START,0);return;}}
    trust_store(ip_trust_from_session(&r,have_pair),r.ssl|(r.error[0]?(unsigned)r.error[0]<<8:0));
    if(trust_code!=IP_TRUST_NEED_TLS||!have_pair)return;
    ip_zero(&tls_state,sizeof(tls_state));tls_state.pair=pair;tls_state.trace=tls_trace;tls_active=1;
    bio.read=tls_bio_read;bio.write=tls_bio_write;bio.ctx=0;bio.random=tls_random;
    {uint8_t ent[32];int random_ok=tls_random(0,ent,32);if(!random_ok){ip_tls_step(&tls_state,25,GetLastError());ip_tls_fail(&tls_state,8);}
     if(random_ok&&ip_tls_handshake(&tls_state,&bio,ent)){tls_cipher=tls_state.cipher;trust_store(IP_TRUST_TLS_OK,tls_cipher);mirror_event(QE_TLS,tls_cipher,1);if(!time_done)phone_time_tls(&bio);}
     else{trust_store(IP_TRUST_TLS_FAIL,tls_state.cipher);mirror_event(QE_TLS,tls_state.cipher,0);}tls_active=tls_framed=0;}
}
/* Enumerated without the capture configuration: log in over usbmux/lockdown
 * (borrowed HostID, then TLS if the pair file has the PC key), and while that
 * session is open send SET_MODE 2. Do not SET_CONFIGURATION (car run 3 stalled). */
static void mirror_enable(void){
    DWORD start;unsigned ok,got=0;
    /* 2.0.1: the 4-try cap guards a re-enumeration loop within one attempt; it used
     * to last until reboot, so a reopen a minute later failed at once with 0x2122. */
    {static DWORD last_enable;DWORD now=GetTickCount();if(last_enable&&(DWORD)(now-last_enable)>60000)enable_count=0;last_enable=now|1;}
    if(enable_count>=4){mirror_state(IP_FAULT,0x2122);return;}
    enable_count++;mirror_state(IP_QT_ENABLING,0);
    mirror_trust();
    if(abandoned||stopped()){
        mirror_event(QE_ENABLE_BLOCKED,trust_code,usb_error);
        mirror_state(IP_FAULT,0x212b);return;
    }
    start=GetTickCount();ok=control_in(0x52,0,2,1,&got);if(ok)qt_enabled_by_us=1;
    mirror_event(QE_SET_MODE,ok|(got?control[0]:0xffu)<<8|got<<16,(usb_error&0xffff)|(GetTickCount()-start)<<16);
    if(!ok&&abandoned){mirror_state(IP_FAULT,0x2123);return;}
    start=GetTickCount();while(!stopped()&&(DWORD)(GetTickCount()-start)<10000)Sleep(50);
    if(stopped()){mirror_event(QE_DETACHED,GetTickCount()-start,trust_code);mirror_sync(IP_QT_ENABLING,0);}
    else{mirror_event(QE_NO_DETACH,usb_error,trust_code);mirror_state(IP_FAULT,usb_error?0x2123:0x2121);}
}
static int qt_send(const uint8_t *p,unsigned n){
    if(n>sizeof(tx))return 0;ip_copy(tx,p,n);if(!write_packet(n))return 0;
    mirror_record(1,p,n);if(mirror&&mirror_lock()){mirror->tx_frames++;ReleaseMutex(mirror_mutex);}return 1;
}
static int qt_send_all(int k){unsigned i,at;for(i=0,at=0;i<(unsigned)k;at+=qlens[i++])if(!qt_send(qout+at,qlens[i]))return 0;return 1;}
static int stop_requested(void){unsigned c=0;if(lock()){if(status->command==8){c=1;status->command=0;}ReleaseMutex(mutex);}return c;}
/* ---- Live video for G Market (continuous capture only) ----
 * Each phone FEED carries one access unit as AVCC (length-prefixed NALs) in its
 * 'sdat' atom and, when the format changes, an avcC record (SPS/PPS) in 'fdsc'.
 * Records go to the shared ring as Annex-B; SPS/PPS precede every keyframe so
 * the decoder can join or resync at any keyframe. */
static HANDLE video_mapping;static IPVideo *video;
static uint8_t video_params[512];static unsigned video_params_len,video_nal_len=4;
static void video_put(uint32_t at,const uint8_t *p,unsigned n){
    uint32_t pos=at%IP_VIDEO_RING,first=IP_VIDEO_RING-pos;if(first>n)first=n;
    ip_copy(video->ring+pos,p,first);if(n>first)ip_copy(video->ring,p+first,n-first);
}
/* ---- Live audio (continuous capture only): AFMT announces the format; each
 * EAT ("eat!") carries interleaved LPCM in its 'sdat' atom, like FEED video. */
static HANDLE audio_mapping;static IPAudio *audio;static uint32_t audio_rate=48000,audio_channels=2,audio_bits=16;
static void audio_open(void){
    if(!audio_mapping)audio_mapping=CreateFileMappingW((HANDLE)0xffffffffu,0,4,0,sizeof(IPAudio),IP_AUDIO_NAME);
    if(!audio&&audio_mapping)audio=(IPAudio*)MapViewOfFile(audio_mapping,2,0,0,sizeof(IPAudio));
    if(!audio)return;
    audio->state=0;audio->magic=IP_AUDIO_MAGIC;audio->size=sizeof(IPAudio);audio->session++;audio->packets=audio->dropped=0;
    audio->rate=audio_rate;audio->channels=audio_channels;audio->bits=audio_bits;audio->heartbeat=GetTickCount();audio->state=1;
}
static void audio_close(void){if(audio){audio->state=0;audio->heartbeat=GetTickCount();}}
/* AFMT: ... double sample rate, 'lpcm' (stored "mcpl"), flags, bytes/packet,
 * frames/packet, bytes/frame, channels, bits. The double is decoded by hand. */
static void audio_format(const uint8_t *m,unsigned n){unsigned i;
    for(i=28;i+28<=n;i++)if(m[i]=='m'&&m[i+1]=='c'&&m[i+2]=='p'&&m[i+3]=='l'){
        uint32_t lo=ip_le32(m+i-8),hi=ip_le32(m+i-4),e=(hi>>20)&0x7ffu,rate=0,ch=ip_le32(m+i+20),bits=ip_le32(m+i+24);
        if(e>=1023u&&e<1023u+20u){uint32_t mant=(hi&0xfffffu)|0x100000u;unsigned sh=e-1023u; /* rate = 1.mant * 2^sh */
            rate=sh>=20u?mant<<(sh-20u):(mant>>(20u-sh));(void)lo;}
        if(rate>=8000&&rate<=96000&&ch>=1&&ch<=2&&bits==16){audio_rate=rate;audio_channels=ch;audio_bits=bits;
            if(audio){audio->rate=rate;audio->channels=ch;audio->bits=bits;}}
        return;}
}
static void audio_feed(const uint8_t *m,unsigned n){
    unsigned at=28,size;const uint8_t *sdat=0;unsigned len=0,frame;uint32_t w,pos,first;
    if(!audio||n<28)return;
    while(at+8<=n){size=ip_le32(m+at);if(size<8||at+size>n)break;
        if(m[at+4]=='t'&&m[at+5]=='a'&&m[at+6]=='d'&&m[at+7]=='s'){sdat=m+at+8;len=size-8;break;}at+=size;}
    frame=audio_channels*2u;if(!sdat||!len||!frame)return;len-=len%frame;if(!len||len>IP_AUDIO_RING/4){audio->dropped++;return;}
    w=audio->write;pos=w%IP_AUDIO_RING;first=IP_AUDIO_RING-pos;if(first>len)first=len;
    ip_copy(audio->ring+pos,sdat,first);if(len>first)ip_copy(audio->ring,sdat+first,len-first);
    audio->packets++;audio->heartbeat=GetTickCount();audio->write=w+len;
}
static void video_open(void){
    if(!video_mapping)video_mapping=CreateFileMappingW((HANDLE)0xffffffffu,0,4,0,sizeof(IPVideo),IP_VIDEO_NAME);
    if(!video&&video_mapping)video=(IPVideo*)MapViewOfFile(video_mapping,2,0,0,sizeof(IPVideo));
    if(!video)return;
    video->state=0;video->magic=IP_VIDEO_MAGIC;video->size=sizeof(IPVideo);video->session++;
    video->records=video->keys=video->dropped=video->width=video->height=0;video->heartbeat=GetTickCount();
    video->last_key=video->write;video_params_len=0;video_nal_len=4;video->state=1;
    audio_open();
}
static void video_close(void){if(video){video->state=0;video->heartbeat=GetTickCount();}audio_close();}
/* avcC: version 1, profile, compat, level, 0xFC|nal_len-1, 0xE0|nsps, {be16 len, sps}..., npps, {be16 len, pps}... */
static void video_avcc(const uint8_t *p,unsigned n){
    unsigned q=6,i,k,len,out=0,count;if(n<7||p[0]!=1)return;
    for(k=0;k<2;k++){
        if(q>=n)return;count=k?p[q++]:p[5]&31u;
        for(i=0;i<count;i++){
            if(q+2>n)return;len=(unsigned)p[q]<<8|p[q+1];q+=2;
            if(!len||q+len>n||out+4+len>sizeof(video_params))return;
            video_params[out]=video_params[out+1]=video_params[out+2]=0;video_params[out+3]=1;ip_copy(video_params+out+4,p+q,len);out+=4+len;q+=len;
        }
    }
    video_params_len=out;video_nal_len=(p[4]&3u)+1u;
}
static void video_feed(const uint8_t *m,unsigned n){
    unsigned at=28,size,q,len,payload,key=0,i;const uint8_t *sdat=0;unsigned sdat_len=0;uint32_t w,start;uint8_t head[12];
    if(video&&n>=20&&ip_le32(m+4)==QT_SYNC&&ip_le32(m+16)==QT_CVRP){ /* the format also arrives with CVRP */
        for(i=20;i+9<=n;i++)if(m[i]=='v'&&m[i+1]=='t'&&m[i+2]=='a'&&m[i+3]=='d'&&m[i+4]==1){video_avcc(m+i+4,n-i-4);break;}return;}
    if(n>=20&&ip_le32(m+4)==QT_SYNC&&ip_le32(m+16)==QT_AFMT){audio_format(m,n);return;}
    if(n>=28&&ip_le32(m+4)==QT_ASYN&&ip_le32(m+16)==QT_EAT){audio_feed(m,n);return;}
    if(!video||n<28||ip_le32(m+4)!=QT_ASYN||ip_le32(m+16)!=QT_FEED)return;
    while(at+8<=n){size=ip_le32(m+at);if(size<8||at+size>n)break;
        if(m[at+4]=='c'&&m[at+5]=='s'&&m[at+6]=='d'&&m[at+7]=='f'){ /* 'fdsc': find the avcC value ('datv') */
            for(i=at+8;i+9<=at+size;i++)if(m[i]=='v'&&m[i+1]=='t'&&m[i+2]=='a'&&m[i+3]=='d'&&m[i+4]==1){video_avcc(m+i+4,at+size-i-4);break;}}
        else if(m[at+4]=='t'&&m[at+5]=='a'&&m[at+6]=='d'&&m[at+7]=='s'){sdat=m+at+8;sdat_len=size-8;}
        at+=size;}
    if(!sdat||!video_params_len||video_nal_len<1||video_nal_len>4){if(sdat)video->dropped++;return;}
    /* Size the Annex-B payload and look for an IDR slice (NAL type 5). */
    for(q=0,payload=0;q+video_nal_len<=sdat_len;){
        for(len=0,i=0;i<video_nal_len;i++)len=len<<8|sdat[q+i];q+=video_nal_len;
        if(!len||q+len>sdat_len)break;if((sdat[q]&31u)==5)key=1;payload+=4+len;q+=len;}
    if(!payload)return;if(key)payload+=video_params_len;
    if(12+payload+3>IP_VIDEO_RING/2){video->dropped++;return;}
    w=start=video->write;
    head[0]=(uint8_t)payload;head[1]=(uint8_t)(payload>>8);head[2]=(uint8_t)(payload>>16);head[3]=(uint8_t)(payload>>24);
    head[4]=(uint8_t)key;head[5]=head[6]=head[7]=0;head[8]=(uint8_t)video->records;head[9]=(uint8_t)(video->records>>8);head[10]=(uint8_t)(video->records>>16);head[11]=(uint8_t)(video->records>>24);video_put(w,head,12);w+=12;
    if(key){video_put(w,video_params,video_params_len);w+=video_params_len;}
    for(q=0;q+video_nal_len<=sdat_len;){
        static const uint8_t code[4]={0,0,0,1};
        for(len=0,i=0;i<video_nal_len;i++)len=len<<8|sdat[q+i];q+=video_nal_len;
        if(!len||q+len>sdat_len)break;video_put(w,code,4);w+=4;video_put(w,sdat+q,len);w+=len;q+=len;}
    while(w&3u){static const uint8_t zero=0;video_put(w,&zero,1);w++;}
    if(key)video->last_key=start;
    video->width=qs.width;video->height=qs.height;video->records++;if(key)video->keys++;video->heartbeat=GetTickCount();
    video->write=w;   /* publish last: the record is complete */
}
/* 2.0.18: the car's host can lose a USB packet (see read_packet). Instead of
 * ending the session on the first bad frame length, skip to the next plausible
 * frame start (LE32 length, then a ping/sync/asyn magic). The decoder rejoins
 * at the next keyframe (about once a second). Returns 0 when nothing usable is
 * left; too many in one session still ends it (0x2127). */
static unsigned qt_resyncs,qt_dropped,qt_need_retries;
static int qt_resync(unsigned *used,unsigned skip_first){
    unsigned i,n=*used,len,magic;
    for(i=skip_first?1u:0u;i+8<=n;i++){len=ip_le32(qbuf+i);magic=ip_le32(qbuf+i+4);
        if(len>=16&&len<=QT_BUF&&(magic==QT_PING||magic==QT_SYNC||magic==QT_ASYN))break;}
    if(i+8>n)i=n>7?n-7:0;   /* keep a possible partial header */
    if(!i)i=1;   /* always make progress (the caller saw a bad header at 0) */
    {unsigned k;for(k=i;k<n;k++)qbuf[k-i]=qbuf[k];}*used=n-i;
    qt_resyncs++;qt_dropped+=i;
    if(qt_resyncs<=16||!(qt_resyncs%64))mirror_event(QE_RESYNC,qt_resyncs,i|(n<<16));
    return qt_resyncs<=4000;
}
static int mirror_session(unsigned silent_ms){
    const uint8_t *info,*cached,*native;DWORD start,first=0,closing=0,now,need_at=0;unsigned got,len,i,wait,seen_feeds=0,rx_seen=0;int k,ok;
    info=(const uint8_t*)USB_FN(&api,13,USBInfo)(device);
    if(!info||ip_le32(info)<32||!ip_le32(info+28)){mirror_state(IP_FAULT,0x2124);return 0;}
    cached=(const uint8_t*)(uintptr_t)ip_le32(info+28);
    native=(const uint8_t*)USB_FN(&api,7,USBFindInterface)(info,(uint8_t)qt_number,0);
    if(ip_le32(cached)<13||cached[4]!=9||cached[5]!=2||cached[9]!=qt_value||!native||ip_le32(native)<13||native[4]!=9||native[5]!=4||
       native[6]!=qt_number||native[7]||native[8]!=2||native[9]!=255||native[10]!=0x2a||native[11]!=255){mirror_state(IP_FAULT,0x2124);return 0;}
    /* Clear both endpoint halts as the reference host does; failures are only recorded. */
    {unsigned h=(control_out(2,1,0,qt_in[2])?1u:0u)|(control_out(2,1,0,qt_out[2])?2u:0u);
     if(abandoned){mirror_state(IP_FAULT,0x2124);return 0;}if(mirror_lock()){mirror->clear_halt=h;ReleaseMutex(mirror_mutex);}usb_error=0;}
    ip_copy(in_desc,qt_in,7);ip_copy(out_desc,qt_out,7);ip_zero(&mux,sizeof(mux));
    in_pipe=USB_FN(&api,23,USBOpenPipe)(device,in_desc);out_pipe=USB_FN(&api,23,USBOpenPipe)(device,out_desc);
    if(!in_pipe||!out_pipe){mirror_state(IP_FAULT,0x2125);return 0;}
    qt_sessions++;ip_zero(&qs,sizeof(qs));qused=0;qt_resyncs=qt_dropped=qt_need_retries=0;
    /* Alternate the requested display size per session: reference size, then panel size. */
    qs.display_w=qt_continuous?800:qt_sessions&1?1920:800;qs.display_h=qt_continuous?480:qt_sessions&1?1200:480;qt_enabled_by_us=0;
    if(mirror_lock()){mirror->session=qt_sessions;mirror->display_w=qs.display_w;mirror->display_h=qs.display_h;ReleaseMutex(mirror_mutex);}
    if(qt_continuous)video_open();mirror_event(QE_SESSION,qt_value,qs.display_w<<16|qs.display_h);mirror_state(IP_QT_STREAM,0);start=GetTickCount();
    while(!stopped()&&!abandoned){
        now=GetTickCount();
        /* Stream 12 s after the first frame (or give up after 20 s), then
         * stop audio and video and wait briefly for the phone's releases. */
        if(!closing&&(qt_continuous?stop_requested():((first&&(DWORD)(now-first)>=12000)||(!first&&(DWORD)(now-start)>=20000)))){
            closing=now;if(!qt_send_all((int)qt_close(&qs,qout,qlens))){mirror_state(IP_FAULT,0x2128);return 0;}
        }
        if(closing&&((DWORD)(now-closing)>=3000||qs.rels>=2))break;
        /* 2.0.19: car runs 2.0.4 and 2.0.18 read the capture interface only after
         * 13+ s of pairing/TLS on usbmux, and the phone never sent even its PING.
         * Read it first; report silence so the caller can pair and restart. */
        if(silent_ms&&!rx_seen&&!closing&&(DWORD)(now-start)>=silent_ms){video_close();mirror_event(QE_QT_SILENT,now-start,0);return 2;}
        /* 2.0.18: the phone sends one FEED per NEED. A FEED lost on the car's host
         * (a packet that did not fit a pending read is flushed by the cancel) would
         * stall the picture for good, so repeat the NEED when none arrives. */
        if(qs.feeds!=seen_feeds){seen_feeds=qs.feeds;need_at=now;}
        if(qt_continuous&&!closing&&qs.have_need&&qs.feeds&&(DWORD)(now-need_at)>=QT_NEED_RETRY){
            need_at=now;qt_need_retries++;
            if(qt_need_retries<=16||!(qt_need_retries%64))mirror_event(QE_RESYNC,0x10000u|qt_need_retries,qt_resyncs);
            if(!qt_send(qout,qt_asyn(qout,qs.need_clock,QT_NEED))){mirror_state(IP_FAULT,0x2128);return 0;}}
        if(qused>=QT_BUF){mirror_state(IP_FAULT,0x2127);return 0;}
        got=0;
        /* 2.0.18: the car's host (musbhcd.dll) ends a bulk IN only when exactly the
         * requested bytes have arrived; a short packet never ends it, and a packet
         * bigger than the space left hangs it. So read one packet (wMaxPacketSize)
         * at a frame start, then, once the frame's length is known, exactly the
         * rest: whole packets in one request (the path its mass-storage driver
         * uses, at most 16 KB), then the short tail as one exact request. */
        {unsigned m=ip_le16(in_desc+4),need=0;if(!m)m=512;
         if(qused>=8){unsigned flen=ip_le32(qbuf),mg=ip_le32(qbuf+4);
            if(flen>=16&&flen<=QT_BUF&&qused<flen&&(mg==QT_PING||mg==QT_SYNC||mg==QT_ASYN))need=flen-qused;}
         if(need){len=need>=m?need/m*m:need;if(len>QT_CHUNK)len=QT_CHUNK;wait=QT_EXACT_WAIT;}
         else{len=m;wait=QT_START_WAIT;}
         if(len>QT_BUF-qused)len=QT_BUF-qused;}
        trace_kind=4;trace_flags=CE_USB_NO_WAIT|CE_USB_IN|CE_USB_SHORT_OK;trace_requested=len;trace_buffer=qbuf+qused;
        /* The original HCD never completes a short packet into a larger buffer
         * (e.g. the phone's 16-byte PING), so wait briefly, cancel, and keep the
         * bytes already received after a clean cancellation. */
        ok=finish(USB_FN(&api,29,USBBulk)(in_pipe,0,0,trace_flags,len,qbuf+qused,0),wait,len,&got);
        if(!ok&&usb_error==0x2002&&!abandoned&&!stopped()){rx_toggle_resync();usb_error=0;if(!got)continue;if(got>len){mirror_state(IP_FAULT,0x2127);return 0;}ok=1;}
        if(!ok){mirror_state(IP_FAULT,0x2126);return 0;}
        if(!got)continue;
        qused+=got;rx_seen+=got;if(mirror_lock()){mirror->rx_bytes+=got;ReleaseMutex(mirror_mutex);}
        while(qused>=4){
            len=ip_le32(qbuf);
            if(len<16||len>QT_BUF||(ip_le32(qbuf+4)!=QT_PING&&ip_le32(qbuf+4)!=QT_SYNC&&ip_le32(qbuf+4)!=QT_ASYN)){
                if(qused<8)break;   /* the magic is not here yet: wait for more bytes */
                if(!qt_resync(&qused,1)){mirror_state(IP_FAULT,0x2127);return 0;}continue;}
            if(qused<len)break;
            mirror_record(0,qbuf,len);k=qt_handle(&qs,qbuf,len,GetTickCount(),qout,qlens);if(qt_continuous&&k>=0)video_feed(qbuf,len);
            if(k<0){   /* well framed but malformed: skip it while streaming */
                if(!qs.feeds){mirror_state(IP_FAULT,0x2127);return 0;}
                qt_resyncs++;k=0;}
            if(qs.feeds&&mirror_lock()){if(!first){first=GetTickCount();mirror->first_feed_tick=first;}mirror->last_feed_tick=GetTickCount();ReleaseMutex(mirror_mutex);}
            if(!qt_send_all(k)){mirror_state(IP_FAULT,0x2128);return 0;}
            for(i=len;i<qused;i++)qbuf[i-len]=qbuf[i];qused-=len;
        }
        mirror_sync(IP_QT_STREAM,0);
    }
    video_close();
    if(stopped()||abandoned)mirror_sync(IP_FAULT,0x2126);
    else mirror_state(qs.feeds?IP_QT_DONE:IP_FAULT,qs.feeds?0:0x212a);
    mirror_event(QE_END,qs.feeds,qs.steps);
    return 1;
}
/* Pair / log in over the capture configuration's usbmux interface, then free its pipes. */
static int qt_trust_over_mux(void){
    if(in_desc[0]&&out_desc[0]&&!stopped()&&!abandoned){
        mirror_state(IP_QT_ENABLING,0);mirror_trust();
        if(mux.connected&&!abandoned&&!stopped())write_packet(ip_tcp(&mux,tx,4,0,0));   /* RST: end the lockdown connection */
        close_pipes();ip_zero(&mux,sizeof(mux));packet_used=0;tcp_have=0;
        if(stopped()||abandoned){mirror_event(QE_ENABLE_BLOCKED,trust_code,usb_error);mirror_state(IP_FAULT,0x212b);return 0;}
        usb_error=0;}
    return 1;
}
static void mirror_run(void){
    if(!mirror_open()){state(IP_FAULT,0x2129);return;}
    mirror_get_mode();
    if(qt_active&&qt_continuous&&!qt_enabled_by_us){
        /* Stale capture session: switch the phone back to normal mode. */
        unsigned got=0;control_in(0x52,0,0,1,&got);mirror_state(IP_FAULT,0x212c);return;}
    if(qt_active){
        static unsigned qt_first_tries;static DWORD qt_first_at;
        if(qt_continuous){DWORD now=GetTickCount();if(!qt_first_at||(DWORD)(now-qt_first_at)>120000u)qt_first_tries=0;qt_first_at=now|1;}
        if(qt_continuous&&qt_first_tries<2){uint8_t mi[7],mo[7];int r;
            ip_copy(mi,in_desc,7);ip_copy(mo,out_desc,7);qt_first_tries++;
            r=mirror_session(QT_FIRST_SILENT);
            if(r!=2)goto capture_done;
            close_pipes();ip_copy(in_desc,mi,7);ip_copy(out_desc,mo,7);usb_error=0;
            if(stopped()||abandoned){mirror_sync(IP_FAULT,0x2126);return;}
            if(qt_first_tries==1){
                /* Silent: pair / log in over usbmux, then restart capture mode so
                 * the phone's capture service starts fresh with a trusted host. */
                if(!qt_trust_over_mux())return;
                {unsigned got=0;control_in(0x52,0,0,1,&got);}
                mirror_event(QE_QT_SILENT,1,trust_code);mirror_sync(IP_QT_ENABLING,0);return;}
            mirror_event(QE_QT_SILENT,2,trust_code);}
        /* 2.0.4: the phone first enumerates in configuration 1, which has no
         * usbmux interface, so mirror_enable's trust step is skipped there (car
         * runs: "no usbmux"). Capture configuration 5 does carry usbmux, and an
         * untrusted phone sends no video (car run: 20 s, 0 bytes). Pair / log
         * in over it first, then free those pipes for the capture interface. */
        if(!qt_trust_over_mux())return;
        mirror_session(0);
capture_done:
        /* Continuous mode ends on request: return the phone to normal mode. */
        if(qt_continuous&&!stopped()&&!abandoned){unsigned got=0;control_in(0x52,0,0,1,&got);}}
    else if(qt_value)mirror_state(IP_FAULT,0x2120); /* Present, but HCD selected another configuration. */
    else mirror_enable();
}
static void investigation(unsigned kind,HANDLE handle,unsigned result,DWORD error){
    DWORD fields[16];if(!mirror||mirror->generation!=generation)return;
    fields[0]=kind;fields[1]=investigate_phase;fields[2]=(DWORD)(uintptr_t)handle;
    fields[3]=result;fields[4]=error;fields[5]=stopped();fields[6]=(DWORD)(uintptr_t)abandoned;
    fields[7]=abandoned_transfer;fields[8]=(DWORD)(uintptr_t)device;
    fields[9]=(DWORD)(uintptr_t)in_pipe;fields[10]=(DWORD)(uintptr_t)out_pipe;
    fields[11]=packet_used;fields[12]=tcp_have;fields[13]=mux.tx_tcp;fields[14]=mux.rx_tcp;fields[15]=trace_flags;
    mirror_record(4,(const uint8_t*)fields,sizeof(fields));
}
static void close_pipes(void){
    int ok;DWORD error;
    if(abandoned){investigation(10,abandoned,0,usb_error);return;}
    if(in_pipe){SetLastError(0);ok=USB_FN(&api,26,USBClose)(in_pipe);error=GetLastError();investigation(5,in_pipe,ok,error);
        if(ok)in_pipe=0;else{abandoned=in_pipe;abandoned_transfer=0;}}
    if(out_pipe){SetLastError(0);ok=USB_FN(&api,26,USBClose)(out_pipe);error=GetLastError();investigation(5,out_pipe,ok,error);
        if(ok)out_pipe=0;else{if(!abandoned)abandoned=out_pipe;abandoned_transfer=0;}}
}
static int archive_file(LPCWSTR name,const void *data,DWORD size){
    WCHAR path[260];HANDLE f;DWORD got=0;int ok;if(!dll_sibling(path,name))return 0;
    f=CreateFileW(path,0x40000000u,1,0,2,0,0);if(f==(HANDLE)0xffffffffu)return 0;
    ok=WriteFile(f,data,size,&got,0)&&got==size&&FlushFileBuffers(f);CloseHandle(f);return ok;
}
static void archive_name(WCHAR *name,LPCWSTR suffix){
    unsigned n=0,i;LPCWSTR prefix=W("AzeraIPhone-run-");while(prefix[n]){name[n]=prefix[n];n++;}
    for(i=0;i<8;i++)name[n++]=W("0123456789ABCDEF")[(generation>>(28-i*4))&15];
    while(*suffix)name[n++]=*suffix++;name[n]=0;
}
static void archive_attempt(void){
    WCHAR name[80];DWORD r,used,visit[5]={0x31565249u,20,visit_tick,visit_device,generation};int copied=0;
    if(!archive_file(W("AzeraIPhone-current-runs.bin"),visit,sizeof(visit)))mirror_event(QE_ARCHIVE_ERROR,3,GetLastError());
    if(transfers&&transfer_mutex){r=WaitForSingleObject(transfer_mutex,50);if(r==0||r==0x80){
        ip_copy(&archived_trace,transfers,sizeof(archived_trace));copied=1;ReleaseMutex(transfer_mutex);}}
    if(copied){archive_name(name,W("-transfers.bin"));
        if(!archive_file(name,&archived_trace,sizeof(archived_trace)))mirror_event(QE_ARCHIVE_ERROR,1,GetLastError());}
    /* No worker writes the mirror during this save. Include the attempt log
     * even when SET_MODE detached too quickly for a UI timer tick. */
    if(mirror&&mirror->generation==generation){
        used=mirror->capture_used;if(used>IP_MIRROR_CAPTURE)used=IP_MIRROR_CAPTURE;
        used+=(DWORD)(mirror->capture-(uint8_t*)mirror);archive_name(name,W("-mirror.bin"));
        if(!archive_file(name,mirror,used))mirror_event(QE_ARCHIVE_ERROR,2,GetLastError());
    }
}
static int reap_transfer(void){
    int done,closed=0;if(!abandoned||!abandoned_transfer)return !abandoned;
    done=USB_FN(&api,32,USBComplete)(abandoned);investigation(15,abandoned,done,0);
    if(done){closed=close_transfer(abandoned);investigation(16,abandoned,closed,closed?0:GetLastError());
        if(closed){abandoned=0;abandoned_transfer=0;close_pipes();}}
    return !abandoned;
}
#include "app-worker.h"
static DWORD worker(void *unused){
    unsigned command,attempted=0;(void)unused;state(IP_COLLECTING,0);
    if(!collect())state(IP_FAULT,0x2004);else state(IP_DESCRIPTORS,0);
    while(!stopped()&&!abandoned){
        command=0;if(lock()){status->heartbeat=GetTickCount();command=status->command;status->command=0;ReleaseMutex(mutex);}
        if(((command>=1&&command<=5)||command==7)&&!attempted){unsigned ready=0;if(lock()){ready=status->state==IP_DESCRIPTORS||
                (command==7&&status->state==IP_FAULT&&status->error>=0x2100&&status->error<0x2200)||
                (command==7&&status->state==IP_QT_DONE);ReleaseMutex(mutex);}   /* G Market capture retry (phone locked / not trusted yet), or a restart after Stop (2.0.1) */
            if(ready){attempted=1;qt_continuous=command==7;if(command==5)app_run();else if(command==4||command==7)mirror_run();else exchange(command);
                /* RST terminates the one logical connection after the proof. */
                if(mux.connected&&!abandoned&&!stopped())write_packet(ip_tcp(&mux,tx,4,0,0));
                close_pipes();archive_attempt();
                if(command==7&&!abandoned&&!stopped())attempted=0;}   /* allow another capture attempt on this attachment */
        }
        Sleep(50);
    }
    if(abandoned&&abandoned_transfer){DWORD reap_start=GetTickCount();
        while((DWORD)(GetTickCount()-reap_start)<1500){if(reap_transfer())break;Sleep(250);}}
    close_pipes();archive_attempt();if(stopped())state(IP_OFFLINE,0);else state(IP_FAULT,0x2001);
    InterlockedExchange(&running,0);return 0;
}
BOOL PhoneNotify(void *ctx,DWORD code,void *a,void *b,void *c,void *d){
    (void)ctx;(void)a;(void)b;(void)c;(void)d;if(code!=CE_USB_CLOSE_DEVICE)return 0;
    InterlockedExchange(&stopping,1);
    if(pending_wait&&trace_kind==4&&mirror&&mirror_lock()){mirror->reserved[2]=(mirror->reserved[2]&0xffffu)|(1u<<16);ReleaseMutex(mirror_mutex);}
    investigation(9,device,code,0);return 1;
}
BOOL USBDeviceAttach(HANDLE h,const CEUSB *u,const void *iface,LPCWSTR id,BOOL *accept,const USBSettings *settings,DWORD unused){
    const uint8_t *info;WCHAR path[260];DWORD n;HANDLE thread;unsigned indices[]={3,4,7,13,14,17,23,26,29,32,33,35,36},i;
    (void)id;(void)unused;
    if(!accept)return 0;*accept=0;trace_attach(0,settings,u,iface,0);
    if(!settings||settings->bytes<40||settings->vid!=0x05ac||settings->pid<0x1290||settings->pid>0x12af){trace_attach(1,settings,u,iface,0);return 0;}
    if(!u||u->bytes<148){trace_attach(2,settings,u,iface,0);return 0;}
    if(iface){trace_attach(3,settings,u,iface,0);return 0;}
    for(i=0;i<sizeof(indices)/sizeof(indices[0]);i++)if(!u->fn[indices[i]-1]){trace_attach(4,settings,u,iface,indices[i]);return 0;}
    info=(const uint8_t*)USB_FN(u,13,USBInfo)(h);
    if(!info||ip_le32(info)<32||info[4]!=18||info[5]!=1||ip_le16(info+12)!=0x05ac||ip_le16(info+14)!=settings->pid||!info[21]||info[21]>IP_CONFIGS){trace_attach(5,settings,u,iface,0);return 0;}
    /* 2.0.1: after SET_MODE the phone comes back within ~1 s while the previous worker
     * may still be saving its run record. Refusing that attach left the phone without
     * a driver ("Connecting..." forever), so wait up to 3 s for a detached worker to finish. */
    if(InterlockedCompareExchange(&running,1,0)){DWORD wait_start=GetTickCount();int got=0;
        while(stopped()&&!abandoned&&(DWORD)(GetTickCount()-wait_start)<3000){Sleep(20);if(!InterlockedCompareExchange(&running,1,0)){got=1;break;}}
        if(!got){trace_attach(6,settings,u,iface,abandoned!=0);return 0;}}
    /* Serialize cleanup with attach using running. Use the old API table;
     * never reuse a buffer until its transfer completes and closes. A detach
     * can resolve an abort that was still pending at the 500 ms deadline. */
    if(abandoned&&stopped()&&abandoned_transfer){reap_transfer();archive_attempt();}
    if(abandoned){InterlockedExchange(&running,0);trace_attach(6,settings,u,iface,1);return 0;}
    if(!pin){n=GetModuleFileNameW(module,path,260);if(!n||n>=260||!(pin=LoadLibraryW(path)))goto fail;}
    if(!mutex)mutex=CreateMutexW(0,0,IP_LOCK);if(!mutex)goto fail;
    if(!mapping)mapping=CreateFileMappingW((HANDLE)0xffffffffu,0,4,0,sizeof(IPStatus),IP_NAME);if(!mapping)goto fail;
    if(!status)status=(IPStatus*)MapViewOfFile(mapping,2,0,0,sizeof(IPStatus));if(!status||!lock())goto fail;
    ip_zero(status,sizeof(*status));status->magic=IP_MAGIC;status->size=sizeof(*status);status->generation=++generation;
    if(!visit_tick){visit_tick=GetTickCount();visit_device=(DWORD)(uintptr_t)h;}
    status->vid=0x05ac;status->pid=settings->pid;status->interface_number=256;ReleaseMutex(mutex);
    if(!transfer_mutex)transfer_mutex=CreateMutexW(0,0,IP_TRACE_LOCK);
    if(!transfer_mapping)transfer_mapping=CreateFileMappingW((HANDLE)0xffffffffu,0,4,0,sizeof(IPTransferTrace),IP_TRACE_NAME);
    if(!transfers&&transfer_mapping)transfers=(IPTransferTrace*)MapViewOfFile(transfer_mapping,2,0,0,sizeof(IPTransferTrace));
    if(!transfer_mutex||!transfers)goto fail;
    {DWORD r=WaitForSingleObject(transfer_mutex,50);if(r!=0&&r!=0x80)goto fail;ip_zero(transfers,sizeof(*transfers));transfers->magic=IP_TRACE_MAGIC;transfers->size=sizeof(*transfers);ReleaseMutex(transfer_mutex);}
    ip_zero(in_desc,sizeof(in_desc));ip_zero(out_desc,sizeof(out_desc));ip_zero(&api,sizeof(api));ip_copy(&api,u,u->bytes<sizeof(api)?u->bytes:sizeof(api));device=h;usb_error=last_bytes=0;
    ip_zero(&mux,sizeof(mux));packet_used=tcp_have=investigate_phase=plist_read=read_hint=tls_active=tls_framed=0;
    observed_pid=settings->pid;InterlockedExchange(&stopping,0);
    if(!USB_FN(&api,3,USBRegister)(h,PhoneNotify,0))goto fail;
    thread=CreateThread(0,0,worker,0,0,0);
    if(!thread){USB_FN(&api,4,USBRegister)(h,PhoneNotify,0);goto fail;}
    CloseHandle(thread);*accept=1;trace_attach(10,settings,u,iface,0);return 1;
fail:
    trace_attach(7,settings,u,iface,GetLastError());if(status&&mutex)state(IP_FAULT,0x2005);InterlockedExchange(&running,0);return 0;
}
