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
#include "pair-store.c"
#include "ce-pair-store.c"
#include "control-cipher.c"
#include "control-channel.c"
#include "control-channel-ip6.c"
#include "app-control.c"
#include "ce-app-control.c"
#include "app-channel.c"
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
static CP_RECEIVER_INFO info_profile={"Azera Headunit","AzeraCE","Community","AZERA-LAB-ONLY","0.1-lab",0,0};
static CP_APP_CONTROL app_policy;static CP_CE_APP_CONTROL app_publisher;static CP_APP_CHANNEL app_binding;static U32 app_record[32];
static CP_PAIR_STORE pair_store;static CP_CE_PAIR_STORE store_files;static U32 enrollment_status[32],save_calls,setup_random_calls,store_random_calls;
/* Deterministic lab entropy; trust is loaded from the actual CE file backend. */
static U32 fixture_pair_random(void*u,uint8_t*out,U32 n){U32 i;(void)u;if(n!=32)return 1;for(i=0;i<n;i++)out[i]=(uint8_t)(71+i+epoch*7);return 0;}
static U32 fixture_setup_random(void*u,uint8_t*out,U32 n){U32 i;(void)u;setup_random_calls++;if(n!=48)return 1;for(i=0;i<n;i++)out[i]=(uint8_t)i;return 0;}
static U32 fixture_store_random(void*u,uint8_t*out,U32 n){U32 i;(void)u;store_random_calls++;for(i=0;i<n;i++)out[i]=(uint8_t)(i+1);return 0;}
static U32 fixture_store_save(void*u,const uint8_t*id,U32 n,const uint8_t*key){U32 r;save_calls++;r=cp_store_enroll(u,id,n,key);enrollment_status[24]=r;return r;}
static int secure_retired(void){const uint8_t*p=(const uint8_t*)&rtsp.protocol,*a=(const uint8_t*)&rtsp.protocol.next_token,*b=(const uint8_t*)&rtsp.protocol.pair.next_token,*c=(const uint8_t*)&rtsp.protocol.cipher.next_token,*d=(const uint8_t*)&rtsp.protocol.setup.next_token;U32 i;if(rtsp.active||rtsp.owned||rtsp.lease)return 0;
 for(i=0;i<sizeof rtsp.protocol;i++)if(!((p+i>=a&&p+i<a+4)||(p+i>=b&&p+i<b+4)||(p+i>=c&&p+i<c+4)||(p+i>=d&&p+i<d+4))&&p[i])return 0;for(i=0;i<sizeof rtsp.rx;i++)if(rtsp.rx[i])return 0;return 1;}
