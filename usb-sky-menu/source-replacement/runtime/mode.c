#include "mode.h"
void gm_mode_reset(GM_MODE*m){m->selected=-1;m->acc=m->restart=m->previous_power=m->power=m->authority=0;}
void gm_mode_set_authority(GM_MODE*m,const GM_MODE_PORT*p,GM_U32 value){m->authority=value;if(p->authority)p->authority(p->context,value);}
/* 10224C: only modes 1 and 6 receive the source argument. */
int gm_mode_start(GM_MODE*m,const GM_MODE_PORT*p,GM_U32 mode,int argument){
 switch(mode){
 case GM_MODE_RADIO:case GM_MODE_XM:return p->start(p->context,mode,argument);
 case GM_MODE_IPOD:case GM_MODE_CD:case GM_MODE_AUX:case GM_MODE_USB:case GM_MODE_TMU:return p->start(p->context,mode,GM_MODE_NO_ARGUMENT);
 case GM_MODE_LOCAL:gm_mode_set_authority(m,p,GM_MODE_LOCAL);return GM_MODE_LOCAL;
 default:return 0;
 }
}
/* 102374: CD ends cover 9..0B and USB 13..16; local mode releases authority. */
void gm_mode_end(GM_MODE*m,const GM_MODE_PORT*p,GM_U32 mode,GM_U32 handoff){
 if(mode==GM_MODE_RADIO||mode==GM_MODE_IPOD||mode==GM_MODE_XM||mode==GM_MODE_AUX||mode==GM_MODE_TMU)p->end(p->context,mode,handoff);
 else if(mode>=9&&mode<=0x0b)p->end(p->context,GM_MODE_CD,handoff);
 else if(mode>=0x13&&mode<=0x16)p->end(p->context,GM_MODE_USB,handoff);
 else if(mode==GM_MODE_LOCAL)gm_mode_set_authority(m,p,0);
}
/* 102B4C: end current authority with handoff=(new!=0), then start new. */
int gm_mode_switch(GM_MODE*m,const GM_MODE_PORT*p,GM_U32 mode,int argument){
 gm_mode_end(m,p,m->authority,mode!=0);return gm_mode_start(m,p,mode,argument);
}
/* 102F5C source to mode table. */
int gm_mode_dispatch(GM_MODE*m,const GM_MODE_PORT*p,GM_U32 source){int result=-1;
 if(source>=0x70&&source<=0x83)result=gm_mode_switch(m,p,GM_MODE_RADIO,(int)source);
 if(source==0xa5)return gm_mode_switch(m,p,GM_MODE_IPOD,-1);
 if(source==0x42)return gm_mode_switch(m,p,GM_MODE_TMU,-1);
 if(source>=0x90&&source<=0x93)return gm_mode_switch(m,p,GM_MODE_XM,(int)source);
 if(source==0xa1||source==0xa2)return gm_mode_switch(m,p,GM_MODE_CD,-1);
 if(source==0xad)return gm_mode_switch(m,p,GM_MODE_USB,-1);
 if(source>=0xc0&&source<=0xc3)return gm_mode_switch(m,p,GM_MODE_AUX,-1);
 if(source==0xc9)return gm_mode_switch(m,p,GM_MODE_LOCAL,-1);
 return result;
}
/* 102800: states 0..4 only; previous changes only on an actual transition. */
void gm_mode_power(GM_MODE*m,GM_U32 power){if(power<5&&power!=m->power){m->previous_power=m->power;m->power=power;}}
/* 10302C. Power changes before dispatch and is not rolled back on failure. */
int gm_mode_source_on(GM_MODE*m,const GM_MODE_PORT*p,GM_U32 source){int result=-1,old;
 if((int)m->acc<2)m->acc=2;
 if(!((source>=0x71&&source<=0xc9)||source==0x42))return -1;
 gm_mode_power(m,1);
 if((int)source==m->selected){
  if(m->restart==1){m->restart=0;result=gm_mode_dispatch(m,p,source);
   if(result>0){old=m->selected;m->selected=(int)source;if(source==0xc9)return GM_MODE_LOCAL;
    p->send(p->context,4,source);if(old<0)p->refresh(p->context);}
  }
  if(source==0xc9)return -1;
  p->send(p->context,4,source);return result;
 }
 result=gm_mode_dispatch(m,p,source);if(result<=0)return result;
 old=m->selected;m->selected=(int)source;if(source==0xc9)return GM_MODE_LOCAL;
 p->send(p->context,4,source);if(old<0)p->refresh(p->context);return result;
}
/* 102D08: backup, ModeEnd(0), then E0:01 source70. */
int gm_mode_acc_off(GM_MODE*m,const GM_MODE_PORT*p){
 m->acc=1;if(p->backup)p->backup(p->context);gm_mode_switch(m,p,0,-1);p->send(p->context,1,0x70);return 0x64;
}
/* 102D90 with data bytes d0/d1. */
int gm_mode_power_off(GM_MODE*m,const GM_MODE_PORT*p,GM_U32 d0,GM_U32 d1){int result=0x28;
 if(d1==1){gm_mode_switch(m,p,0,-1);m->selected=0;m->restart=1;gm_mode_power(m,4);result=0x67;}
 else{
  if(m->selected>0){gm_mode_switch(m,p,0,-1);m->selected=0;}
  else if(m->selected<0)p->refresh(p->context);
  if(d0==0){if(m->power!=2){if(p->lcd_save)p->lcd_save(p->context,1);gm_mode_power(m,2);result=0x66;}}
  else if(d0<0xff){gm_mode_power(m,3);result=0x68;}
 }
 p->send(p->context,5,0x70);return result;
}
GM_U32 gm_mode_receive(GM_MODE*m,const GM_MODE_PORT*p,const GM_U8*q,GM_U32 n,int*out){
 if(!q||!out||n<3||n>GM_MAX_PACKET||n!=(GM_U32)q[1]+2)return GM_INVALID;
 if(q[0]!=0xe0)return GM_UNAVAILABLE;
 if(q[2]==0x14){if(n<4)return GM_INVALID;*out=gm_mode_source_on(m,p,q[3]);return GM_OK;}
 if(q[2]==0x15){if(n<5)return GM_INVALID;*out=gm_mode_power_off(m,p,q[3],q[4]);return GM_OK;}
 if(q[2]==0x11){*out=gm_mode_acc_off(m,p);return GM_OK;}
 return GM_UNAVAILABLE;
}
