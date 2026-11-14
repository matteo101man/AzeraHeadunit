/* Private original-HCD USB attach observer. No real phone or media protocol. */
#include <stdint.h>
#include "ce-io.c"
#include "ce-cache.c"
#include "ntb.c"
#include "ncm.c"
#include "ce-ncm.c"
#include "ncm-discovery.c"
#include "ce-ncm-discovery.c"
#include "ncm-link.c"
#include "ce-ncm-mac.c"
#include "ce-net-ncm.c"
#include "iap-link.c"
#include "ce-iap.c"
#include "csm.c"
#include "csm-control.c"
#include "csm-iap.c"
typedef uint32_t U32;typedef uint16_t W;typedef void*H;
#define L(s) ((const W*)L##s)
typedef struct{U32 bytes;void*fn[42];} APIS;
typedef struct{U32 bytes,vid,pid,release,dc,ds,dp,ic,is,ip;} SETTINGS;
extern U32 GetFileAttributesW(const W*);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern int DeleteFileW(const W*);
extern int MoveFileW(const W*,const W*);
extern U32 GetTickCount(void);
extern H LoadLibraryW(const W*);
extern U32 GetModuleFileNameW(H,W*,U32);
extern H CreateThread(void*,U32,U32(*)(void*),void*,U32,U32*);
static U32 records[32]={0x41545a41u,1};
static H module,self_pin,first_device;static CP_CE_IO io;static APIS first_api;static uint8_t interface_numbers[31];static U32 interface_count,notifications;
static H bulk_device;static CP_CE_BULK_PAIR bulk_pair;static U32 bulk_report[24]={0x42555a41u,1};static uint8_t bulk_tx[8192],bulk_rx[32768];
static CP_CE_NCM_STATE ncm_state;static U32 ncm_report[16]={0x4e435a41u,1};static uint8_t ncm_tx[32768];
static CP_CE_NCM_DISCOVERY ncm_discovery;static U32 discovery_report[16]={0x44435a41u,1};
static CP_CE_IO notify_io;static CP_CE_NCM_MAC reported_mac;static CP_NCM_LINK link_state;static U32 link_report[32]={0x4c4e5a41u,1};static uint8_t notify_bytes[1024];
static CP_CE_NET_NCM net_bridge;static U32 net_report[16]={0x49505a41u,1};
static U32 le32(const uint8_t*p){return p[0]|(U32)p[1]<<8|(U32)p[2]<<16|(U32)p[3]<<24;}
static U32 le16(const uint8_t*p){return p[0]|(U32)p[1]<<8;}
static void save(const W*path,const U32*values,U32 bytes){H f;U32 n,i,copy[32];for(i=0;i<bytes/4;i++)copy[i]=values[i];
 f=CreateFileW(path,0x40000000u,0,0,2,0x80,0);if(f==(H)(uintptr_t)0xffffffffu)return;WriteFile(f,copy,bytes,&n,0);FlushFileBuffers(f);CloseHandle(f);}
#include "iap_usb_worker.c"
#include "csm_usb_worker.c"
#if CP_RECEIVER_LAB
#include "receiver_usb_worker.c"
#endif
int DllEntry(H instance,U32 reason,void*reserved){(void)reserved;if(reason==1)module=instance;return 1;}
static int notify(void*context,U32 code,void*a,void*b,void*c,void*d){U32 value[3]={0x44455a41u,code,0};(void)context;(void)a;(void)b;(void)c;(void)d;
 value[2]=++notifications;
 if(code!=1)return 0;save(L("\\DiskB\\detach-info.bin"),value,sizeof value);return 1;}
