/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)
 * CE MAC validation and epoch-scoped CDC notification state, 2026. */
#include "ncm-link.h"
static void nl_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
static uint32_t nl16(const uint8_t*p){return p[0]|(uint32_t)p[1]<<8;}
static uint32_t nl32(const uint8_t*p){return nl16(p)|nl16(p+2)<<16;}
static uint32_t nl_inc(uint32_t n){return n==0xffffffffu?n:n+1;}
uint32_t cp_ncm_mac_bytes(const uint8_t*p,uint32_t n,uint8_t*out){uint32_t i,any=0;
 if(!out)return CP_LINK_INVALID;nl_zero(out,6);if(!p||n!=6||(p[0]&1))return CP_LINK_INVALID;
 for(i=0;i<6;i++)any|=p[i];if(!any)return CP_LINK_INVALID;for(i=0;i<6;i++)out[i]=p[i];return CP_LINK_OK;
}
uint32_t cp_ncm_language(const uint8_t*p,uint32_t n,uint32_t*out){uint32_t i,j,first,chosen;
 if(!out)return CP_LINK_INVALID;*out=0;
 if(!p||n<4||n>254||n%2||p[0]!=n||p[1]!=3)return CP_LINK_INVALID;
 first=nl16(p+2);if(!first)return CP_LINK_INVALID;chosen=first;
 for(i=2;i<n;i+=2){uint32_t lang=nl16(p+i);if(!lang)return CP_LINK_INVALID;
  for(j=2;j<i;j+=2)if(nl16(p+j)==lang)return CP_LINK_INVALID;
  if(lang==0x0409)chosen=lang;
 }*out=chosen;return CP_LINK_OK;
}
static uint32_t nl_hex(uint8_t c){if(c>='0'&&c<='9')return c-'0';if(c>='A'&&c<='F')return c-'A'+10;if(c>='a'&&c<='f')return c-'a'+10;return 16;}
uint32_t cp_ncm_mac_string(const uint8_t*p,uint32_t n,uint8_t*out){uint8_t mac[6];uint32_t i,hi,lo;
 if(!out)return CP_LINK_INVALID;nl_zero(out,6);
 if(!p||(n!=26&&n!=28)||p[0]!=n||p[1]!=3||(n==28&&(p[26]||p[27])))return CP_LINK_INVALID;
 for(i=0;i<6;i++){hi=nl_hex(p[2+i*4]);lo=nl_hex(p[4+i*4]);if(p[3+i*4]||p[5+i*4]||hi>15||lo>15)return CP_LINK_INVALID;mac[i]=(uint8_t)(hi*16+lo);}
 return cp_ncm_mac_bytes(mac,6,out);
}
static void nl_unknown(CP_NCM_LINK*s){s->have=0;s->need=8;s->partial_start=0;s->link_known=s->connected=s->speed_known=s->down_bps=s->up_bps=0;s->errors=nl_inc(s->errors);nl_zero(s->bytes,16);}
uint32_t cp_ncm_link_reset(CP_NCM_LINK*s,uint32_t control,uint32_t epoch){
 if(!s||control>255||!epoch)return CP_LINK_INVALID;nl_zero(s,sizeof *s);s->control=control;s->epoch=epoch;s->need=8;return CP_LINK_OK;
}
uint32_t cp_ncm_link_tick(CP_NCM_LINK*s,uint32_t epoch,uint32_t now){
 if(!s||!s->epoch||s->control>255)return CP_LINK_INVALID;if(epoch!=s->epoch)return CP_LINK_STALE;
 if((s->need!=8&&s->need>16)||s->need<8||s->have>=s->need){nl_unknown(s);return CP_LINK_INVALID;}
 if(s->have&&(uint32_t)(now-s->partial_start)>=1000){nl_unknown(s);return CP_LINK_INVALID;}return CP_LINK_OK;
}
uint32_t cp_ncm_link_feed(CP_NCM_LINK*s,uint32_t epoch,const uint8_t*p,uint32_t n,uint32_t now){CP_NCM_LINK v;uint32_t i,r,complete=0,ignored=0;
 if(!s||(!p&&n)||n>1024)return CP_LINK_INVALID;r=cp_ncm_link_tick(s,epoch,now);if(r)return r;
 if(!n)return CP_LINK_IGNORED;v=*s;
 for(i=0;i<n;i++){
  if(!v.have)v.partial_start=now;v.bytes[v.have++]=p[i];
  if(v.have==8){uint32_t payload=nl16(v.bytes+6),value=nl16(v.bytes+2);
   if(v.bytes[0]!=0xa1||nl16(v.bytes+4)!=v.control||payload>8||
    (v.bytes[1]==0&&(payload||value>1))||(v.bytes[1]==0x2a&&(payload!=8||value))){nl_unknown(s);return CP_LINK_INVALID;}
   v.need=8+payload;
  }
  if(v.have==v.need){
   if(v.bytes[1]==0){v.link_known=1;v.connected=nl16(v.bytes+2);if(!v.connected)v.speed_known=v.down_bps=v.up_bps=0;v.events=nl_inc(v.events);complete=1;}
   else if(v.bytes[1]==0x2a){v.down_bps=nl32(v.bytes+8);v.up_bps=nl32(v.bytes+12);v.speed_known=v.down_bps&&v.up_bps;v.events=nl_inc(v.events);complete=1;}
   else{v.ignored=nl_inc(v.ignored);ignored=1;}
   v.have=0;v.need=8;v.partial_start=0;nl_zero(v.bytes,16);
  }
 }*s=v;return complete?CP_LINK_OK:ignored?CP_LINK_IGNORED:CP_LINK_PARTIAL;
}
