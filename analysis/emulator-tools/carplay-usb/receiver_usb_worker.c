/* Private combined receiver test: USB phone peer plus TCP provider fixture. */
#include "mfi-client.c"
#include "mfi-ip6.c"
#include "mfi-control.c"
#include "receiver-control.c"
/* @NETWORK_HELPERS@ */
static CP_MFI_CLIENT receiver_client;static CP_MFI_IP6 receiver_tcp;static CP_MFI_TRANSPORT receiver_ops;static CP_MFI_CONTROL receiver_provider;static CP_RECEIVER_CONTROL receiver_session;
static U32 receiver_generation=1,receiver_report[32]={0x52555a41,1};static int32_t receiver_tcp_error;
static U32 receiver_network(void*unused,U32 now){(void)unused;(void)now;if(receiver_report[2]==2&&receiver_provider.submitted){receiver_report[29]=1;return CP_CSM_DEAD;}return pump()?CP_CSM_OK:CP_CSM_DEAD;}
static U32 receiver_usb_worker(void*unused){CP_IAP_LINK*c=&iap_guard.link;U32 i,r,n=0,start,pending=0,guards=1;uint8_t session=0;(void)unused;Sleep(100);receiver_report[2]=GetFileAttributesW(L("\\DiskB\\RECEIVER-PROVIDER-FAIL.marker"))!=0xffffffffu?1:GetFileAttributesW(L("\\DiskB\\RECEIVER-NETWORK-FAIL.marker"))!=0xffffffffu?2:0;
 for(i=0;i<16;i++)iap_guard.before[i]=iap_guard.after[i]=0xa5;
 receiver_report[3]=cp_ip6_start(mac,GetTickCount(),random_number)==0;if(!receiver_report[3])goto done;
 receiver_report[4]=preferred();if(!receiver_report[4])goto done;
 receiver_report[5]=cp_mfi_ip6_transport(&receiver_tcp,0,peer,45333,&receiver_generation,&receiver_ops);if(receiver_report[5])goto done;
 receiver_report[6]=cp_mfi_bind(&receiver_client,&receiver_ops,1);if(receiver_report[6])goto done;
 csm_report[2]=cp_ceio_bind(&io,bulk_device,(const CP_CE_FUNCS*)&first_api,1);if(csm_report[2])goto done;
 csm_report[3]=cp_ceio_open(&io,bulk_pair.in,bulk_pair.out);if(csm_report[3])goto done;
 cp_iap_defaults(&iap_config);csm_report[4]=cp_iap_init(c,&iap_config,1)==0;if(!csm_report[4])goto done;
 csm_report[5]=cp_ce_iap_start(&iap_transport,&io,c,1,0,GetTickCount())==0;if(!csm_report[5])goto done;
 start=GetTickCount();while(c->state!=CP_IAP_NORMAL&&GetTickCount()-start<10000){r=cp_ce_iap_step(&iap_transport,GetTickCount(),10,1000);if(r!=CP_IAPIO_OK&&r!=CP_IAPIO_WAIT){csm_report[26]=100+r;goto done;}}
 csm_report[6]=c->state==CP_IAP_NORMAL;if(!csm_report[6])goto done;
 csm_report[7]=cp_control_init(&csm_control,&csm_identity,1)==0;if(!csm_report[7])goto done;
 csm_report[8]=cp_csm_iap_start(&csm_bridge,c,&csm_control,1)==0;if(!csm_report[8])goto done;
 receiver_report[7]=cp_mfi_control_start(&receiver_provider,&csm_control,&receiver_client,1);if(receiver_report[7])goto done;
 receiver_report[8]=cp_receiver_control_start(&receiver_session,&iap_transport,&csm_bridge,&receiver_provider,0,receiver_network,1);if(receiver_report[8])goto done;
 start=GetTickCount();while(GetTickCount()-start<30000){
  r=cp_receiver_control_step(&receiver_session,GetTickCount(),10,1000);
  if(r!=CP_CSM_OK&&r!=CP_CSM_WAIT){receiver_report[9]=r;
   if((receiver_report[2]==1&&receiver_provider.last_mfi==CP_MFI_REMOTE)||(receiver_report[2]==2&&receiver_report[29]))break;
   receiver_report[27]=500+r;goto done;
  }
  if(!pending){r=cp_csm_iap_other(&csm_bridge,&session,iap_rx,sizeof iap_rx,&n);if(!r){
    if(csm_report[16]==0){if(session!=11||n!=66||iap_rx[0]!=0x12||iap_rx[1]!=0x34){csm_report[26]=401;goto done;}for(i=0;i<64;i++)if(iap_rx[i+2]!=(uint8_t)(i^0x37)){csm_report[26]=402;goto done;}}
    else if(csm_report[16]==1){if(session!=12||n){csm_report[26]=403;goto done;}}
    else if(csm_report[16]==2){if(session!=12||n!=1024){csm_report[26]=404;goto done;}for(i=0;i<n;i++)if(iap_rx[i]!=(uint8_t)(i^0xa7)){csm_report[26]=405;goto done;}}
    else{csm_report[26]=406;goto done;}pending=1;
   }else if(r!=CP_CSM_WAIT){csm_report[26]=410+r;goto done;}}
  if(pending){r=cp_iap_send(c,1,session,iap_rx,n,GetTickCount());if(!r){pending=0;csm_report[16]++;csm_report[17]+=n;}else if(r!=CP_IAP_WAIT){csm_report[26]=420+r;goto done;}}
  if(csm_control.identification==CP_CTRL_ID_ACCEPTED&&csm_control.auth==CP_CTRL_AUTH_OK&&csm_control.unknown_messages==1&&receiver_provider.completed==2&&csm_report[16]==3&&!c->tx_count&&!csm_bridge.tx_token&&!pending)break;
 }
 csm_report[11]=receiver_provider.completed;csm_report[30]=csm_control.auth==CP_CTRL_AUTH_OK;
 csm_report[9]=csm_control.identification==CP_CTRL_ID_ACCEPTED;csm_report[10]=csm_control.auth==CP_CTRL_AUTH_OK;
done:
 csm_report[12]=csm_bridge.control_messages;csm_report[13]=csm_bridge.sent_messages;csm_report[14]=csm_bridge.sent_bytes;csm_report[15]=csm_bridge.sent_fragments;
 csm_report[18]=c->retransmissions;csm_report[19]=c->duplicates;csm_report[20]=c->bad_frames;
 for(i=0;i<16;i++)if(iap_guard.before[i]!=0xa5||iap_guard.after[i]!=0xa5)guards=0;csm_report[21]=guards;csm_report[27]=c->tx_count;csm_report[29]=sizeof csm_bridge;
 receiver_report[10]=receiver_session.steps;receiver_report[11]=receiver_provider.submitted;receiver_report[12]=receiver_provider.completed;receiver_report[13]=receiver_provider.last_mfi;receiver_report[14]=receiver_session.network_calls;
 receiver_report[19]=guards;receiver_report[23]=csm_report[9];receiver_report[24]=csm_report[10];receiver_report[25]=csm_report[16];receiver_report[26]=csm_report[17];receiver_report[28]=c->tx_count;
 cp_receiver_control_stop(&receiver_session);cp_mfi_control_stop(&receiver_provider);cp_mfi_stop(&receiver_client);cp_csm_iap_stop(&csm_bridge);cp_control_stop(&csm_control);cp_ce_iap_stop(&iap_transport);
 receiver_report[15]=cp_ip6_tcp_state(0,&receiver_tcp_error)==CP_TCP_UNUSED;
 receiver_report[16]=!receiver_session.active&&!receiver_session.usb&&!receiver_session.csm&&!receiver_session.provider&&!receiver_session.network&&!receiver_session.pump;
 receiver_report[17]=!receiver_provider.active&&!receiver_provider.control&&!receiver_provider.client&&!receiver_provider.job.kind;
 csm_report[22]=!csm_bridge.active&&!csm_bridge.control&&!csm_bridge.link&&!csm_control.active;csm_report[23]=!iap_transport.active&&!iap_transport.io&&!iap_transport.link;
 csm_report[24]=cp_ceio_close(&io);csm_report[25]=io.pending!=0;csm_report[28]=c->reason;csm_report[31]=!csm_control.job.kind&&!csm_control.output_token&&!csm_bridge.tx_token&&!csm_bridge.have_input&&!csm_bridge.have_message;
 receiver_report[20]=csm_report[24];receiver_report[21]=csm_report[25];receiver_report[22]=csm_report[28];receiver_report[30]=csm_report[31];
 receiver_report[31]=!receiver_client.bound&&!receiver_client.transport.context&&!receiver_client.token;
 for(i=0;i<sizeof receiver_client.response;i++)if(receiver_client.response[i])receiver_report[31]=0;
 if(receiver_report[3]&&receiver_report[2]!=2){start=GetTickCount();while(GetTickCount()-start<500)if(!pump()){receiver_report[27]=600;break;}}
 receiver_generation++;cp_ip6_stop();receiver_report[18]=1;
 save(L("\\DiskB\\receiver-csm-info.bin"),csm_report,sizeof csm_report);save(L("\\DiskB\\receiver-info.bin"),receiver_report,sizeof receiver_report);
 bulk_report[16]=1;save(L("\\DiskB\\bulk-info.bin"),bulk_report,sizeof bulk_report);return 0;
}
