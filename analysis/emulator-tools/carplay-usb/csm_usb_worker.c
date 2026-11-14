/* Private native control/USB test. Provider bytes are synthetic, not credentials. */
static CP_CONTROL csm_control;static CP_CSM_IAP csm_bridge;static CP_CTRL_JOB csm_job;
static CP_CSM_IDENTITY csm_identity={"Azera Headunit","AzeraCE","Community","LAB-ONLY-0001","0.1","EMULATED","en",1,1,0};
static uint8_t csm_provider[6000];static U32 csm_report[32]={0x33555a41,1};
static U32 csm_usb_worker(void*unused){CP_IAP_LINK*c=&iap_guard.link;U32 i,r,n=0,start,pending=0,guards=1;uint8_t session=0;(void)unused;Sleep(100);
 for(i=0;i<16;i++)iap_guard.before[i]=iap_guard.after[i]=0xa5;
 csm_report[2]=cp_ceio_bind(&io,bulk_device,(const CP_CE_FUNCS*)&first_api,1);if(csm_report[2])goto done;
 csm_report[3]=cp_ceio_open(&io,bulk_pair.in,bulk_pair.out);if(csm_report[3])goto done;
 cp_iap_defaults(&iap_config);csm_report[4]=cp_iap_init(c,&iap_config,1)==0;if(!csm_report[4])goto done;
 csm_report[5]=cp_ce_iap_start(&iap_transport,&io,c,1,0,GetTickCount())==0;if(!csm_report[5])goto done;
 start=GetTickCount();while(c->state!=CP_IAP_NORMAL&&GetTickCount()-start<10000){r=cp_ce_iap_step(&iap_transport,GetTickCount(),10,1000);if(r!=CP_IAPIO_OK&&r!=CP_IAPIO_WAIT){csm_report[26]=100+r;goto done;}}
 csm_report[6]=c->state==CP_IAP_NORMAL;if(!csm_report[6])goto done;
 csm_report[7]=cp_control_init(&csm_control,&csm_identity,1)==0;if(!csm_report[7])goto done;
 csm_report[8]=cp_csm_iap_start(&csm_bridge,c,&csm_control,1)==0;if(!csm_report[8])goto done;
 start=GetTickCount();while(GetTickCount()-start<30000){
  r=cp_ce_iap_step(&iap_transport,GetTickCount(),10,1000);if(r!=CP_IAPIO_OK&&r!=CP_IAPIO_WAIT){csm_report[26]=100+r;goto done;}
  r=cp_csm_iap_step(&csm_bridge,GetTickCount());if(r!=CP_CSM_OK&&r!=CP_CSM_WAIT){csm_report[26]=200+r;goto done;}
  r=cp_control_request(&csm_control,&csm_job);
  if(!r){U32 length;if(csm_job.kind==CP_CTRL_CERTIFICATE)length=6000;else if(csm_job.kind==CP_CTRL_SIGNATURE&&csm_job.bytes==128){for(i=0;i<128&&csm_job.challenge[i]==i;i++);if(i!=128){csm_report[26]=301;goto done;}csm_report[30]=1;length=128;}else{csm_report[26]=302;goto done;}
   for(i=0;i<length;i++)csm_provider[i]=(uint8_t)(i^(csm_job.kind==CP_CTRL_CERTIFICATE?0xc1:0x5a));
   r=cp_control_complete(&csm_control,1,csm_job.token,csm_provider,length,GetTickCount());if(r){csm_report[26]=310+r;goto done;}csm_report[11]++;
  }else if(r!=CP_CSM_WAIT){csm_report[26]=320+r;goto done;}
  if(!pending){r=cp_csm_iap_other(&csm_bridge,&session,iap_rx,sizeof iap_rx,&n);if(!r){
    if(csm_report[16]==0){if(session!=11||n!=66||iap_rx[0]!=0x12||iap_rx[1]!=0x34){csm_report[26]=401;goto done;}for(i=0;i<64;i++)if(iap_rx[i+2]!=(uint8_t)(i^0x37)){csm_report[26]=402;goto done;}}
    else if(csm_report[16]==1){if(session!=12||n){csm_report[26]=403;goto done;}}
    else if(csm_report[16]==2){if(session!=12||n!=1024){csm_report[26]=404;goto done;}for(i=0;i<n;i++)if(iap_rx[i]!=(uint8_t)(i^0xa7)){csm_report[26]=405;goto done;}}
    else{csm_report[26]=406;goto done;}pending=1;
   }else if(r!=CP_CSM_WAIT){csm_report[26]=410+r;goto done;}}
  if(pending){r=cp_iap_send(c,1,session,iap_rx,n,GetTickCount());if(!r){pending=0;csm_report[16]++;csm_report[17]+=n;}else if(r!=CP_IAP_WAIT){csm_report[26]=420+r;goto done;}}
  if(csm_control.identification==CP_CTRL_ID_ACCEPTED&&csm_control.auth==CP_CTRL_AUTH_OK&&csm_control.unknown_messages==1&&csm_report[16]==3&&!c->tx_count&&!csm_bridge.tx_token&&!pending)break;
 }
 csm_report[9]=csm_control.identification==CP_CTRL_ID_ACCEPTED;csm_report[10]=csm_control.auth==CP_CTRL_AUTH_OK;
done:
 csm_report[12]=csm_bridge.control_messages;csm_report[13]=csm_bridge.sent_messages;csm_report[14]=csm_bridge.sent_bytes;csm_report[15]=csm_bridge.sent_fragments;
 csm_report[18]=c->retransmissions;csm_report[19]=c->duplicates;csm_report[20]=c->bad_frames;
 for(i=0;i<16;i++)if(iap_guard.before[i]!=0xa5||iap_guard.after[i]!=0xa5)guards=0;csm_report[21]=guards;csm_report[27]=c->tx_count;csm_report[29]=sizeof csm_bridge;
 cp_csm_iap_stop(&csm_bridge);csm_report[22]=!csm_bridge.active&&!csm_bridge.control&&!csm_bridge.link&&!csm_control.active;
 cp_ce_iap_stop(&iap_transport);csm_report[23]=!iap_transport.active&&!iap_transport.io&&!iap_transport.link;
 csm_report[24]=cp_ceio_close(&io);csm_report[25]=io.pending!=0;csm_report[28]=c->reason;csm_report[31]=!csm_control.job.kind&&!csm_control.output_token&&!csm_bridge.tx_token&&!csm_bridge.have_input&&!csm_bridge.have_message;
 save(L("\\DiskB\\csm-usb-info.bin"),csm_report,sizeof csm_report);bulk_report[16]=1;save(L("\\DiskB\\bulk-info.bin"),bulk_report,sizeof bulk_report);return 0;
}
