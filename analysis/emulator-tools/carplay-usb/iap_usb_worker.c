/* Private native USB test. All protocol bytes use production CE IO/iAP2 code. */
static struct{uint8_t before[16];CP_IAP_LINK link;uint8_t after[16];} iap_guard;
static CP_CE_IAP iap_transport;static CP_IAP_CONFIG iap_config;
static U32 iap_report[32]={0x32555a41,1};static uint8_t iap_tx[CP_IAP_DATA],iap_rx[CP_IAP_DATA];
static int iap_pump(void){U32 r=cp_ce_iap_step(&iap_transport,GetTickCount(),10,1000);if(r!=CP_IAPIO_OK&&r!=CP_IAPIO_WAIT){iap_report[24]=r;return 0;}return 1;}
static U32 iap_usb_worker(void*unused){static const U32 lengths[]={0,1,17,511,512,4086,2,259,1026,1000};static const uint8_t sessions[]={10,10,10,10,10,10,11,11,11,12};
 U32 i,j,r,n,start;uint8_t session;CP_IAP_LINK*c=&iap_guard.link;(void)unused;Sleep(100);
 for(i=0;i<16;i++)iap_guard.before[i]=iap_guard.after[i]=0xa5;
 iap_report[25]=cp_ceio_bind(&io,bulk_device,(const CP_CE_FUNCS*)&first_api,1);if(iap_report[25])goto done;
 iap_report[26]=cp_ceio_open(&io,bulk_pair.in,bulk_pair.out);if(iap_report[26])goto done;
 cp_iap_defaults(&iap_config);iap_report[2]=cp_iap_init(c,&iap_config,1)==0;if(!iap_report[2])goto done;
 iap_report[3]=cp_ce_iap_start(&iap_transport,&io,c,1,0,GetTickCount())==0;if(!iap_report[3])goto done;
 start=GetTickCount();while(c->state!=CP_IAP_NORMAL&&GetTickCount()-start<10000)if(!iap_pump())break;
 iap_report[4]=c->state==CP_IAP_NORMAL;if(!iap_report[4])goto done;
 for(i=0;i<sizeof lengths/sizeof lengths[0];i++){
  for(j=0;j<lengths[i];j++)iap_tx[j]=(uint8_t)(j+i*29);
  start=GetTickCount();do{r=cp_iap_send(c,1,sessions[i],iap_tx,lengths[i],GetTickCount());if(!r)break;if(r!=CP_IAP_WAIT||!iap_pump())goto done;}while(GetTickCount()-start<7000);
  if(r)goto done;start=GetTickCount();r=CP_IAP_WAIT;
  while(GetTickCount()-start<7000){if(!iap_pump())goto done;r=cp_iap_event(c,&session,iap_rx,sizeof iap_rx,&n);if(!r)break;if(r!=CP_IAP_WAIT)goto done;}
  if(r||session!=sessions[i]||n!=lengths[i])goto done;for(j=0;j<n;j++)if(iap_rx[j]!=iap_tx[j])goto done;
  iap_report[5]++;iap_report[6]+=n;if(session==10)iap_report[18]++;else if(session==11)iap_report[19]++;else if(session==12)iap_report[20]++;
 }
 iap_report[10]=1;
done:
 iap_report[7]=c->retransmissions;iap_report[8]=c->bad_frames;iap_report[9]=sizeof(CP_IAP_LINK);iap_report[23]=c->duplicates;iap_report[21]=c->tx_count;
 iap_report[22]=1;for(i=0;i<16;i++)if(iap_guard.before[i]!=0xa5||iap_guard.after[i]!=0xa5)iap_report[22]=0;
 iap_report[16]=iap_transport.tx_frames;iap_report[17]=iap_transport.rx_transfers;iap_report[27]=iap_transport.tx_bytes;iap_report[28]=iap_transport.rx_bytes;iap_report[29]=iap_transport.idle_timeouts;
 cp_ce_iap_stop(&iap_transport);iap_report[11]=!iap_transport.active&&!iap_transport.io&&!iap_transport.link;
 iap_report[12]=c->state==CP_IAP_STOPPED;iap_report[15]=c->reason;iap_report[13]=cp_ceio_close(&io);iap_report[14]=io.pending!=0;iap_report[30]=iap_transport.last_io;iap_report[31]=iap_transport.error;
 save(L("\\DiskB\\iap-usb-info.bin"),iap_report,sizeof iap_report);bulk_report[16]=1;save(L("\\DiskB\\bulk-info.bin"),bulk_report,sizeof bulk_report);return 0;
}
