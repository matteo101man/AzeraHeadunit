/* Emulator-only USBD/controller/device peer. The client DLL and CE kernel are
   real ARM code; controller functions and the remote PPP server are fixtures. */
#include "../ce/ce_abi.h"
#include "usb-stream.h"
#ifdef NET_WIFI_PEER
#include "wifi-usb-peer.h"
#endif
static AUStream usb_device;
static H usb_guard,usb_module;
static USBNotify usb_notify;
static DWORD(*usb_driver_state)(void);
static U32 usb_result[16]={0x55505a41,1},usb_raw_size,usb_prefix;
static int usb_framed;
static CEUSB usb_api;
static uint8_t usb_info[32];
typedef struct {unsigned used,size,error;} USBFixtureTransfer;
static USBFixtureTransfer usb_transfers[8];
static void usb_peer_feed(const uint8_t*,unsigned);
static void usb_peer_reset(void);
static int usb_peer_emit(const uint8_t*p,unsigned n){usb_result[11]+=n;return au_output(&usb_device,p,n);}
static BOOL usb_register(H d,USBNotify callback,void*arg){(void)d;(void)arg;usb_notify=callback;return 1;}
static BOOL usb_unregister(H d,USBNotify callback,void*arg){(void)d;(void)callback;(void)arg;return 1;}
static const void*usb_get_info(H d){(void)d;return usb_info;}
static H usb_vendor(H d,void*a,void*b,DWORD flags,const USBRequest*r,void*data,DWORD phys){unsigned i,n;uint8_t chunk[AU_PAYLOAD];int ok=0;USBFixtureTransfer*t;
 (void)d;(void)a;(void)b;(void)flags;(void)phys;
 if(WaitForSingleObject(usb_guard,1000)!=0)return 0;
 for(i=0;i<8;i++)if(!usb_transfers[i].used)break;
 if(i==8){ReleaseMutex(usb_guard);return 0;}t=&usb_transfers[i];t->used=1;t->size=r->length;t->error=1;
 if(!r->index&&!r->value){
#ifdef NET_WIFI_PEER
  if((ok=usb_wifi_request(r,data))){}
  else
#endif
  if(r->type==0xc0&&r->request==AB_INFO&&r->length==16){ab_zero(data,16);ab_copy(data,"AZBR",4);((uint8_t*)data)[4]=1;((uint8_t*)data)[5]=20;ab_w32((uint8_t*)data+8,1);ok=1;}
  else if(r->type==0xc0&&r->request==AU_STATUS&&r->length==32){au_status(&usb_device,data);usb_result[6]++;ok=1;}
  else if(r->type==0x40&&r->request==AU_COMMAND&&r->length==20&&au_valid_command(data,20)){
   const uint8_t*p=data;usb_result[7]++;
   if(p[5]==AU_START){unsigned previous=usb_device.session;ok=au_begin(&usb_device,ab_u32(p+8));if(ok){if(!previous)usb_peer_reset();usb_device.state=AU_LISTENING;}}
   else if(p[5]==AU_STOP){ok=usb_device.session==ab_u32(p+8);if(ok)au_clear(&usb_device);}
   else ok=au_ack(&usb_device,p,20);
  }else if(r->type==0x40&&r->request==AU_PUT&&r->length==256){
   ok=au_put(&usb_device,data,256);usb_result[8]++;
   while((n=au_input(&usb_device,chunk)))usb_peer_feed(chunk,n);
  }else if(r->type==0xc0&&r->request==AU_PEEK&&r->length==256){ok=au_peek(&usb_device,data);usb_result[9]++;}
 }
 if(ok)t->error=0;ReleaseMutex(usb_guard);return t;
}
static BOOL usb_complete(H t){return t&&((USBFixtureTransfer*)t)->used;}
static BOOL usb_status(H h,DWORD*n,DWORD*error){USBFixtureTransfer*t=h;if(!t||!t->used)return 0;*n=t->size;*error=t->error;return 1;}
static BOOL usb_abort(H t,DWORD flags){(void)flags;return usb_complete(t);}
static BOOL usb_close(H h){USBFixtureTransfer*t=h;if(WaitForSingleObject(usb_guard,1000)!=0)return 0;if(t)t->used=0;ReleaseMutex(usb_guard);return t!=0;}
static int usb_peer_start(void){USBSettings settings={40,AB_VID,AB_PID,AB_RELEASE,255,65,1,0xffffffffu,0xffffffffu,0xffffffffu};BOOL accepted=0;U32 start;
 typedef BOOL(*Attach)(H,const CEUSB*,const void*,LPCWSTR,BOOL*,const USBSettings*,DWORD);Attach attach;
 usb_guard=CreateMutexW(0,0,L("Azera.PPP.TestDevice"));if(!usb_guard)return 0;
 usb_module=LoadLibraryW(L("\\DiskB\\AzeraBridgeNet.dll"));if(!usb_module){usb_result[15]=GetLastError();return 0;}
 attach=(Attach)GetProcAddressW(usb_module,L("USBDeviceAttach"));usb_driver_state=(DWORD(*)(void))GetProcAddressW(usb_module,L("AzeraNetworkState"));
 if(!attach||!usb_driver_state)return 0;
 ab_zero(&usb_api,sizeof(usb_api));usb_api.bytes=sizeof(usb_api);
 usb_api.fn[2]=usb_register;usb_api.fn[3]=usb_unregister;usb_api.fn[12]=usb_get_info;usb_api.fn[13]=usb_vendor;
 usb_api.fn[31]=usb_complete;usb_api.fn[32]=usb_status;usb_api.fn[34]=usb_abort;usb_api.fn[35]=usb_close;
 ab_zero(usb_info,sizeof(usb_info));ab_w32(usb_info,sizeof(usb_info));usb_info[4]=18;usb_info[5]=1;usb_info[8]=255;
 ab_w16(usb_info+12,AB_VID);ab_w16(usb_info+14,AB_PID);ab_w16(usb_info+16,AB_RELEASE);
 usb_result[2]=attach((H)99,&usb_api,0,L("Azera network fixture"),&accepted,&settings,0);usb_result[3]=accepted;
 if(!usb_result[2]||!accepted)return 0;start=GetTickCount();
 while(GetTickCount()-start<2000){if(WaitForSingleObject(mutex,50)==0){usb_result[4]=mail->online;ReleaseMutex(mutex);if(usb_result[4])break;}Sleep(10);}
 usb_result[13]=usb_driver_state();return usb_result[4]!=0;
}
static void usb_peer_stop(void){H file;U32 start=GetTickCount();if(usb_notify)usb_notify(0,CE_USB_CLOSE_DEVICE,0,0,0,0);
 if(usb_driver_state){while(GetTickCount()-start<3000&&usb_driver_state())Sleep(10);usb_result[14]=usb_driver_state();usb_result[5]=usb_result[14]==0;}
 file=CreateFileW(L("\\DiskB\\usb-peer.bin"),0x40000000u,0,0,2,0x80,0);if(file!=(H)0xffffffffu){write(file,usb_result,sizeof(usb_result));FlushFileBuffers(file);CloseHandle(file);}
}