static CP_CE_IO ncm_io,notify_io;static CP_CE_NCM_DISCOVERY discovery;static CP_CE_NCM_STATE negotiated;static CP_CE_NCM_MAC reported_mac;
static CP_CE_NET_NCM ncm;static CP_CE_IP6_NET ipv6;static CP_NCM_LINK ncm_link;
static H network_mapping,network_mutex,network_event;static CP_NET_SHARED*network_shared;
static U32 network_stats[32];static uint8_t notifications[16];
static int pump(void){U32 r,n=0;U32 now=GetTickCount();
 if(cp_ce_owner_stopped(&owner))return 0;
 if(app_publisher.active){r=cp_ce_app_poll(&app_publisher,&app_policy,now);/* Public command rejection is an acknowledgement, not a USB error. */if(r>CP_APP_NOT_READY)return 0;}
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
static U32 store_erased(const void*p,U32 n){U32 i,any=0;for(i=0;i<n;i++)any|=((const uint8_t*)p)[i];return !any;}
static int store_begin(void){U32 r;uint8_t key[32];fixture_zero(enrollment_status,sizeof enrollment_status);save_calls=setup_random_calls=store_random_calls=0;enrollment_status[0]=0x45535a41;enrollment_status[1]=1;enrollment_status[2]=epoch;
 cp_store_stop(&pair_store);if(cp_ce_store_close(&store_files)||cp_ce_store_init(&store_files,L("\\DiskB")))return 0;
 r=cp_store_load(&pair_store,cp_ce_store_read,cp_ce_store_write,&store_files);enrollment_status[21]=r;enrollment_status[3]=r==CP_STORE_MISSING;
 if(epoch==1){if(r!=CP_STORE_MISSING||cp_store_provision(&pair_store,cp_ce_store_read,cp_ce_store_write,&store_files,fixture_store_random))return 0;}else if(r)return 0;
 enrollment_status[4]=cp_store_lookup(&pair_store,(const uint8_t*)"phone",5,key);enrollment_status[5]=pair_store.generation;enrollment_status[6]=pair_store.count;enrollment_status[19]=pair_store.identity.id_bytes==36;cp_crypto_wipe(key,sizeof key);
 return enrollment_status[4]==(epoch==1?CP_STORE_MISSING:0)&&pair_store.generation==(epoch==1?1:2)&&pair_store.count==(epoch==1?0:1)&&enrollment_status[19];
}
static void store_end(void){uint8_t key[32];W path[80];enrollment_status[9]=save_calls;enrollment_status[10]=rtsp.enrollments;enrollment_status[11]=cp_store_lookup(&pair_store,(const uint8_t*)"phone",5,key);enrollment_status[12]=pair_store.generation;enrollment_status[13]=pair_store.count;enrollment_status[14]=!store_files.file;enrollment_status[16]=secure_retired();enrollment_status[18]=1;enrollment_status[20]=projection_done;enrollment_status[22]=store_random_calls;enrollment_status[23]=setup_random_calls;
 name(path,L("\\DiskB\\enrollment-trusted-"),epoch);if(!write(path,key,32))enrollment_status[25]=1;cp_crypto_wipe(key,sizeof key);cp_store_stop(&pair_store);enrollment_status[15]=store_erased(&pair_store,sizeof pair_store);if(cp_ce_store_close(&store_files))enrollment_status[25]=2;enrollment_status[17]=store_erased(&store_files,sizeof store_files);save_cycle(L("\\DiskB\\enrollment-store-"),enrollment_status);
}
static U32 network(void*unused,U32 now){U32 r,state;CP_CHANNEL_CONFIG cfg={&info_profile,&pair_store.identity,fixture_pair_random,cp_store_lookup,&pair_store};int32_t error;(void)unused;(void)now;if(!pump())return CP_CSM_DEAD;if(!endpoint_owner.active)return 0;r=cp_session_listener_step(&endpoint_owner);if(r)return r;
 state=cp_ip6_tcp_state(1,&error);if((state==CP_TCP_CONNECTED||state==CP_TCP_EOF)&&!rtsp_started){if(cp_channel_ip6_begin(&rtsp,epoch,1,&generation,&cfg))return CP_CSM_INVALID;{static const uint8_t code[]="3939";CP_SETUP_CONFIG setup_cfg={&pair_store.identity,code,4,fixture_setup_random,fixture_store_save,&pair_store};if(cp_app_channel_bind(&app_binding,&app_policy,&rtsp.protocol,epoch,&setup_cfg))return CP_CSM_INVALID;}rtsp_started=1;}
 if(rtsp_started&&!projection_done){/* Fixture peer waits for the independently queued app command on epoch one. */if(epoch==1&&!app_policy.last_sequence)return 0;r=cp_channel_ip6_step(&rtsp,GetTickCount());if(r==CP_CHANNEL_CLOSED)projection_done=1;else if(r!=CP_CHANNEL_OK&&r!=CP_CHANNEL_WAIT)return CP_CSM_DEAD;
  if(cp_app_channel_sync(&app_binding,pair_store.count,GetTickCount()))return CP_CSM_DEAD;if(rtsp.protocol.enrollment_opened||rtsp.enrollments)enrollment_status[7]=1;app_record[3]=app_policy.attempts;app_record[4]|=1u<<app_policy.state;app_record[5]=app_policy.trusted;app_record[6]=app_policy.last_sequence;app_record[7]=app_policy.last_result;app_record[8]=!app_policy.window_until;
  projection_received=rtsp.received;projection_written=rtsp.sent;
 }return 0;}
static H bulk(H pipe,void*callback,void*context,U32 flags,U32 count,void*buffer,U32 physical){H transfer;
 transfer=((H(*)(H,void*,void*,U32,U32,void*,U32))native_api.fn[28])(pipe,callback,context,flags,count,buffer,physical);
 if(exchange_ready&&!ready_written&&(flags&0x80)&&transfer&&!((int(*)(H))native_api.fn[31])(transfer)){
  details[0]=0x52575a41;details[1]=1;details[2]=epoch;details[3]=1;details[4]=provider.completed;details[5]=control.identification==CP_CTRL_ID_ACCEPTED;details[6]=control.auth==CP_CTRL_AUTH_OK;details[7]=control.unknown_messages;details[10]=csm.control_messages;details[11]=csm.sent_messages;details[12]=csm.sent_bytes;details[13]=csm.sent_fragments;details[14]=link.retransmissions;details[15]=link.duplicates;details[16]=link.bad_frames;details[17]=client.sent_bytes;details[18]=client.received_bytes;details[19]=receiver.steps;details[20]=receiver.active;details[21]=usb_io.pending==0;details[22]=owner.pin!=0;
  ready_written=1;save_cycle(L("\\DiskB\\receiver-ready-"),details);
  network_stats[0]=0x4e535a41;network_stats[1]=1;network_stats[2]=epoch;network_stats[3]=discovery.control_requests;network_stats[4]=discovery.native_cache_checked;network_stats[5]=negotiated.ready;network_stats[6]=discovery.function.in[2];network_stats[7]=discovery.function.out[2];network_stats[8]=discovery.function.notify[2];network_stats[9]=owner.count;network_stats[10]=ncm.tx_frames;network_stats[11]=ncm.rx_frames;network_stats[12]=ipv6.tx_frames;network_stats[13]=ipv6.rx_frames;network_stats[14]=ipv6.generation;network_stats[15]=reported_mac.mac[0]==2&&reported_mac.mac[5]==0xe0;network_stats[16]=ncm.error;network_stats[17]=ipv6.error;network_stats[18]=ncm_link.events;save_cycle(L("\\DiskB\\composite-network-"),network_stats);
  network_stats[19]=rtsp.requests;network_stats[20]=rtsp.responses;network_stats[21]=rtsp.error==CP_CHANNEL_CLOSED;network_stats[22]=secure_retired();network_stats[23]=rtsp.upgrades;network_stats[24]=projection_done;network_stats[25]=!rtsp.protocol.cipher.active;network_stats[26]=rtsp.enrollments;network_stats[27]=pair_store.generation;network_stats[28]=pair_store.count;network_stats[29]=enrollment_status[4];network_stats[30]=setup_random_calls;network_stats[31]=save_calls;save_cycle(L("\\DiskB\\composite-network-"),network_stats);
 }
 return transfer;
}
static U32 run(CP_CE_OWNER*owned,void*unused){U32 r=0,i,n=0,pending=0,start,read_timeout=10;uint8_t session=0;int32_t tcp_error;(void)unused;Sleep(100);
 /* Prior owner must have joined and stopped every protocol/backend before
  * these retired, non-IO contexts may be reset for a fresh epoch. */
 fixture_zero(&link,sizeof link);fixture_zero(&usb,sizeof usb);fixture_zero(&control,sizeof control);fixture_zero(&csm,sizeof csm);fixture_zero(&client,sizeof client);fixture_zero(&tcp,sizeof tcp);fixture_zero(&provider,sizeof provider);fixture_zero(&receiver,sizeof receiver);fixture_zero(details,sizeof details);fixture_zero(closed,sizeof closed);random_failed=0;exchange_ready=ready_written=0;
 fixture_zero(&projected,sizeof projected);fixture_zero(&endpoint_owner,sizeof endpoint_owner);projection_received=projection_written=projection_done=0;
 cp_channel_ip6_stop(&rtsp);rtsp_started=0;if(!store_begin()){closed[24]=19;goto finish;}
 fixture_zero(app_record,sizeof app_record);app_record[0]=0x50415a41;app_record[1]=1;app_record[2]=epoch;if((app_policy.session?cp_app_rebind(&app_policy,71+epoch,GetTickCount()):cp_app_begin(&app_policy,71+epoch,GetTickCount()))){closed[24]=20;goto finish;}cp_app_update(&app_policy,CP_APP_WAITING,pair_store.count,epoch,0,0,1);if(cp_ce_app_open(&app_publisher,&app_policy,GetTickCount())){closed[24]=21;goto finish;}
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
 cp_channel_ip6_stop(&rtsp);app_record[9]=cp_app_channel_stop(&app_binding)==0;while(cp_ce_app_close(&app_publisher))Sleep(20);app_record[10]=!app_publisher.mapping&&!app_publisher.mutex&&!app_publisher.shared;app_record[11]=app_policy.attempts;save_cycle(L("\\DiskB\\app-policy-"),app_record);closed[30]=!rtsp.active&&!rtsp.owned&&!rtsp.lease;closed[31]=secure_retired();store_end();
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
