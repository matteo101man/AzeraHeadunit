#define Run ClientRun
#include "projection-client-arm.c"
#undef Run
#include "ce-projection-bound.c"
CP_CE_PROJECTION_MATCH match;
uint32_t Run(uint32_t op){if(op==0)match=(CP_CE_PROJECTION_MATCH){900,71,1,800,480,0,0,800,480};if(op<10)return ClientRun(op);switch(op){
case 10:return cp_ce_projection_open_bound(&client,token,&match,now);
case 11:return cp_ce_projection_bound_message(&client,&match,message,0,lparam,now);
case 12:return cp_ce_projection_bound_refresh(&client,&match,now);
}return 99;}
