#define ENROLL_ENTRY EnrollmentBaseRun
#include "enrollment-channel-arm.c"
#undef ENROLL_ENTRY
#include "app-channel.h"
CP_APP_CONTROL app_policy;CP_APP_CHANNEL app_binding;uint32_t app_sequence=1,app_meta[12];
uint32_t Run(uint32_t op){uint32_t r;CP_SETUP_CONFIG cfg;static const uint8_t code[]="3939";
 if(op==2){r=EnrollmentBaseRun(op);cp_app_channel_stop(&app_binding);cp_app_stop(&app_policy);app_sequence=1;return r;}
 if(op==1){r=EnrollmentBaseRun(op);if(app_binding.active)cp_app_channel_sync(&app_binding,store.count,now);return r;}
 switch(op){
 case 40:if(cp_app_begin(&app_policy,91,now))return 1;cp_app_update(&app_policy,CP_APP_WAITING,store.count,epoch,0,0,1);cfg=(CP_SETUP_CONFIG){&store.identity,code,4,setup_random,save_phone,&store};return cp_app_channel_bind(&app_binding,&app_policy,&connection.protocol,epoch,&cfg);
 case 41:return cp_app_request(&app_policy,app_policy.session,app_policy.revision,app_sequence++,CP_APP_OPEN,0,now);
 case 42:return cp_app_channel_sync(&app_binding,store.count,now);
 case 43:return cp_app_channel_stop(&app_binding);
 case 44:app_meta[0]=app_policy.state;app_meta[1]=app_policy.window_until;app_meta[2]=app_policy.attempts;app_meta[3]=app_policy.busy;app_meta[4]=app_policy.capable;app_meta[5]=app_policy.trusted;app_meta[6]=app_policy.error;app_meta[7]=app_binding.active;app_meta[8]=connection.protocol.enrollment_opened;app_meta[9]=setup_random_calls;app_meta[10]=save_calls;app_meta[11]=sizeof(app_binding);return 0;
 case 45:return cp_app_request(&app_policy,app_policy.session,app_policy.revision,app_sequence++,CP_APP_CANCEL,0,now);
 case 46:return cp_app_rebind(&app_policy,92,now);
 }
 return EnrollmentBaseRun(op);
}
