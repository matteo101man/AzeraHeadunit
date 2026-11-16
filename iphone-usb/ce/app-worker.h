/* Included by driver.c: all USB transfers use its single retained worker and
 * original cancellation/abandoned-transfer lifetime. No desktop USB ABI. */
#include "app-screen.h"
#include "../../phone-bridge/ce/ios-stream.c"
#include "../../pc-access/channel.c"
#include "../../carplay-ce/mirror-rgb565.c"
static IOS_STREAM app_stream;static CP_MIRROR_RGB565 app_decoder;
static uint8_t app_input[32768],app_pixels[768000],app_usb[32768];
static uint32_t app_usb_at,app_usb_bytes,app_lease,app_crypto;
static HANDLE app_map_handle,app_map_lock;static IPAppScreen*app_map;
static void app_publish(uint32_t phase,uint32_t error){uint32_t r,i;
 if(!app_map||!app_map_lock)return;r=WaitForSingleObject(app_map_lock,50);if(r!=0&&r!=0x80)return;
 if(r==0x80)phase=IP_APP_ERROR;
 app_map->magic=IP_APP_SCREEN_MAGIC;app_map->size=sizeof(*app_map);app_map->generation=generation;app_map->state=phase;app_map->error=error;app_map->heartbeat=GetTickCount();app_map->revision++;
 app_map->width=app_map->height=app_map->bytes=0;
 if(phase==IP_APP_STREAMING&&app_decoder.ready){app_map->width=app_decoder.width;app_map->height=app_decoder.height;app_map->bytes=app_decoder.used;for(i=0;i<app_decoder.used;i++)app_map->pixels[i]=app_pixels[i];}
 else for(i=0;i<sizeof app_map->pixels;i++)app_map->pixels[i]=0;
 ReleaseMutex(app_map_lock);
}
static int app_read(void*ctx,uint8_t*out,uint32_t n,uint32_t*got){unsigned count=0,take;HANDLE transfer;(void)ctx;*got=0;
 if(stopped()||abandoned)return 0;
 if(app_usb_at==app_usb_bytes){
  app_usb_at=app_usb_bytes=0;trace_kind=4;trace_flags=CE_USB_NO_WAIT|CE_USB_IN|CE_USB_SHORT_OK;trace_requested=sizeof(app_usb);trace_buffer=app_usb;
  transfer=issue_bulk(in_pipe,trace_flags,sizeof app_usb,app_usb);
  if(!finish(transfer,5000,sizeof app_usb,&count)||!count)return 0;app_usb_bytes=count;
 }
 take=app_usb_bytes-app_usb_at;if(take>n)take=n;ip_copy(out,app_usb+app_usb_at,take);app_usb_at+=take;*got=take;return 1;
}
static int app_write(void*ctx,const uint8_t*p,uint32_t n,uint32_t*got){(void)ctx;*got=0;if(n>sizeof(tx)||stopped()||abandoned)return 0;ip_copy(tx,p,n);if(!write_packet(n))return 0;*got=n;return 1;}
static int app_random(void*ctx,uint8_t*p,uint32_t n){(void)ctx;return app_crypto&&CryptGenRandom(app_crypto,n,p);}
static uint32_t app_clock(void*ctx){(void)ctx;return GetTickCount();}
static int app_pair(uint8_t key[32]){WCHAR path[260];HANDLE file;DWORD n=0,i;uint8_t profile[41];int ok=0;
 n=GetModuleFileNameW(module,path,230);if(!n||n>=230)return 0;while(n&&path[n-1]!='\\')n--;if(!n)return 0;
 {LPCWSTR name=W("AzeraMirror.pair");for(i=0;name[i];i++)path[n+i]=name[i];path[n+i]=0;}
 file=CreateFileW(path,0x80000000u,1,0,3,0,0);if(file==(HANDLE)0xffffffffu)return 0;
 if(ReadFile(file,profile,sizeof profile,&n,0)&&n==40){ok=1;for(i=0;i<8;i++)if(profile[i]!=(uint8_t)"AZMR0001"[i])ok=0;if(ok)ip_copy(key,profile+8,32);}
 /* Retain a failed close rather than lose the only handle. */
 while(!CloseHandle(file))Sleep(20);cp_crypto_wipe(profile,sizeof profile);return ok;
}
static void app_run(void){uint8_t key[32];uint32_t n,error=0,command;IOS_STREAM_IO io={0,app_read,app_write,app_random,app_clock,&app_lease};
 if(!app_map_lock)app_map_lock=CreateMutexW(0,0,(LPCWSTR)IP_APP_SCREEN_LOCK);
 if(!app_map_handle)app_map_handle=CreateFileMappingW((HANDLE)0xffffffffu,0,4,0,sizeof(IPAppScreen),(LPCWSTR)IP_APP_SCREEN_MAP);
 if(!app_map&&app_map_handle)app_map=MapViewOfFile(app_map_handle,2,0,0,sizeof(IPAppScreen));
 if(!app_map_lock||!app_map){state(IP_FAULT,0x2201);return;}app_publish(IP_APP_CONNECTING,0);
 if(!app_pair(key)){error=0x2202;goto done;}
 if(!in_desc[0]||!out_desc[0]||!CryptAcquireContextW(&app_crypto,0,0,1,0xf0000000u)){error=0x2203;goto done;}
 in_pipe=USB_FN(&api,23,USBOpenPipe)(device,in_desc);out_pipe=USB_FN(&api,23,USBOpenPipe)(device,out_desc);
 if(!in_pipe||!out_pipe){error=0x2204;goto done;}app_usb_at=app_usb_bytes=0;if(++app_lease==0)++app_lease;
 if(ios_stream_begin(&app_stream,&io,app_lease,key,32414)||cp_mirror_rgb565_begin(&app_decoder,app_lease,app_pixels,sizeof app_pixels)){error=0x2205;goto done;}
 cp_crypto_wipe(key,sizeof key);
 while(!stopped()&&!abandoned){
  command=0;if(lock()){command=status->command;status->command=0;status->heartbeat=GetTickCount();ReleaseMutex(mutex);}
  if(command==6){ios_stream_write_record(&app_stream,0,0);break;}
  if(ios_stream_read_record(&app_stream,app_input,&n)){error=0x2206;break;}
  if(!n)continue;
  if(cp_mirror_rgb565_feed(&app_decoder,app_lease,app_input,n,GetTickCount())){error=0x2207;break;}
  if(app_decoder.ready){app_publish(IP_APP_STREAMING,0);if(cp_mirror_rgb565_consume(&app_decoder,app_lease,GetTickCount())){error=0x2208;break;}}
 }
done:
 app_lease++;ios_stream_stop(&app_stream);cp_mirror_rgb565_stop(&app_decoder);cp_crypto_wipe(key,sizeof key);cp_crypto_wipe(app_input,sizeof app_input);
 /* OS may still own app_usb/tx after an unclosed transfer. Never erase them. */
 if(!abandoned){cp_crypto_wipe(app_usb,sizeof app_usb);app_usb_at=app_usb_bytes=0;}
 while(app_crypto){if(CryptReleaseContext(app_crypto,0))app_crypto=0;else Sleep(20);}
 app_publish(error?IP_APP_ERROR:IP_APP_IDLE,error);state(error?IP_FAULT:IP_DESCRIPTORS,error);
}
