/* Private full receiver/owner integration. No actual credential or phone. */
#include "ce-io.c"
#include "ce-cache.c"
#include "ce-usbd-detach.c"
#include "ce-owner.c"
#include "iap-link.c"
#include "ce-iap.c"
#include "csm.c"
#include "csm-control.c"
#include "csm-iap.c"
#include "session-wire.c"
#include "session-control.c"
#include "session-route.c"
#include "session-listener.c"
#include "mfi-client.c"
#include "mfi-ip6.c"
#include "mfi-control.c"
#include "receiver-control.c"
#include "ntb.c"
#include "ncm.c"
#include "ncm-discovery.c"
#include "ce-ncm-discovery.c"
#include "ce-ncm.c"
#include "ncm-link.c"
#include "ce-ncm-mac.c"
#include "ce-net-ncm.c"
#include "ce-ip6-net.c"
#include "rtsp.c"
#include "bplist.c"
#include "receiver-info.c"
#include "tlv8.c"
#include "pair-verify.c"
#include "pair-setup.c"
#include "control-cipher.c"
#include "control-channel.c"
#include "control-channel-ip6.c"
typedef uint32_t U32;typedef uint16_t W;typedef void*H;
#define L(s) ((const W*)L##s)
/* @NETWORK_HELPERS@ */
typedef struct{U32 bytes,vid,pid,release,dc,ds,dp,ic,is,ip;} SETTINGS;
static CP_CE_OWNER owner;static CP_CE_IO usb_io;static CP_CE_FUNCS native_api;static H module,broker_pin;
static CP_IAP_LINK link;static CP_IAP_CONFIG config;static CP_CE_IAP usb;
static CP_CONTROL control;static CP_CSM_IAP csm;static CP_MFI_CLIENT client;static CP_MFI_IP6 tcp;static CP_MFI_TRANSPORT ops;static CP_MFI_CONTROL provider;static CP_RECEIVER_CONTROL receiver;
static CP_CSM_IDENTITY identity={"Azera Headunit","AzeraCE","Community","LAB-ONLY-0001","0.1","EMULATED","en",1,1,0};
static U32 epoch,generation=1,exchange_ready,ready_written,details[32],closed[32];static uint8_t other_data[CP_IAP_DATA];
static CP_SESSION_CONTROL projected;static CP_SESSION_LISTENER endpoint_owner;
static CP_SESSION_LISTENER_CONFIG endpoint_config={0,1,7000,&generation,"AZERA-LAB-ONLY","","0.1-lab"};
static U32 projection_received,projection_written,projection_done,rtsp_started;static CP_CHANNEL_IP6 rtsp;
static CP_RECEIVER_INFO info_profile={"Azera Headunit","AzeraCE","Community","AZERA-LAB-ONLY","0.1-lab",0,0};static CP_PAIR_IDENTITY pair_identity;static uint8_t controller_key[32];
/* Lab fixture entropy/authorized-controller lookup, not production credentials. */
static U32 fixture_pair_random(void*u,uint8_t*out,U32 n){U32 i;(void)u;if(n!=32)return 1;for(i=0;i<n;i++)out[i]=(uint8_t)(71+i+epoch*7);return 0;}
static U32 fixture_pair_lookup(void*u,const uint8_t*id,U32 n,uint8_t*out){U32 i;(void)u;if(n!=5)return 1;for(i=0;i<5;i++)if(id[i]!=(uint8_t)"phone"[i])return 1;for(i=0;i<32;i++)out[i]=controller_key[i];return 0;}
static int secure_retired(void){const uint8_t*p=(const uint8_t*)&rtsp.protocol,*a=(const uint8_t*)&rtsp.protocol.next_token,*b=(const uint8_t*)&rtsp.protocol.pair.next_token,*c=(const uint8_t*)&rtsp.protocol.cipher.next_token,*d=(const uint8_t*)&rtsp.protocol.setup.next_token;U32 i;if(rtsp.active||rtsp.owned||rtsp.lease)return 0;
 for(i=0;i<sizeof rtsp.protocol;i++)if(!((p+i>=a&&p+i<a+4)||(p+i>=b&&p+i<b+4)||(p+i>=c&&p+i<c+4)||(p+i>=d&&p+i<d+4))&&p[i])return 0;for(i=0;i<sizeof rtsp.rx;i++)if(rtsp.rx[i])return 0;return 1;}
