/* The receiver uses the production mailbox/CE bridge; no lab command files. */
static U32 transfer_record[32];static CP_SCREEN_CONTROL_OWNER local_screen_owner;static CP_CE_SCREEN_CONTROL local_screen_bridge;
static int transfer_pump(void){U32 r,i;
 if(!transfer_record[0]){transfer_record[0]=0x54525a41;transfer_record[1]=1;transfer_record[2]=epoch;}
 if(!local_screen_owner.active&&cp_screen_control_begin(&local_screen_owner,&screen_resource,app_backend.bus.session))return 0;
 if(!local_screen_bridge.active){if(local_screen_bridge.mutex){r=cp_ce_screen_control_close(&local_screen_bridge);if(r==CP_SC_WAIT)return 1;if(r)return 0;}r=cp_ce_screen_control_open(&local_screen_bridge,&local_screen_owner,GetTickCount());if(r==CP_SC_WAIT)return 1;if(r)return 0;}
 r=cp_ce_screen_control_poll(&local_screen_bridge,&local_screen_owner,GetTickCount());if(r!=CP_SC_OK&&r!=CP_SC_WAIT&&r!=CP_SC_PENDING)return 0;
 if(local_screen_owner.last_sequence){i=local_screen_owner.last_sequence-1;if(i>1)return 0;if(!transfer_record[3+i]){if(local_screen_owner.last_result!=CP_SC_PENDING||local_screen_owner.last_operation!=i+1||local_screen_owner.last_cseq!=(epoch-1)*10+8+i*2)return 0;transfer_record[3+i]=1;transfer_record[6+i]=local_screen_owner.last_cseq;transfer_record[10+i*2]=cp_screen_resource_allowed(&screen_resource);}}
 return !transfer_record[14];
}
static void transfer_response(void*u,U32 e,U32 seq,U32 status,const uint8_t*p,const CP_EVENT_MESSAGE_VIEW*v){U32 i;W path[100];if(seq&&seq==transfer_record[6])i=0;else if(seq&&seq==transfer_record[7])i=1;else{usb_service_response(u,e,seq,status,p,v);return;}
 if(cp_screen_control_response(&local_screen_owner,e,seq,status)||local_screen_owner.last_result!=CP_SC_OK||e!=epoch||status!=200||transfer_record[8+i]){transfer_record[14]=1;return;}
 transfer_record[8+i]=status;transfer_record[5]++;transfer_record[11+i*2]=cp_screen_resource_allowed(&screen_resource);screen_name(path,L("\\DiskB\\usb-screen-transfer-response-"),i+1);if(!write(path,p,v->bytes))transfer_record[14]=2;
}
static void transfer_after_stop(void){U32 r,i;for(i=0;i<100;i++){r=cp_ce_screen_control_close(&local_screen_bridge);if(r!=CP_SC_WAIT)break;Sleep(10);}if(r)transfer_record[14]=3;transfer_record[17]=store_erased(&local_screen_bridge,sizeof local_screen_bridge);cp_screen_control_stop(&local_screen_owner);transfer_record[18]=store_erased(&local_screen_owner,sizeof local_screen_owner);transfer_record[16]=main_input_record[31];save_cycle(L("\\DiskB\\usb-screen-transfer-state-"),transfer_record);fixture_zero(transfer_record,sizeof transfer_record);}
