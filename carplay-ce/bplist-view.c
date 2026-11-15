/* SPDX-License-Identifier: GPL-3.0-or-later
 * Binary plist format based on LIVI bplist.rs; bounded borrowed validation. */
#include "bplist-view.h"
static void bpv_zero(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
static uint64_t bpv_be(const uint8_t*p,uint32_t n){uint64_t v=0;while(n--)v=(v<<8)|*p++;return v;}
void cp_bpv_stop(CP_BP_VIEW*c){if(c)bpv_zero(c,sizeof(*c));}
static uint32_t bpv_fail(CP_BP_VIEW*c,uint32_t r){cp_bpv_stop(c);return r;}
static uint32_t bpv_char(const CP_BP_VIEW*c,const CP_BPV_NODE*n,uint32_t i){return n->unit==1?c->data[n->payload+i]:((uint32_t)c->data[n->payload+i*2]<<8)|c->data[n->payload+i*2+1];}
static uint32_t bpv_equal(const CP_BP_VIEW*c,uint32_t a,uint32_t b){uint32_t i;const CP_BPV_NODE*x=&c->nodes[a],*y=&c->nodes[b];if(x->type!=CP_BP_STRING||y->type!=CP_BP_STRING||x->count!=y->count)return 0;for(i=0;i<x->count;i++)if(bpv_char(c,x,i)!=bpv_char(c,y,i))return 0;return 1;}
static uint32_t bpv_ref(const CP_BP_VIEW*c,const CP_BPV_NODE*n,uint32_t i){return (uint32_t)bpv_be(c->data+n->payload+i*c->ref_width,c->ref_width);}
static uint32_t bpv_node(CP_BP_VIEW*c,uint32_t id){CP_BPV_NODE*n=&c->nodes[id];uint32_t at=n->offset,marker=c->data[at++],kind=marker>>4,low=marker&15,i,size=0,refs=0;uint64_t count=low,v;
 if(kind==0){if(marker!=8&&marker!=9)return CP_BP_INVALID;n->type=CP_BP_BOOL;n->number=marker==9;}
 else if(kind==1){if(low>4)return CP_BP_INVALID;size=1u<<low;if(size>n->end-at)return CP_BP_INVALID;n->type=CP_BP_UINT;if(size==16&&bpv_be(c->data+at,8))return CP_BP_INVALID;n->number=bpv_be(c->data+at+(size==16?8:0),size==16?8:size);at+=size;}
 else if(kind==2||kind==3){if((kind==3&&low!=3)||(kind==2&&low!=2&&low!=3))return CP_BP_INVALID;size=1u<<low;if(size>n->end-at)return CP_BP_INVALID;n->type=CP_BP_REAL;n->unit=kind==3?size+16:size;n->number=bpv_be(c->data+at,size);at+=size;}
 else{
  if(kind!=4&&kind!=5&&kind!=6&&kind!=10&&kind!=13)return CP_BP_INVALID;
  if(low==15){if(at==n->end||(c->data[at]>>4)!=1||(c->data[at]&15)>4)return CP_BP_INVALID;size=1u<<(c->data[at++]&15);if(size>n->end-at)return CP_BP_INVALID;if(size==16&&bpv_be(c->data+at,8))return CP_BP_INVALID;count=bpv_be(c->data+at+(size==16?8:0),size==16?8:size);at+=size;}
  if(count>CP_BP_MAX)return CP_BP_LIMIT;n->count=(uint32_t)count;n->payload=at;
  if(kind==4){n->type=CP_BP_DATA;size=n->count;}
  else if(kind==5||kind==6){n->type=CP_BP_STRING;n->unit=kind==5?1:2;if(n->count>(n->end-at)/n->unit)return CP_BP_INVALID;size=n->count*n->unit;
   for(i=0;i<n->count;i++){uint32_t ch=bpv_char(c,n,i);if(n->unit==1){if(ch>127)return CP_BP_INVALID;}else if(ch>=0xd800&&ch<=0xdbff){if(++i==n->count)return CP_BP_INVALID;ch=bpv_char(c,n,i);if(ch<0xdc00||ch>0xdfff)return CP_BP_INVALID;}else if(ch>=0xdc00&&ch<=0xdfff)return CP_BP_INVALID;}
  }else{n->type=kind==10?CP_BP_ARRAY:CP_BP_DICT;if(n->count>CP_BP_OBJECTS/(kind==13?2u:1u))return CP_BP_LIMIT;refs=n->count*(kind==13?2u:1u);if(refs>(n->end-at)/c->ref_width)return CP_BP_INVALID;size=refs*c->ref_width;for(i=0;i<refs;i++){v=bpv_be(c->data+at+i*c->ref_width,c->ref_width);if(v>=c->objects)return CP_BP_INVALID;}}
  if(size>n->end-at)return CP_BP_INVALID;at+=size;
 }
 /* Object gaps may contain the standard fill marker only. */
 while(at<n->end)if(c->data[at++]!=15)return CP_BP_INVALID;return 0;
}
static uint32_t bpv_walk(CP_BP_VIEW*c,uint32_t id,uint32_t level){CP_BPV_NODE*n=&c->nodes[id];uint32_t i,j,child,refs,r,depth=1;if(level>=CP_BP_DEPTH)return CP_BP_LIMIT;if(c->colors[id]==1)return CP_BP_INVALID;if(c->colors[id]==2)return level+n->depth>CP_BP_DEPTH?CP_BP_LIMIT:0;c->colors[id]=1;
 if(n->type==CP_BP_ARRAY||n->type==CP_BP_DICT){refs=n->count*(n->type==CP_BP_DICT?2u:1u);for(i=0;i<refs;i++){child=bpv_ref(c,n,i);r=bpv_walk(c,child,level+1);if(r)return r;if(c->nodes[child].depth+1>depth)depth=c->nodes[child].depth+1;}
  if(n->type==CP_BP_DICT)for(i=0;i<n->count;i++){child=bpv_ref(c,n,i);if(c->nodes[child].type!=CP_BP_STRING)return CP_BP_INVALID;for(j=0;j<i;j++)if(bpv_equal(c,child,bpv_ref(c,n,j)))return CP_BP_INVALID;}
 }n->depth=depth;c->colors[id]=2;return 0;
}
uint32_t cp_bpv_open(CP_BP_VIEW*c,const uint8_t*p,uint32_t bytes){uint32_t i,j,ow,r,refs=0;uint64_t count,top,table,off;static const uint8_t magic[]="bplist00";if(!c)return CP_BP_INVALID;cp_bpv_stop(c);if(!p||bytes<40||bytes>CP_BP_MAX)return CP_BP_INVALID;
 for(i=0;i<8;i++)if(p[i]!=magic[i])return CP_BP_INVALID;for(i=bytes-32;i<bytes-26;i++)if(p[i])return CP_BP_INVALID;ow=p[bytes-26];c->ref_width=p[bytes-25];if(!ow||ow>8||!c->ref_width||c->ref_width>8)return bpv_fail(c,CP_BP_INVALID);
 count=bpv_be(p+bytes-24,8);top=bpv_be(p+bytes-16,8);table=bpv_be(p+bytes-8,8);if(!count||count>CP_BP_OBJECTS||top>=count||table<8||table>bytes-32||count*ow!=bytes-32-table)return bpv_fail(c,count>CP_BP_OBJECTS?CP_BP_LIMIT:CP_BP_INVALID);
 c->data=p;c->bytes=bytes;c->objects=(uint32_t)count;c->root=(uint32_t)top;c->table=(uint32_t)table;
 for(i=0;i<c->objects;i++){off=bpv_be(p+c->table+i*ow,ow);if(off<8||off>=table)return bpv_fail(c,CP_BP_INVALID);c->nodes[i].offset=(uint32_t)off;c->nodes[i].end=c->table;}
 for(i=0;i<c->objects;i++){for(j=0;j<c->objects;j++)if(i!=j){if(c->nodes[j].offset==c->nodes[i].offset)return bpv_fail(c,CP_BP_INVALID);if(c->nodes[j].offset>c->nodes[i].offset&&c->nodes[j].offset<c->nodes[i].end)c->nodes[i].end=c->nodes[j].offset;}r=bpv_node(c,i);if(r)return bpv_fail(c,r);if(c->nodes[i].type==CP_BP_ARRAY||c->nodes[i].type==CP_BP_DICT){refs+=c->nodes[i].count*(c->nodes[i].type==CP_BP_DICT?2u:1u);if(refs>CP_BP_OBJECTS)return bpv_fail(c,CP_BP_LIMIT);}}
 for(i=0;i<c->objects;i++){r=bpv_walk(c,i,0);if(r)return bpv_fail(c,r);}return 0;
}
uint32_t cp_bpv_item(const CP_BP_VIEW*c,uint32_t id,uint32_t index,uint32_t*out){const CP_BPV_NODE*n;if(out)*out=0;if(!c||!c->data||!out||id>=c->objects)return CP_BP_INVALID;n=&c->nodes[id];if((n->type!=CP_BP_ARRAY&&n->type!=CP_BP_DICT)||index>=n->count*(n->type==CP_BP_DICT?2u:1u))return CP_BP_INVALID;*out=bpv_ref(c,n,index);return 0;}
uint32_t cp_bpv_find(const CP_BP_VIEW*c,uint32_t id,const char*key,uint32_t*out){uint32_t i,j,k;const CP_BPV_NODE*n,*s;if(out)*out=0;if(!c||!c->data||!key||!out||id>=c->objects||c->nodes[id].type!=CP_BP_DICT)return CP_BP_INVALID;n=&c->nodes[id];for(i=0;i<n->count;i++){k=bpv_ref(c,n,i);s=&c->nodes[k];for(j=0;j<s->count&&key[j]&&bpv_char(c,s,j)==(uint8_t)key[j];j++);if(j==s->count&&!key[j]){*out=bpv_ref(c,n,n->count+i);return 0;}}return CP_BPV_MISSING;}
uint32_t cp_bpv_ascii(const CP_BP_VIEW*c,uint32_t id,uint8_t*out,uint32_t cap,uint32_t*bytes){const CP_BPV_NODE*n;uint32_t i,ch;if(bytes)*bytes=0;if(out)bpv_zero(out,cap);if(!c||!c->data||!out||!bytes||id>=c->objects||c->nodes[id].type!=CP_BP_STRING)return CP_BP_INVALID;n=&c->nodes[id];if(n->count>cap)return CP_BP_LIMIT;for(i=0;i<n->count;i++){ch=bpv_char(c,n,i);if(ch>127){bpv_zero(out,cap);return CP_BP_INVALID;}out[i]=(uint8_t)ch;}*bytes=n->count;return 0;}
uint32_t cp_bpv_uint(const CP_BP_VIEW*c,uint32_t id,uint64_t*out){const CP_BPV_NODE*n;uint64_t v,m,mask;int32_t exponent;uint32_t bits;if(out)*out=0;if(!c||!c->data||!out||id>=c->objects)return CP_BP_INVALID;n=&c->nodes[id];if(n->type==CP_BP_UINT){*out=n->number;return 0;}if(n->type!=CP_BP_REAL||(n->unit!=4&&n->unit!=8))return CP_BP_INVALID;v=n->number;bits=n->unit==4?23:52;if(v>>(bits+(n->unit==4?8:11)))return CP_BP_INVALID;exponent=(int32_t)((v>>bits)&(n->unit==4?255u:2047u))-(n->unit==4?127:1023);mask=((uint64_t)1<<bits)-1;m=v&mask;if(exponent<0)return !v?0:CP_BP_INVALID;if(exponent>63)return CP_BP_INVALID;m|=(uint64_t)1<<bits;if(exponent>=(int32_t)bits)*out=m<<(exponent-bits);else{mask=((uint64_t)1<<(bits-exponent))-1;if(m&mask)return CP_BP_INVALID;*out=m>>(bits-exponent);}return 0;}
