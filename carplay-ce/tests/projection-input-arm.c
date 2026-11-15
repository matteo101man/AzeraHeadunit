/* @TOUCH_FIXTURE@ */
#include "projection-input-owner.h"
CP_PROJECTION_INPUT_OWNER pi_owner;CP_PROJECTION_INPUT_SHARED pi_shared;CP_PROJECTION_INPUT_WORK pi_work;
uint32_t pi_session=900,pi_epoch=71,pi_revision=1,pi_client=77,pi_kind=1,pi_x=100,pi_y=40,pi_leave,pi_result,pi_meta[32];
uint32_t Run(uint32_t op){uint32_t i;switch(op){
 case 120:return cp_projection_input_owner_begin(&pi_owner,&service,&viewport,900,1);
 case 121:return cp_projection_input_owner_publish(&pi_owner,&pi_shared,now);
 case 122:return cp_projection_input_claim(&pi_shared,pi_session,pi_epoch,pi_revision,pi_client,now);
 case 123:return cp_projection_input_submit(&pi_shared,pi_session,pi_epoch,pi_revision,pi_client,pi_kind,(int32_t)pi_x,(int32_t)pi_y,now);
 case 124:return cp_projection_input_cancel(&pi_shared,pi_session,pi_epoch,pi_revision,pi_client,pi_leave,now);
 case 125:return cp_projection_input_owner_take(&pi_owner,&pi_shared,&pi_work,now);
 case 126:return cp_projection_input_owner_apply(&pi_owner,&pi_work,now);
 case 127:return cp_projection_input_owner_ack(&pi_owner,&pi_shared,&pi_work,pi_result,now);
 case 128:return cp_touch_input_step(&pi_owner.touch,now);
 case 129:cp_projection_input_owner_stop(&pi_owner,&pi_shared);return 0;
 case 130:pi_meta[0]=pi_owner.active;pi_meta[1]=pi_owner.suspended;pi_meta[2]=pi_owner.touch.down;pi_meta[3]=pi_owner.touch.count;pi_meta[4]=pi_owner.touch.cancel_pending;pi_meta[5]=pi_owner.touch.submitted;pi_meta[6]=pi_shared.client;pi_meta[7]=pi_shared.next_sequence;pi_meta[8]=pi_shared.last_sequence;pi_meta[9]=pi_shared.last_result;pi_meta[10]=pi_shared.write;pi_meta[11]=pi_shared.read;pi_meta[12]=pi_shared.cancel_serial;pi_meta[13]=pi_shared.ready;pi_meta[14]=sizeof pi_shared;pi_meta[15]=sizeof pi_owner;pi_meta[16]=sizeof pi_work;return 0;
 case 131:for(i=0;i<sizeof pi_owner;i++)if(((uint8_t*)&pi_owner)[i])return 0;return 1;
 case 132:cp_projection_input_owner_stop(&pi_owner,&pi_shared);cp_crypto_wipe(&pi_shared,sizeof pi_shared);pi_session=900;pi_epoch=71;pi_revision=1;pi_client=77;pi_kind=1;pi_x=100;pi_y=40;pi_leave=pi_result=0;return 0;
 case 133:return cp_projection_input_valid(&pi_shared,now);
 }return TouchRun(op);}
