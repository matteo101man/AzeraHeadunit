#include "screen-offer.h"
CP_BP_VIEW parsed;CP_SCREEN_IDS_OWNER ids;CP_SCREEN_OFFER offer;CP_CONTROL_CHANNEL control;
uint8_t input[65536],key[32];uint32_t input_bytes,epoch=71,meta[12];
uint32_t Run(uint32_t op){uint32_t i;switch(op){
 case 0:return cp_screen_offer(&parsed,input,input_bytes,&offer);
 case 1:return cp_screen_ids_begin(&ids,&control,epoch);
 case 2:return cp_screen_ids_prepare(&ids,&parsed,input,input_bytes,&offer,key);
 case 3:cp_screen_ids_stop(&ids);return 0;
 case 4:cp_crypto_wipe(&ids,sizeof ids);cp_crypto_wipe(&control,sizeof control);control.active=control.encrypted=control.cipher.active=1;control.epoch=control.cipher.epoch=control.pair.epoch=71;control.pair.state=CP_PV_CLAIMED;for(i=0;i<32;i++)control.pair.shared[i]=(uint8_t)i;epoch=71;return 0;
 case 5:meta[0]=sizeof parsed;meta[1]=sizeof ids;meta[2]=ids.active;meta[3]=ids.used;meta[4]=offer.type;meta[5]=offer.id_bytes;meta[6]=control.pair.state;return 0;
 case 6:control.encrypted=0;return 0;
 case 7:control.pair.shared[0]^=1;return 0;
 case 8:control.pair.state=CP_PV_REPLY4;return 0;
 case 9:control.pair.state=CP_PV_VERIFIED;return 0;
 case 10:control.active=0;return 0;
 case 11:return cp_bpv_open(&parsed,input,input_bytes);
 case 12:cp_bpv_stop(&parsed);return 0;
 }return 99;}
