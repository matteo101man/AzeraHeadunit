/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)
 * Bounded configuration/CDC discovery for CE; no interface-order inference. */
#include "ncm-discovery.h"
typedef struct{
 const uint8_t*d;uint32_t endpoints,mask,flags,slave,capabilities,frame,mac,cdc,version;
 uint8_t notify[7],in[7],out[7];
} NF_INTERFACE;
static uint32_t nf16(const uint8_t*p){return p[0]|(uint32_t)p[1]<<8;}
static void nf_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
static void nf_copy(uint8_t*d,const uint8_t*s){uint32_t i;for(i=0;i<7;i++)d[i]=s[i];}
static int nf_bulk(const uint8_t*p){uint32_t n=nf16(p+4);return p[3]==2&&(n==8||n==16||n==32||n==64||n==512);}
static int nf_notify(const uint8_t*p){uint32_t n=nf16(p+4);return p[3]==3&&(p[2]&128)&&
 (n&0x7ff)>=8&&(n&0x7ff)<=1024&&!(n&0xe000)&&(n&0x1800)!=0x1800&&p[6];}
uint32_t cp_ncm_find(const uint8_t*p,uint32_t n,uint32_t config,uint32_t control_hint,uint32_t alt_hint,CP_NCM_FUNCTION*out){
 NF_INTERFACE records[64],*current=0,*c,*data,*idle;CP_NCM_FUNCTION found;uint32_t bits[8]={0},count=0,unique=0,pos,len,type,i,j,functions=0,eligible=0,flag;
 if(!out)return CP_FIND_INVALID;nf_zero(out,sizeof *out);nf_zero(&found,sizeof found);
 if(!p||n<9||n>4096||p[0]!=9||p[1]!=2||nf16(p+2)!=n||!config||config>255||p[5]!=config||
  (control_hint!=CP_NCM_ANY&&control_hint>255)||(alt_hint!=CP_NCM_ANY&&(!alt_hint||alt_hint>255)))return CP_FIND_INVALID;
 nf_zero(records,sizeof records);
 for(pos=9;pos<n;pos+=len){
  if(n-pos<2)return CP_FIND_INVALID;len=p[pos];type=p[pos+1];if(len<2||len>n-pos)return CP_FIND_INVALID;
  if(type==2)return CP_FIND_INVALID;
  if(type==4){
   if(len!=9||count==64)return CP_FIND_INVALID;
   if(current&&current->endpoints!=current->d[4])return CP_FIND_INVALID;
   for(i=0;i<count;i++)if(records[i].d[2]==p[pos+2]&&records[i].d[3]==p[pos+3])return CP_FIND_INVALID;
   current=records+count++;current->d=p+pos;flag=1u<<(p[pos+2]&31);
   if(!(bits[p[pos+2]>>5]&flag)){bits[p[pos+2]>>5]|=flag;unique++;}
  }else if(type==5){const uint8_t*e=p+pos;uint32_t ep;
   if(!current||len<7||!(e[2]&15)||(e[2]&0x70))return CP_FIND_INVALID;
   ep=(e[2]&15)+((e[2]&128)?16:0);flag=1u<<ep;
   if(current->mask&flag)return CP_FIND_INVALID;current->mask|=flag;current->endpoints++;
   if(len==7&&nf_bulk(e))nf_copy((e[2]&128)?current->in:current->out,e);
   if(len==7&&nf_notify(e))nf_copy(current->notify,e);
  }else if(type==0x24&&current&&current->d[5]==2&&current->d[6]==13&&current->d[3]==0){
   const uint8_t*f=p+pos;if(len<3)return CP_FIND_INVALID;flag=0;
   if(f[2]==0){if(len!=5)return CP_FIND_INVALID;flag=1;current->cdc=nf16(f+3);}
   else if(f[2]==6){if(len!=5||f[3]!=current->d[2]||f[4]==f[3])return CP_FIND_INVALID;flag=2;current->slave=f[4];}
   else if(f[2]==15){if(len!=13)return CP_FIND_INVALID;flag=4;current->frame=nf16(f+8);current->mac=f[3];}
   else if(f[2]==26){if(len!=6)return CP_FIND_INVALID;flag=8;current->version=nf16(f+3);current->capabilities=f[5];}
   if(flag&&current->flags&flag)return CP_FIND_INVALID;current->flags|=flag;
  }
 }
 if(!count||!current||current->endpoints!=current->d[4]||unique!=p[4])return CP_FIND_INVALID;
 /* Every interface must have a zero alternate, even if records are reordered. */
 for(i=0;i<count;i++){for(j=0;j<count;j++)if(records[j].d[2]==records[i].d[2]&&!records[j].d[3])break;if(j==count)return CP_FIND_INVALID;}
 for(i=0;i<count;i++){
  c=records+i;if(c->d[5]!=2||c->d[6]!=13||c->d[3]||(control_hint!=CP_NCM_ANY&&c->d[2]!=control_hint))continue;
  if(c->flags!=15||c->frame<14||c->frame>32740)return CP_FIND_INVALID;
  for(j=0;j<count;j++)if(records+j!=c&&records[j].d[5]==2&&records[j].d[6]==13&&!records[j].d[3]&&
   (records[j].flags&2)&&records[j].slave==c->slave)return CP_FIND_INVALID;
  if(c->d[7]>1||c->cdc<0x0110||(c->version!=0x0100&&c->version!=0x0110)||
   c->endpoints>1||(c->endpoints==1&&!c->notify[0]))return CP_FIND_UNSUPPORTED;
  idle=0;for(j=0;j<count;j++)if(records[j].d[2]==c->slave&&!records[j].d[3]){idle=records+j;break;}
  if(!idle||idle->d[5]!=10||idle->d[6]||idle->d[7]>1||idle->endpoints)return CP_FIND_INVALID;
  eligible=0;data=0;
  for(j=0;j<count;j++){NF_INTERFACE*d=records+j;
   if(d->d[2]==c->slave&&d->d[3]&&d->d[5]==10&&!d->d[6]&&d->d[7]<=1&&d->endpoints==2&&d->in[0]&&d->out[0]&&
    (alt_hint==CP_NCM_ANY||d->d[3]==alt_hint)){data=d;eligible++;}
  }
  if(eligible>1)return CP_FIND_AMBIGUOUS;if(!data)continue;
  /* Endpoint addresses cannot collide with another active zero alternate. */
  for(j=0;j<count;j++)if(records[j].d[2]!=data->d[2]&&!records[j].d[3]&&(records[j].mask&data->mask))return CP_FIND_INVALID;
  for(j=0;j<count;j++)if(records[j].d[2]!=c->d[2]&&!records[j].d[3]&&(records[j].mask&c->mask))return CP_FIND_INVALID;
  if(++functions>1)return CP_FIND_AMBIGUOUS;
  found.control=c->d[2];found.data=data->d[2];found.alt=data->d[3];found.capabilities=c->capabilities;found.frame_max=c->frame;
  found.mac_string=c->mac;found.control_protocol=c->d[7];found.data_protocol=data->d[7];
  nf_copy(found.notify,c->notify);nf_copy(found.in,data->in);nf_copy(found.out,data->out);
 }
 if(!functions)return CP_FIND_MISSING;*out=found;return CP_FIND_OK;
}