static CP_CE_IO ncm_io,notify_io;static CP_CE_NCM_DISCOVERY discovery;static CP_CE_NCM_STATE negotiated;static CP_CE_NCM_MAC reported_mac;
static CP_CE_NET_NCM ncm;static CP_CE_IP6_NET ipv6;static CP_NCM_LINK ncm_link;
static H network_mapping,network_mutex,network_event;static CP_NET_SHARED*network_shared;
static U32 network_stats[32];static uint8_t notifications[16];
static int pump(void){U32 r,n=0;U32 now=GetTickCount();
 if(cp_ce_owner_stopped(&owner))return 0;
 r=cp_ceio_interrupt_read(&notify_io,notifications,sizeof notifications,1,&n);
 if(r!=CPIO_OK&&r!=CPIO_TIMEOUT)return 0;
 if(!r&&n){r=cp_ncm_link_feed(&ncm_link,epoch,notifications,n,now);if(r!=CP_LINK_OK&&r!=CP_LINK_PARTIAL)return 0;}
 if(cp_ncm_link_tick(&ncm_link,epoch,now)||cp_ce_net_ncm_link(&ncm,ncm_link.link_known&&ncm_link.connected))return 0;
 r=cp_ce_net_ncm_step(&ncm,1,1000);if(r!=CP_NET_OK&&r!=CP_NET_WAIT)return 0;
 r=cp_ce_ip6_net_step(&ipv6,GetTickCount());tx=ipv6.tx_frames;rx=ipv6.rx_frames;Sleep(2);return (r==CP_IP6_OK||r==CP_IP6_WAIT)&&!random_failed;
}
static int network_begin(void){U32 r;
 network_mapping=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(CP_NET_SHARED),CPN_MAP);if(!network_mapping||GetLastError()==183)return 0;
 network_shared=MapViewOfFile(network_mapping,2,0,0,sizeof(CP_NET_SHARED));network_mutex=CreateMutexW(0,0,CPN_LOCK);network_event=CreateEventW(0,0,0,CPN_EVENT);if(!network_shared||!network_mutex||!network_event)return 0;
 cpn_zero(network_shared,sizeof *network_shared);network_shared->magic=CPN_MAGIC;network_shared->size=sizeof *network_shared;network_shared->version=1;network_shared->epoch=epoch;
 if(cp_ce_net_ncm_open(&ncm,&ncm_io,&negotiated.parameters,reported_mac.mac,epoch,0)||cp_ncm_link_reset(&ncm_link,discovery.function.control,epoch))return 0;
 r=cp_ce_ip6_net_bind(&ipv6,network_shared,network_mutex,epoch,random_number);return !r&&pump()&&ipv6.active&&preferred();
}
static void network_end(void){cp_ce_ip6_net_stop(&ipv6);cp_ce_net_ncm_close(&ncm);
 if(network_shared){UnmapViewOfFile(network_shared);network_shared=0;}if(network_mapping){CloseHandle(network_mapping);network_mapping=0;}if(network_mutex){CloseHandle(network_mutex);network_mutex=0;}if(network_event){CloseHandle(network_event);network_event=0;}
}
static void fixture_zero(void*p,U32 n){uint8_t*b=p;while(n--)*b++=0;}
static void name(W*out,const W*prefix,U32 n){while(*prefix)*out++=*prefix++;*out++=(W)('0'+n);*out++='.';*out++='b';*out++='i';*out++='n';*out=0;}
static void save_cycle(const W*prefix,const U32*data){W path[80];name(path,prefix,epoch);write(path,data,128);}
static U32 network(void*unused,U32 now){U32 r,state;CP_CHANNEL_CONFIG cfg={&info_profile,&pair_identity,fixture_pair_random,fixture_pair_lookup,0};int32_t error;(void)unused;(void)now;if(!pump())return CP_CSM_DEAD;if(!endpoint_owner.active)return 0;r=cp_session_listener_step(&endpoint_owner);if(r)return r;
 state=cp_ip6_tcp_state(1,&error);if((state==CP_TCP_CONNECTED||state==CP_TCP_EOF)&&!rtsp_started){if(cp_channel_ip6_begin(&rtsp,epoch,1,&generation,&cfg))return CP_CSM_INVALID;rtsp_started=1;}
 if(rtsp_started&&!projection_done){r=cp_channel_ip6_step(&rtsp,GetTickCount());if(r==CP_CHANNEL_CLOSED)projection_done=1;else if(r!=CP_CHANNEL_OK&&r!=CP_CHANNEL_WAIT)return CP_CSM_DEAD;
  projection_received=rtsp.received;projection_written=rtsp.sent;
 }return 0;}
