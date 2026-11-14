#ifndef AZERA_FILE_TRANSFER_H
#define AZERA_FILE_TRANSFER_H
#include "bridge_protocol.h"
/* Application envelope inside AB_TEXT; compatible with existing bridge/USB.
 * Each message is printable ASCII, <=192 bytes. Hex fields are exactly 8 digits.
 * B id size crc name | D id offset hex-data | E id | C id
 * A id next-offset is a volatile write acknowledgement; R id result is terminal.
 * Files become visible only when the destination's commit callback succeeds. */
#define AF_LIMIT (64u*1024u*1024u)
#define AF_CHUNK 64
#define AF_NAME 64
enum {AF_OK=0,AF_FORMAT=1,AF_BUSY=2,AF_IO=3,AF_ORDER=4,AF_SIZE=5,
      AF_CRC=6,AF_CANCELLED=7,AF_NOT_ENABLED=8};
enum {AF_IDLE=0,AF_RECEIVING=1,AF_COMPLETE=2,AF_FAILED=3};
typedef struct {
 void*context;
 int (*begin)(void*,uint32_t,const char*,uint32_t);
 int (*write)(void*,const uint8_t*,unsigned);
 int (*commit)(void*);
 void (*abort)(void*);
} AFOps;
typedef struct {
 uint32_t state,id,size,expected_crc,offset,crc,result,last_offset;
 unsigned last_size;uint8_t last[AF_CHUNK];char name[AF_NAME+1];
} AFReceiver;
static int af_digit(char c){return c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:-1;}
static void af_hex(char*out,uint32_t v){unsigned i;for(i=0;i<8;i++)out[i]="0123456789ABCDEF"[(v>>(28-4*i))&15];}
static int af_number(const char*p,uint32_t*out){unsigned i;uint32_t v=0;for(i=0;i<8;i++){int d=af_digit(p[i]);if(d<0)return 0;v=(v<<4)|(unsigned)d;}*out=v;return 1;}
static uint32_t af_crc_update(uint32_t c,const uint8_t*p,unsigned n){unsigned i,k;for(i=0;i<n;i++){c^=p[i];for(k=0;k<8;k++)c=(c>>1)^(0xedb88320u&(0u-(c&1)));}return c;}
static int af_name_valid(const char*p,unsigned n){unsigned i;if(!n||n>AF_NAME)return 0;
 if(!((p[0]>='A'&&p[0]<='Z')||(p[0]>='a'&&p[0]<='z')||(p[0]>='0'&&p[0]<='9')))return 0;
 for(i=0;i<n;i++){char c=p[i];if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='.'||c=='_'||c=='-'||c==' '))return 0;}
 return p[n-1]!=' '&&p[n-1]!='.';
}
static unsigned af_reply(char*out,char type,uint32_t id,uint32_t value){
 ab_copy(out,"AZF1 ",5);out[5]=type;out[6]=' ';af_hex(out+7,id);out[15]=' ';af_hex(out+16,value);out[24]=0;return 24;
}
static unsigned af_begin(char*out,uint32_t id,uint32_t size,uint32_t crc,const char*name,unsigned n){
 if(!id||size>AF_LIMIT||!af_name_valid(name,n))return 0;
 af_reply(out,'B',id,size);out[24]=' ';af_hex(out+25,crc);out[33]=' ';ab_copy(out+34,name,n);out[34+n]=0;return 34+n;
}
static unsigned af_data(char*out,uint32_t id,uint32_t offset,const uint8_t*data,unsigned n){unsigned i;
 if(!id||!n||n>AF_CHUNK)return 0;af_reply(out,'D',id,offset);out[24]=' ';
 for(i=0;i<n;i++){out[25+2*i]="0123456789ABCDEF"[data[i]>>4];out[26+2*i]="0123456789ABCDEF"[data[i]&15];}
 out[25+2*n]=0;return 25+2*n;
}
static unsigned af_end(char*out,char op,uint32_t id){if(!id||(op!='E'&&op!='C'))return 0;ab_copy(out,"AZF1 ",5);out[5]=op;out[6]=' ';af_hex(out+7,id);out[15]=0;return 15;}
static void af_disconnect(AFReceiver*r,const AFOps*ops){if(r->state==AF_RECEIVING)ops->abort(ops->context);ab_zero(r,sizeof(*r));}
static unsigned af_fail(AFReceiver*r,const AFOps*ops,uint32_t error,char*out){
 ops->abort(ops->context);r->state=AF_FAILED;r->result=error;return af_reply(out,'R',r->id,error);
}
static unsigned af_receive(AFReceiver*r,const AFOps*ops,int enabled,const char*p,unsigned n,char*out){
 uint32_t id=0,a=0,b=0;unsigned i,count;uint8_t data[AF_CHUNK];char op;
 if(n<15||n>AB_MESSAGE||p[0]!='A'||p[1]!='Z'||p[2]!='F'||p[3]!='1'||p[4]!=' '||p[6]!=' '||!af_number(p+7,&id)||!id)return af_reply(out,'R',0,AF_FORMAT);
 op=p[5];
 if(op=='B'){
  if(n<35||p[15]!=' '||p[24]!=' '||p[33]!=' '||!af_number(p+16,&a)||!af_number(p+25,&b)||!af_name_valid(p+34,n-34))return af_reply(out,'R',id,AF_FORMAT);
  if(!enabled)return af_reply(out,'R',id,AF_NOT_ENABLED);
  if(a>AF_LIMIT)return af_reply(out,'R',id,AF_SIZE);
  if(r->state==AF_RECEIVING){
   if(r->id!=id||r->size!=a||r->expected_crc!=b)return af_reply(out,'R',id,AF_BUSY);
   for(i=0;i<n-34;i++)if(r->name[i]!=p[34+i])return af_reply(out,'R',id,AF_BUSY);
   if(r->name[n-34])return af_reply(out,'R',id,AF_BUSY);
   return af_reply(out,'A',id,r->offset);
  }
  /* Do not silently reinterpret a terminal ID as a new transfer. */
  if(r->state!=AF_IDLE&&r->id==id){
   if(r->size!=a||r->expected_crc!=b)return af_reply(out,'R',id,AF_ORDER);
   for(i=0;i<n-34;i++)if(r->name[i]!=p[34+i])return af_reply(out,'R',id,AF_ORDER);
   if(r->name[n-34])return af_reply(out,'R',id,AF_ORDER);
   return af_reply(out,'R',id,r->state==AF_COMPLETE?AF_OK:r->result);
  }
  ab_zero(r,sizeof(*r));r->id=id;r->size=a;r->expected_crc=b;r->crc=0xffffffffu;
  ab_copy(r->name,p+34,n-34);r->name[n-34]=0;
  if(!ops->begin(ops->context,id,r->name,a)){r->state=AF_FAILED;r->result=AF_IO;return af_reply(out,'R',id,AF_IO);}
  r->state=AF_RECEIVING;return af_reply(out,'A',id,0);
 }
 if(id!=r->id||r->state==AF_IDLE)return af_reply(out,'R',id,AF_ORDER);
 if(op=='E'&&n==15&&r->state==AF_COMPLETE)return af_reply(out,'R',id,AF_OK);
 if(r->state!=AF_RECEIVING)return af_reply(out,'R',id,r->state==AF_FAILED?r->result:AF_ORDER);
 if(!enabled)return af_fail(r,ops,AF_NOT_ENABLED,out);
 if(op=='C'&&n==15)return af_fail(r,ops,AF_CANCELLED,out);
 if(op=='E'&&n==15){
  if(r->offset!=r->size)return af_fail(r,ops,AF_SIZE,out);
  if((~r->crc)!=r->expected_crc)return af_fail(r,ops,AF_CRC,out);
  if(!ops->commit(ops->context))return af_fail(r,ops,AF_IO,out);
  r->state=AF_COMPLETE;r->result=AF_OK;return af_reply(out,'R',id,AF_OK);
 }
 if(op!='D'||n<27||p[15]!=' '||p[24]!=' '||!af_number(p+16,&a)||(n-25)%2)return af_reply(out,'R',id,AF_FORMAT);
 count=(n-25)/2;if(count>AF_CHUNK)return af_reply(out,'R',id,AF_SIZE);
 for(i=0;i<count;i++){int hi=af_digit(p[25+2*i]),lo=af_digit(p[26+2*i]);if(hi<0||lo<0)return af_reply(out,'R',id,AF_FORMAT);data[i]=(uint8_t)(hi*16+lo);}
 if(r->last_size&&a==r->last_offset&&count==r->last_size){
  for(i=0;i<count;i++)if(r->last[i]!=data[i])return af_reply(out,'R',id,AF_ORDER);
  return af_reply(out,'A',id,r->offset);
 }
 if(a!=r->offset)return af_reply(out,'R',id,AF_ORDER);
 if(count>r->size-r->offset)return af_fail(r,ops,AF_SIZE,out);
 if(!ops->write(ops->context,data,count))return af_fail(r,ops,AF_IO,out);
 r->last_offset=r->offset;r->last_size=count;ab_copy(r->last,data,count);
 r->crc=af_crc_update(r->crc,data,count);r->offset+=count;
 return af_reply(out,'A',id,r->offset);
}
#endif