static U32 expose_worker(void*unused){U32 reply=0xffffffffu,r,i;int(*disable)(H,int,uint8_t);(void)unused;
 /* Allow USBDeviceAttach to return so USBD can mark owned interfaces active. */
 Sleep(100);
 r=cp_ceio_bind(&io,first_device,(const CP_CE_FUNCS*)&first_api,1);
 if(!r)r=cp_ceio_expose_carplay(&io,1000,&reply);records[23]=r==0;records[24]=reply==0;
 records[25]=cp_ceio_close(&io)==0;save(L("\\DiskB\\expose-info.bin"),records,sizeof records);
 if(!records[23]||!records[24]||!records[25])return 0;
 disable=(int(*)(H,int,uint8_t))first_api.fn[38];if(!disable)return 0;
 /* Whole-device owner: retire IO first, then mark every default interface.
  * Original USBD only resets after all active interfaces are disabled. */
 for(i=0;i<interface_count;i++){records[26]++;if(disable(first_device,1,interface_numbers[i])){records[29]=1;break;}}
 save(L("\\DiskB\\reset-info.bin"),records,sizeof records);return 0;
}
static U32 bulk_worker(void*unused){static const U32 lengths[]={1,31,32,63,64,511,512,513,1024,1300,1514,4096};U32 i,j,n=0,r=CPIO_INVALID,exact;(void)unused;Sleep(100);
 exact=GetFileAttributesW(L("\\DiskB\\BULK-EXACT.marker"))!=0xffffffffu;bulk_report[23]=exact;
 bulk_report[2]=cp_ceio_bind(&io,bulk_device,(const CP_CE_FUNCS*)&first_api,1);if(bulk_report[2])goto done;
 bulk_report[4]=cp_ceio_open(&io,bulk_pair.in,bulk_pair.out);if(bulk_report[4])goto done;
 for(i=0;i<sizeof lengths/sizeof lengths[0];i++){
  bulk_report[6]=lengths[i];for(j=0;j<lengths[i];j++)bulk_tx[j]=(uint8_t)(j+i*17);for(j=0;j<sizeof bulk_rx;j++)bulk_rx[j]=0xa5;
  r=cp_ceio_write(&io,bulk_tx,lengths[i],1000);bulk_report[7]=r;if(r)goto done;
  r=cp_ceio_read(&io,bulk_rx,exact?lengths[i]:sizeof bulk_rx,1000,&n);bulk_report[8]=r;bulk_report[9]=n;if(r||n!=lengths[i])goto done;
  for(j=0;j<n;j++)if(bulk_rx[j]!=bulk_tx[j])goto done;for(j=n;j<sizeof bulk_rx;j++)if(bulk_rx[j]!=0xa5)goto done;
  /* An exact-length request finishes before the peer's terminating ZLP.
   * Drain and verify that distinct packet before submitting another vector. */
  if(exact&&lengths[i]%512==0){r=cp_ceio_read(&io,bulk_rx,512,1000,&n);if(r||n)goto done;bulk_report[20]++;}
  bulk_report[5]++;save(L("\\DiskB\\bulk-progress.bin"),bulk_report,sizeof bulk_report);
 }
 for(j=0;j<sizeof bulk_rx;j++)bulk_rx[j]=0xa5;
 bulk_report[17]=cp_ceio_read(&io,bulk_rx,sizeof bulk_rx,20,&n);bulk_report[18]=n==0;
 for(j=0;j<sizeof bulk_rx;j++)if(bulk_rx[j]!=0xa5)bulk_report[18]=0;
 if(bulk_report[17]!=CPIO_TIMEOUT||!bulk_report[18])goto done;
 for(j=0;j<17;j++)bulk_tx[j]=(uint8_t)(j+91);
 r=cp_ceio_write(&io,bulk_tx,17,1000);if(!r)r=cp_ceio_read(&io,bulk_rx,exact?17:sizeof bulk_rx,1000,&n);
 bulk_report[22]=!r&&n==17;for(j=0;j<17;j++)if(bulk_rx[j]!=bulk_tx[j])bulk_report[22]=0;
done:
 bulk_report[10]=io.error;bulk_report[11]=io.last_bytes;bulk_report[12]=cp_ceio_close(&io);bulk_report[19]=io.pending!=0;
 bulk_report[16]=1;save(L("\\DiskB\\bulk-info.bin"),bulk_report,sizeof bulk_report);return 0;
}
static void network_run(U32 notify_max){U32 r,n,start=GetTickCount();int online;
 net_report[2]=cp_ce_net_ncm_open(&net_bridge,&io,&ncm_state.parameters,reported_mac.mac,1,1);
 save(L("\\DiskB\\ncm-ip-ready.bin"),net_report,sizeof net_report);if(net_report[2])return;
 while(GetFileAttributesW(L("\\DiskB\\NCM-IP-STOP.marker"))==0xffffffffu&&GetTickCount()-start<60000){
  r=cp_ceio_interrupt_read(&notify_io,notify_bytes,notify_max,10,&n);
  if(r!=CPIO_TIMEOUT){if(r){net_report[3]=r;break;}r=cp_ncm_link_feed(&link_state,1,notify_bytes,n,GetTickCount());if(r!=CP_LINK_OK&&r!=CP_LINK_PARTIAL){net_report[3]=r+100;break;}}
  cp_ncm_link_tick(&link_state,1,GetTickCount());online=link_state.link_known&&link_state.connected;
  r=cp_ce_net_ncm_link(&net_bridge,online);if(r!=CP_NET_OK&&r!=CP_NET_WAIT){net_report[3]=r+200;break;}
  r=cp_ce_net_ncm_step(&net_bridge,10,1000);if(r!=CP_NET_OK&&r!=CP_NET_WAIT){net_report[3]=r+300;break;}
 }
 net_report[4]=net_bridge.tx_frames;net_report[5]=net_bridge.rx_frames;net_report[6]=net_bridge.timeouts;net_report[7]=net_bridge.last_io;
 cp_ce_net_ncm_close(&net_bridge);net_report[8]=1;
}
static int peer_link_down(void){H file;U32 got=0,command[3]={0x43505541u,3,6};int ok;
 /* Private synthetic peer control only. This is not a USB vendor request. */
 file=CreateFileW(L("\\DiskB\\usb-link.tmp"),0x40000000u,0,0,2,0x80,0);if(file==(H)(uintptr_t)0xffffffffu)return 0;
 ok=WriteFile(file,command,sizeof command,&got,0)&&got==sizeof command&&FlushFileBuffers(file);CloseHandle(file);if(!ok)return 0;
 DeleteFileW(L("\\DiskB\\usb-control.bin"));return MoveFileW(L("\\DiskB\\usb-link.tmp"),L("\\DiskB\\usb-control.bin"));
}
static U32 ncm_worker(void*unused){static const U32 lengths[]={14,31,32,63,64,482,484,511,512,1024,1300,1514};CP_CE_NCM_PLAN plan;CP_CE_NCM_ID id;CP_NCM_FUNCTION*f=&ncm_discovery.function;CP_NTB_VIEW view;U32 i,j,n=0,written=0,r,notify_max=0;(void)unused;Sleep(100);
 bulk_report[21]=1;bulk_report[2]=cp_ceio_bind(&io,bulk_device,(const CP_CE_FUNCS*)&first_api,1);if(bulk_report[2])goto done;
 id=(CP_CE_NCM_ID){records[3],records[4],records[5],records[10],CP_NCM_ANY,CP_NCM_ANY};
 discovery_report[2]=cp_ce_ncm_discover(&io,&id,&ncm_discovery,1000);bulk_report[3]=discovery_report[2];if(bulk_report[3])goto done;
 plan=(CP_CE_NCM_PLAN){f->control,f->data,f->alt,f->capabilities,f->frame_max};bulk_pair=ncm_discovery.bulk;bulk_report[14]=20;
 discovery_report[3]=ncm_discovery.configuration_index;discovery_report[4]=ncm_discovery.configuration_value;discovery_report[5]=ncm_discovery.control_requests;
 discovery_report[6]=ncm_discovery.native_cache_checked;discovery_report[7]=f->control;discovery_report[8]=f->data;discovery_report[9]=f->alt;
 discovery_report[10]=f->capabilities;discovery_report[11]=f->frame_max;discovery_report[12]=f->mac_string;discovery_report[13]=f->notify[2];discovery_report[14]=f->in[2];discovery_report[15]=f->out[2];
 link_report[2]=cp_ce_ncm_read_mac(&io,f,&reported_mac,1000);if(link_report[2])goto done;
 link_report[3]=reported_mac.language;link_report[4]=reported_mac.requests;for(j=0;j<6;j++)link_report[5+j]=reported_mac.mac[j];link_report[27]=reported_mac.direct;
 ncm_report[2]=cp_ce_ncm_configure(&io,&plan,&ncm_state,1000);ncm_report[3]=ncm_state.stage;ncm_report[4]=ncm_state.io_result;ncm_report[5]=ncm_state.ready;
 if(ncm_report[2])goto done;
 ncm_report[6]=ncm_state.parameters.rx_max;ncm_report[7]=ncm_state.parameters.tx_max;ncm_report[8]=ncm_state.parameters.frame_max;
 ncm_report[9]=plan.control;ncm_report[10]=plan.data;ncm_report[11]=plan.alt;ncm_report[12]=bulk_pair.in[2];ncm_report[13]=bulk_pair.out[2];
 bulk_report[13]=ncm_state.stage;bulk_report[15]=ncm_state.ready;
 link_report[11]=cp_ceio_bind(&notify_io,bulk_device,(const CP_CE_FUNCS*)&first_api,1);if(link_report[11])goto done;
 link_report[12]=cp_ceio_open_interrupt(&notify_io,f->notify);if(link_report[12])goto done;
 notify_max=le16(f->notify+4)&0x7ff;if(!notify_max||notify_max>sizeof notify_bytes)goto done;
 if(cp_ncm_link_reset(&link_state,f->control,1))goto done;
 for(i=0;i<8&&link_state.events<2;i++){
  r=cp_ceio_interrupt_read(&notify_io,notify_bytes,notify_max,1000,&n);link_report[25]++;if(r)goto done;
  r=cp_ncm_link_feed(&link_state,1,notify_bytes,n,GetTickCount());if(r==CP_LINK_PARTIAL)link_report[24]++;else if(r!=CP_LINK_OK)goto done;
 }
 link_report[13]=link_state.link_known&&link_state.connected;link_report[14]=link_state.speed_known;link_report[15]=link_state.down_bps;link_report[16]=link_state.up_bps;
 if(!link_report[13]||!link_report[14])goto done;
 for(j=0;j<sizeof notify_bytes;j++)notify_bytes[j]=0xa5;
 link_report[19]=cp_ceio_interrupt_read(&notify_io,notify_bytes,notify_max,20,&n);link_report[25]++;link_report[20]=n==0;
 for(j=0;j<sizeof notify_bytes;j++)if(notify_bytes[j]!=0xa5)link_report[20]=0;
 if(link_report[19]!=CPIO_TIMEOUT||!link_report[20])goto done;
 r=cp_ncm_link_tick(&link_state,1,GetTickCount());link_report[26]=!r&&link_state.link_known&&link_state.connected&&link_state.speed_known;if(!link_report[26])goto done;
 bulk_report[4]=cp_ceio_open(&io,bulk_pair.in,bulk_pair.out);if(bulk_report[4])goto done;
 if(GetFileAttributesW(L("\\DiskB\\NCM-IP.marker"))!=0xffffffffu){network_run(notify_max);goto done;}
 for(i=0;i<sizeof lengths/sizeof lengths[0];i++){
  bulk_report[6]=lengths[i];for(j=0;j<lengths[i];j++)bulk_tx[j]=(uint8_t)(j+i*17);for(j=0;j<sizeof bulk_rx;j++)bulk_rx[j]=0xa5;
  r=cp_ncm_build(&ncm_state.parameters,bulk_tx,lengths[i],i,ncm_tx,sizeof ncm_tx,&written);if(r)goto done;
  bulk_report[7]=cp_ceio_write(&io,ncm_tx,written,1000);if(bulk_report[7])goto done;
  bulk_report[8]=cp_ceio_read(&io,bulk_rx,ncm_state.parameters.rx_max,1000,&n);bulk_report[9]=n;if(bulk_report[8])goto done;
  r=cp_ncm_parse(&ncm_state.parameters,bulk_rx,n,&view);if(r||view.count!=1||view.sequence!=i||view.length[0]!=lengths[i]||n!=written)goto done;
  for(j=0;j<n;j++)if(bulk_rx[j]!=ncm_tx[j])goto done;
  for(j=0;j<lengths[i];j++)if(bulk_rx[view.offset[0]+j]!=bulk_tx[j])goto done;
  for(j=n;j<sizeof bulk_rx;j++)if(bulk_rx[j]!=0xa5)goto done;
  ncm_report[14]=view.count;ncm_report[15]=view.sequence;bulk_report[5]++;
 }
 for(j=0;j<sizeof bulk_rx;j++)bulk_rx[j]=0xa5;
 bulk_report[17]=cp_ceio_read(&io,bulk_rx,ncm_state.parameters.rx_max,20,&n);bulk_report[18]=n==0;
 for(j=0;j<sizeof bulk_rx;j++)if(bulk_rx[j]!=0xa5)bulk_report[18]=0;
 if(bulk_report[17]!=CPIO_TIMEOUT||!bulk_report[18])goto done;
 for(j=0;j<17;j++)bulk_tx[j]=(uint8_t)(j+91);
 r=cp_ncm_build(&ncm_state.parameters,bulk_tx,17,12,ncm_tx,sizeof ncm_tx,&written);
 if(!r)r=cp_ceio_write(&io,ncm_tx,written,1000);if(!r)r=cp_ceio_read(&io,bulk_rx,ncm_state.parameters.rx_max,1000,&n);
 if(!r)r=cp_ncm_parse(&ncm_state.parameters,bulk_rx,n,&view);bulk_report[22]=!r&&view.count==1&&view.length[0]==17&&view.sequence==12;
 if(bulk_report[22])for(j=0;j<17;j++)if(bulk_rx[view.offset[0]+j]!=bulk_tx[j])bulk_report[22]=0;
 if(!bulk_report[22]||!peer_link_down())goto done;
 r=cp_ceio_interrupt_read(&notify_io,notify_bytes,notify_max,1000,&n);link_report[25]++;if(r)goto done;
 r=cp_ncm_link_feed(&link_state,1,notify_bytes,n,GetTickCount());link_report[17]=!r&&link_state.link_known&&!link_state.connected&&!link_state.speed_known&&!link_state.down_bps&&!link_state.up_bps;
done:
 link_report[18]=link_state.errors;link_report[21]=cp_ceio_close(&notify_io);link_report[22]=notify_io.pending!=0;link_report[23]=link_state.events;
 bulk_report[10]=io.error;bulk_report[11]=io.last_bytes;bulk_report[12]=cp_ceio_close(&io);bulk_report[19]=io.pending!=0;
 if(GetFileAttributesW(L("\\DiskB\\NCM-IP.marker"))!=0xffffffffu){net_report[9]=bulk_report[12];net_report[10]=link_report[21];net_report[11]=bulk_report[19]||link_report[22];net_report[12]=link_state.events;save(L("\\DiskB\\ncm-ip-done.bin"),net_report,sizeof net_report);}
 save(L("\\DiskB\\link-info.bin"),link_report,sizeof link_report);save(L("\\DiskB\\discovery-info.bin"),discovery_report,sizeof discovery_report);save(L("\\DiskB\\ncm-info.bin"),ncm_report,sizeof ncm_report);bulk_report[16]=1;save(L("\\DiskB\\bulk-info.bin"),bulk_report,sizeof bulk_report);return 0;
}
int USBDeviceAttach(H device,const APIS*api,const void*iface,const W*id,int*accept,const SETTINGS*settings,U32 unused){
 const uint8_t*info,*config,*native,*interfaces;const void*(*getinfo)(H);const void*(*find)(const void*,uint8_t,uint8_t);int(*reg)(H,void*,void*);U32 i,count;H worker;W path[260];CP_CE_MATCH match={0x05ac,0x12af,0x7ffe,6,1,0,255,254,2,0x85,4};
 (void)id;(void)unused;if(!accept)return 0;*accept=0;
 if(GetFileAttributesW(L("\\DiskB\\AZERA-HCD-EMULATOR-ONLY.marker"))==0xffffffffu)return 0;
 records[2]++;records[20]=records[21]=0;records[3]=settings?settings->vid:0;records[4]=settings?settings->pid:0;records[5]=settings?settings->release:0;records[6]=api?api->bytes:0;records[7]=iface!=0;
 if(!settings||settings->bytes<40||settings->vid!=0x05ac||settings->pid!=0x12af||settings->release!=0x7ffe||iface||!api||api->bytes<56||!api->fn[12]||!api->fn[6]||!api->fn[2])goto fail;
 getinfo=(const void*(*)(H))api->fn[12];find=(const void*(*)(const void*,uint8_t,uint8_t))api->fn[6];reg=(int(*)(H,void*,void*))api->fn[2];
 info=(const uint8_t*)getinfo(device);if(!info||le32(info)<32||info[4]!=18||info[5]!=1||le16(info+12)!=0x05ac||le16(info+14)!=0x12af)goto fail;
 records[8]=info[21];records[9]=le16(info+16);config=(const uint8_t*)(uintptr_t)le32(info+28);
 if(!config||le32(config)<32||config[4]!=9||config[5]!=2)goto fail;
 records[10]=config[9];records[11]=config[8];records[12]=le32(config+20);
 native=(const uint8_t*)find(info,1,0);
 if(native&&le32(native)>=28&&native[4]==9&&native[5]==4){records[13]=native[6];records[14]=native[7];records[15]=native[8];records[16]=native[9];records[17]=native[10];records[18]=native[11];records[19]=le32(native+20);}
 records[20]=reg(device,(void*)notify,0)!=0;
 if(!records[20])goto fail;
 if(records[2]==1&&records[10]!=6&&GetFileAttributesW(L("\\DiskB\\EXPOSE-RESET.marker"))!=0xffffffffu){
  records[27]=records[10];if(api->bytes<160)goto fail;count=GetModuleFileNameW(module,path,260);if(!count||count>=260)goto fail;
  if(!self_pin)self_pin=LoadLibraryW(path);if(!self_pin)goto fail;
  first_device=device;for(i=0;i<sizeof first_api;i++)((uint8_t*)&first_api)[i]=i<api->bytes?((const uint8_t*)api)[i]:0;
  count=le32(config+20);interfaces=(const uint8_t*)(uintptr_t)le32(config+24);if(count>64||!interfaces)goto fail;interface_count=0;
  for(i=0;i<count;i++){const uint8_t*p=interfaces+i*28;if(le32(p)<28||p[4]!=9||p[5]!=4)goto fail;if(!p[7]){if(interface_count>=31)goto fail;interface_numbers[interface_count++]=p[6];}}
  worker=CreateThread(0,0,expose_worker,0,0,0);records[28]=worker!=0;if(worker)CloseHandle(worker);
 }
 if(records[10]==6&&GetFileAttributesW(L("\\DiskB\\BULK-LOOPBACK.marker"))!=0xffffffffu){
  int ncm_case=GetFileAttributesW(L("\\DiskB\\NCM-LOOPBACK.marker"))!=0xffffffffu;
  if(!ncm_case){
  bulk_report[3]=cp_ce_cache_bulk(info,&match,&bulk_pair);
  if(native&&le32(native+20))bulk_report[14]=le32((const uint8_t*)(uintptr_t)le32(native+20));
  if(bulk_report[3]){bulk_report[16]=1;save(L("\\DiskB\\bulk-info.bin"),bulk_report,sizeof bulk_report);goto fail;}
  }
  count=GetModuleFileNameW(module,path,260);if(!count||count>=260)goto fail;if(!self_pin)self_pin=LoadLibraryW(path);if(!self_pin)goto fail;
  bulk_device=device;for(i=0;i<sizeof first_api;i++)((uint8_t*)&first_api)[i]=i<api->bytes?((const uint8_t*)api)[i]:0;
#if CP_RECEIVER_LAB
  if(GetFileAttributesW(L("\\DiskB\\RECEIVER-LINK.marker"))!=0xffffffffu)worker=CreateThread(0,0,receiver_usb_worker,0,0,0);
  else
#endif
  worker=CreateThread(0,0,GetFileAttributesW(L("\\DiskB\\CSM-LINK.marker"))!=0xffffffffu?csm_usb_worker:GetFileAttributesW(L("\\DiskB\\IAP-LINK.marker"))!=0xffffffffu?iap_usb_worker:ncm_case?ncm_worker:bulk_worker,0,0,0);records[28]=worker!=0;if(worker)CloseHandle(worker);
 }
 *accept=1;records[21]=1;save(L("\\DiskB\\attach-info.bin"),records,sizeof records);return 1;
fail:
 if(records[20]&&api&&api->fn[3]){int(*unreg)(H,void*,void*)=(int(*)(H,void*,void*))api->fn[3];unreg(device,(void*)notify,0);records[20]=0;}
 save(L("\\DiskB\\attach-info.bin"),records,sizeof records);return 0;
}