static H bulk(H pipe,void*callback,void*context,U32 flags,U32 count,void*buffer,U32 physical){H transfer;
 transfer=((H(*)(H,void*,void*,U32,U32,void*,U32))native_api.fn[28])(pipe,callback,context,flags,count,buffer,physical);
 if(exchange_ready&&!ready_written&&(flags&0x80)&&transfer&&!((int(*)(H))native_api.fn[31])(transfer)){
  details[0]=0x52575a41;details[1]=1;details[2]=epoch;details[3]=1;details[4]=provider.completed;details[5]=control.identification==CP_CTRL_ID_ACCEPTED;details[6]=control.auth==CP_CTRL_AUTH_OK;details[7]=control.unknown_messages;details[10]=csm.control_messages;details[11]=csm.sent_messages;details[12]=csm.sent_bytes;details[13]=csm.sent_fragments;details[14]=link.retransmissions;details[15]=link.duplicates;details[16]=link.bad_frames;details[17]=client.sent_bytes;details[18]=client.received_bytes;details[19]=receiver.steps;details[20]=receiver.active;details[21]=usb_io.pending==0;details[22]=owner.pin!=0;
  ready_written=1;save_cycle(L("\\DiskB\\receiver-ready-"),details);
  network_stats[0]=0x4e535a41;network_stats[1]=1;network_stats[2]=epoch;network_stats[3]=discovery.control_requests;network_stats[4]=discovery.native_cache_checked;network_stats[5]=negotiated.ready;network_stats[6]=discovery.function.in[2];network_stats[7]=discovery.function.out[2];network_stats[8]=discovery.function.notify[2];network_stats[9]=owner.count;network_stats[10]=ncm.tx_frames;network_stats[11]=ncm.rx_frames;network_stats[12]=ipv6.tx_frames;network_stats[13]=ipv6.rx_frames;network_stats[14]=ipv6.generation;network_stats[15]=reported_mac.mac[0]==2&&reported_mac.mac[5]==0xe0;network_stats[16]=ncm.error;network_stats[17]=ipv6.error;network_stats[18]=ncm_link.events;save_cycle(L("\\DiskB\\composite-network-"),network_stats);
  network_stats[19]=rtsp.requests;network_stats[20]=rtsp.responses;network_stats[21]=rtsp.error==CP_CHANNEL_CLOSED;network_stats[22]=secure_retired();network_stats[23]=rtsp.upgrades;network_stats[24]=projection_done;network_stats[25]=!rtsp.protocol.cipher.active;save_cycle(L("\\DiskB\\composite-network-"),network_stats);
 }
 return transfer;
}
static U32 run(CP_CE_OWNER*owned,void*unused){U32 r=0,i,n=0,pending=0,start,read_timeout=10;uint8_t session=0;int32_t tcp_error;(void)unused;Sleep(100);
 /* Prior owner must have joined and stopped every protocol/backend before
  * these retired, non-IO contexts may be reset for a fresh epoch. */
 fixture_zero(&link,sizeof link);fixture_zero(&usb,sizeof usb);fixture_zero(&control,sizeof control);fixture_zero(&csm,sizeof csm);fixture_zero(&client,sizeof client);fixture_zero(&tcp,sizeof tcp);fixture_zero(&provider,sizeof provider);fixture_zero(&receiver,sizeof receiver);fixture_zero(details,sizeof details);fixture_zero(closed,sizeof closed);random_failed=0;exchange_ready=ready_written=0;
 fixture_zero(&projected,sizeof projected);fixture_zero(&endpoint_owner,sizeof endpoint_owner);projection_received=projection_written=projection_done=0;
 cp_channel_ip6_stop(&rtsp);rtsp_started=0;fixture_zero(&pair_identity,sizeof pair_identity);pair_identity.id_bytes=12;for(i=0;i<12;i++)pair_identity.id[i]=(uint8_t)"AZERA-CIPHER"[i];for(i=0;i<32;i++)pair_identity.seed[i]=(uint8_t)(i+1);
 {H f=CreateFileW(L("\\DiskB\\channel-controller-key.bin"),0x80000000u,1,0,3,0,0);U32 got=0;int ok=f!=(H)0xffffffffu&&ReadFile(f,controller_key,32,&got,0)&&got==32;if(f!=(H)0xffffffffu)CloseHandle(f);if(!ok){closed[24]=19;goto finish;}}
 fixture_zero(&ncm,sizeof ncm);fixture_zero(&ipv6,sizeof ipv6);fixture_zero(network_stats,sizeof network_stats);
 if(!network_begin()){closed[24]=1;goto finish;}
 if(cp_mfi_ip6_transport(&tcp,0,peer,45333,&generation,&ops)||cp_mfi_bind(&client,&ops,epoch)){closed[24]=2;goto finish;}
 cp_iap_defaults(&config);if(cp_iap_init(&link,&config,epoch)||cp_ce_iap_start(&usb,&usb_io,&link,epoch,0,GetTickCount())){closed[24]=3;goto finish;}
 start=GetTickCount();while(link.state!=CP_IAP_NORMAL&&!cp_ce_owner_stopped(owned)&&GetTickCount()-start<10000){r=cp_ce_iap_step(&usb,GetTickCount(),10,1000);if(r!=CP_IAPIO_OK&&r!=CP_IAPIO_WAIT){closed[24]=100+r;goto finish;}}
 if(link.state!=CP_IAP_NORMAL||cp_control_init(&control,&identity,epoch)||cp_csm_iap_start(&csm,&link,&control,epoch)||cp_session_listener_open(&endpoint_owner,&csm,&projected,epoch,&endpoint_config)||cp_mfi_control_start(&provider,&control,&client,epoch)||cp_receiver_control_start(&receiver,&usb,&csm,&provider,0,network,epoch)){closed[24]=4;goto finish;}
 start=GetTickCount();while(!cp_ce_owner_stopped(owned)&&GetTickCount()-start<60000){
  r=cp_receiver_control_step(&receiver,GetTickCount(),read_timeout,1000);
  if(r!=CP_CSM_OK&&r!=CP_CSM_WAIT){if(!cp_ce_owner_stopped(owned))closed[24]=500+r;break;}
  if(!pending){r=cp_csm_iap_other(&csm,&session,other_data,sizeof other_data,&n);if(!r){
    if(details[8]==0){if(session!=11||n!=66||other_data[0]!=0x12||other_data[1]!=0x34){closed[24]=10;break;}for(i=0;i<64;i++)if(other_data[i+2]!=(uint8_t)(i^0x37))closed[24]=11;}
    else if(details[8]==1){if(session!=12||n)closed[24]=12;}
    else if(details[8]==2){if(session!=12||n!=1024)closed[24]=13;for(i=0;i<n;i++)if(other_data[i]!=(uint8_t)(i^0xa7))closed[24]=14;}
    else closed[24]=15;if(closed[24])break;pending=1;
   }else if(r!=CP_CSM_WAIT){closed[24]=16;break;}}
  if(pending){r=cp_iap_send(&link,epoch,session,other_data,n,GetTickCount());if(!r){pending=0;details[8]++;details[9]+=n;}else if(r!=CP_IAP_WAIT){closed[24]=17;break;}}
  if(control.identification==CP_CTRL_ID_ACCEPTED&&control.auth==CP_CTRL_AUTH_OK&&control.unknown_messages==1&&provider.completed==2&&details[8]==3&&!link.tx_count&&!csm.tx_token&&!pending&&projected.sent&&projection_done){W path[80];name(path,L("\\DiskB\\projection-client-done-"),epoch);if(GetFileAttributesW(path)!=0xffffffffu){details[23]=projected.sent;details[24]=endpoint_owner.opened;details[25]=projection_done;details[26]=projection_received;details[27]=projection_written;details[28]=1;details[29]=csm.route==&endpoint_owner.route;details[30]=cp_ip6_tcp_state(1,&tcp_error)==CP_TCP_LISTENING;details[31]=endpoint_owner.generation;exchange_ready=1;read_timeout=30000;}}
 }
 if(!cp_ce_owner_stopped(owned)&&!closed[24])closed[24]=18;
finish:
 closed[0]=0x43575a41;closed[1]=1;closed[2]=epoch;closed[3]=usb.last_io;closed[4]=ready_written;closed[5]=provider.completed;closed[6]=cp_ce_owner_stopped(owned);
 cp_receiver_control_stop(&receiver);cp_mfi_control_stop(&provider);cp_mfi_stop(&client);cp_csm_iap_stop(&csm);cp_control_stop(&control);cp_ce_iap_stop(&usb);
 cp_channel_ip6_stop(&rtsp);closed[30]=!rtsp.active&&!rtsp.owned&&!rtsp.lease;closed[31]=secure_retired();cp_crypto_wipe(&pair_identity,sizeof pair_identity);cp_crypto_wipe(controller_key,sizeof controller_key);
 cp_session_listener_stop(&endpoint_owner);closed[22]=!projected.active&&!projected.control&&!projected.output.bytes;closed[23]=!endpoint_owner.active&&!endpoint_owner.opened&&!endpoint_owner.bridge&&!endpoint_owner.session;closed[25]=cp_ip6_tcp_state(1,&tcp_error)==CP_TCP_UNUSED;
 closed[7]=!receiver.active&&!receiver.usb&&!receiver.csm&&!receiver.provider&&!receiver.pump;
 closed[8]=!provider.active&&!provider.control&&!provider.client&&!provider.job.kind;
 closed[9]=!client.bound&&!client.transport.context&&!client.token;for(i=0;i<sizeof client.response;i++)if(client.response[i])closed[9]=0;
 closed[10]=!csm.active&&!csm.control&&!csm.link&&!control.active&&!control.job.kind&&!control.output_token&&!csm.tx_token&&!csm.have_message&&!csm.have_input;
 closed[11]=!usb.active&&!usb.io&&!usb.link;closed[12]=cp_ip6_tcp_state(0,&tcp_error)==CP_TCP_UNUSED;
 network_end();closed[26]=!ipv6.active&&!ipv6.shared&&!ipv6.mutex&&!ipv6.random;closed[27]=!ncm.opened&&!ncm.shared&&!ncm.mapping&&!ncm.mutex&&!ncm.event;generation++;closed[13]=1;save_cycle(L("\\DiskB\\receiver-worker-"),closed);return closed[3];
}
static void done(CP_CE_OWNER*c,void*unused){(void)unused;
 closed[14]=c->state==CP_OWNER_CLOSED;closed[15]=c->joined&&c->worker_done;closed[16]=!c->worker&&!c->gate&&!c->cookie&&!c->device;closed[17]=!usb_io.pending&&!usb_io.in_pipe&&!usb_io.out_pipe&&!usb_io.device&&!usb_io.retained&&!usb_io.opened;closed[18]=c->notifications==1;closed[19]=c->pin!=0;closed[20]=c->error;closed[21]=c->worker_result;
 closed[28]=!ncm_io.pending&&!ncm_io.in_pipe&&!ncm_io.out_pipe&&!ncm_io.device&&!ncm_io.retained&&!ncm_io.opened;closed[29]=!notify_io.pending&&!notify_io.in_pipe&&!notify_io.device&&!notify_io.retained&&!notify_io.opened;save_cycle(L("\\DiskB\\receiver-closed-"),closed);
 if(epoch==3&&broker_pin){FreeLibrary(broker_pin);broker_pin=0;}
}
int DllEntry(H instance,U32 reason,void*reserved){U32 final[32]={0x46575a41,1};(void)reserved;if(reason==1)module=instance;if(reason==0){final[2]=epoch;final[3]=owner.state==CP_OWNER_CLOSED;final[4]=!owner.worker&&!owner.gate&&!owner.cookie&&!owner.pin&&!owner.device&&!broker_pin;final[5]=cp_ce_owner_dispose(&owner)==0;final[6]=owner.mutex==0;write(L("\\DiskB\\receiver-final.bin"),final,sizeof final);}return 1;}
int USBDeviceAttach(H device,const CP_CE_FUNCS*functions,const void*iface,const W*id,int*accept,const SETTINGS*settings,U32 reserved){CP_CE_MATCH match={0x05ac,0x12af,0x7ffe,6,1,0,255,254,2,0x85,4};CP_CE_BULK_PAIR pair;CP_CE_FUNCS work;CP_CE_IO*channels[]={&usb_io,&ncm_io,&notify_io};CP_CE_NCM_ID nid={0x05ac,0x12af,0x7ffe,6,CP_NCM_ANY,CP_NCM_ANY};CP_CE_NCM_PLAN plan;U32 i,result;(void)id;(void)reserved;
 if(!accept)return 0;*accept=0;if(GetFileAttributesW(L("\\DiskB\\RECEIVER-OWNER.marker"))==0xffffffffu||iface||!settings||settings->bytes<40||settings->vid!=0x05ac||settings->pid!=0x12af||settings->release!=0x7ffe||!functions||functions->bytes<172||!cp_ce_usbd_early(functions))return 0;
 if(owner.pin||owner.gate||owner.worker||owner.cookie||owner.device||(owner.state!=CP_OWNER_IDLE&&owner.state!=CP_OWNER_CLOSED)||epoch>=3||receiver.active||client.bound||provider.active||tcp.owned||csm.active||usb.active)return 0;
 if(!epoch){W path[260];U32 size=GetModuleFileNameW(module,path,260);if(!size||size>=260)return 0;broker_pin=LoadLibraryW(path);if(!broker_pin)return 0;}epoch++;
 for(i=0;i<sizeof native_api;i++)((uint8_t*)&native_api)[i]=((const uint8_t*)functions)[i];if(cp_ce_cache_bulk(((const void*(*)(H))native_api.fn[12])(device),&match,&pair))return 0;
 fixture_zero(&discovery,sizeof discovery);fixture_zero(&negotiated,sizeof negotiated);fixture_zero(&reported_mac,sizeof reported_mac);
 if(cp_ceio_bind(&ncm_io,device,&native_api,epoch)||cp_ce_ncm_discover(&ncm_io,&nid,&discovery,1000)||cp_ce_ncm_read_mac(&ncm_io,&discovery.function,&reported_mac,1000))return 0;
 plan=(CP_CE_NCM_PLAN){discovery.function.control,discovery.function.data,discovery.function.alt,discovery.function.capabilities,discovery.function.frame_max};if(cp_ce_ncm_configure(&ncm_io,&plan,&negotiated,1000)||cp_ceio_open(&ncm_io,discovery.bulk.in,discovery.bulk.out)||cp_ceio_bind(&notify_io,device,&native_api,epoch)||cp_ceio_open_interrupt(&notify_io,discovery.function.notify))return 0;
 work=native_api;work.fn[28]=(void*)bulk;if(cp_ceio_bind(&usb_io,device,&work,epoch)||cp_ceio_open(&usb_io,pair.in,pair.out))return 0;
 result=cp_ce_owner_start(&owner,device,&native_api,module,epoch,channels,3,run,done,0);if(result){if(owner.epoch!=epoch){cp_ceio_close(&usb_io);cp_ceio_close(&ncm_io);cp_ceio_close(&notify_io);}return 0;}*accept=1;return 1;
}
