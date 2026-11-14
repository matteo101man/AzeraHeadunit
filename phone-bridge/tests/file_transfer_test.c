#include "../shared/file_transfer.h"
static AFReceiver rx;
static uint8_t saved[512];static unsigned used,begins,writes,commits,aborts,fault;
static char message[193],answer[193];
static int begin(void*c,uint32_t id,const char*name,uint32_t size){(void)c;(void)id;(void)name;(void)size;begins++;used=0;return fault!=1;}
static int write_data(void*c,const uint8_t*p,unsigned n){(void)c;writes++;if(fault==2||used+n>sizeof saved)return 0;ab_copy(saved+used,p,n);used+=n;return 1;}
static int commit(void*c){(void)c;commits++;return fault!=3;}
static void abort_data(void*c){(void)c;aborts++;used=0;}
static AFOps ops={0,begin,write_data,commit,abort_data};
static uint32_t reply_value(void){uint32_t v=0;af_number(answer+16,&v);return v;}
static void reset(void){ab_zero(&rx,sizeof rx);used=begins=writes=commits=aborts=fault=0;}
#define CHECK(x) do{if(!(x))return __LINE__;}while(0)
static unsigned start(unsigned id,unsigned size,unsigned crc){unsigned n=af_begin(message,id,size,crc,"song.mp3",8);return af_receive(&rx,&ops,1,message,n,answer);}
static void chunk(unsigned id,unsigned offset,const uint8_t*p,unsigned n){unsigned len=af_data(message,id,offset,p,n);af_receive(&rx,&ops,1,message,len,answer);}
static void end(unsigned id){unsigned n=af_end(message,'E',id);af_receive(&rx,&ops,1,message,n,answer);}
int Test(unsigned which){unsigned i,n,len;uint8_t data[130];char copy[193];reset();for(i=0;i<sizeof data;i++)data[i]=(uint8_t)i;
 switch(which){
 case 0: /* Multi-chunk file plus exactly-once commit and terminal retry. */
  CHECK(start(7,130,ab_crc(data,130))==24&&answer[5]=='A'&&!reply_value());
  for(i=0;i<130;i+=64){len=130-i;if(len>64)len=64;chunk(7,i,data+i,len);CHECK(answer[5]=='A'&&reply_value()==i+len);}
  CHECK(used==130&&rx.offset==130&&!commits);for(i=0;i<130;i++)CHECK(saved[i]==data[i]);
  end(7);CHECK(answer[5]=='R'&&!reply_value()&&rx.state==AF_COMPLETE&&commits==1);
  end(7);CHECK(!reply_value()&&commits==1);break;
 case 1:start(1,0,0);end(1);CHECK(rx.state==AF_COMPLETE&&commits==1&&writes==0);break;
 case 2:start(1,2,0);chunk(1,0,data,2);end(1);CHECK(reply_value()==AF_CRC&&!commits&&aborts==1&&used==0);break;
 case 3:start(1,3,ab_crc(data,3));chunk(1,0,data,2);end(1);CHECK(reply_value()==AF_SIZE&&aborts==1&&!commits);break;
 case 4:fault=1;start(1,3,0);CHECK(reply_value()==AF_IO&&rx.state==AF_FAILED&&!writes&&!commits);break;
 case 5:start(1,2,ab_crc(data,2));fault=2;chunk(1,0,data,2);CHECK(reply_value()==AF_IO&&aborts==1&&rx.offset==0&&!commits);break;
 case 6:start(1,2,ab_crc(data,2));chunk(1,0,data,2);fault=3;end(1);CHECK(reply_value()==AF_IO&&aborts==1&&rx.state==AF_FAILED);break;
 case 7:start(1,2,ab_crc(data,2));chunk(1,0,data,2);chunk(1,0,data,2);CHECK(reply_value()==2&&writes==1);end(1);CHECK(rx.state==AF_COMPLETE);break;
 case 8:start(1,2,ab_crc(data,2));chunk(1,0,data,2);data[0]^=1;chunk(1,0,data,2);CHECK(reply_value()==AF_ORDER&&writes==1&&rx.offset==2);break;
 case 9:start(1,3,0);chunk(1,1,data,2);CHECK(reply_value()==AF_ORDER&&!writes&&!rx.offset&&rx.state==AF_RECEIVING);break;
 case 10:n=af_begin(message,1,1,0,"a",1);af_receive(&rx,&ops,0,message,n,answer);CHECK(reply_value()==AF_NOT_ENABLED&&!begins);break;
 case 11:start(1,1,0);n=af_end(message,'E',1);af_receive(&rx,&ops,0,message,n,answer);CHECK(reply_value()==AF_NOT_ENABLED&&aborts==1);break;
 case 12:start(1,1,0);af_disconnect(&rx,&ops);CHECK(aborts==1&&rx.state==AF_IDLE&&!rx.id);end(1);CHECK(reply_value()==AF_ORDER);break;
 case 13:start(1,1,0);start(2,1,0);CHECK(reply_value()==AF_BUSY&&begins==1&&rx.id==1&&aborts==0);break;
 case 14:start(1,1,0);n=af_end(message,'C',1);af_receive(&rx,&ops,1,message,n,answer);CHECK(reply_value()==AF_CANCELLED&&aborts==1);end(1);CHECK(reply_value()==AF_CANCELLED&&!commits);break;
 case 15:
  CHECK(!af_begin(message,0,0,0,"a",1));CHECK(!af_begin(message,1,AF_LIMIT+1,0,"a",1));
  CHECK(!af_name_valid("../bad",6)&&!af_name_valid("a/b",3)&&!af_name_valid("a:b",3)&&!af_name_valid("a\\b",3));
  CHECK(!af_name_valid(".hidden",7)&&!af_name_valid("a.",2)&&!af_name_valid("a ",2)&&!af_name_valid("a\0b",3));
  CHECK(!af_data(message,1,0,data,0)&&!af_data(message,1,0,data,65));break;
 case 16:
  n=af_begin(copy,1,3,0,"song.mp3",8);
  for(i=0;i<35;i++){reset();af_receive(&rx,&ops,1,copy,i,answer);CHECK(!begins&&rx.state==AF_IDLE);}
  break;
 case 17:
  start(1,2,0);n=af_data(copy,1,0,data,2);
  for(i=0;i<n;i++){ab_copy(message,copy,n);message[i]='!';af_receive(&rx,&ops,1,message,n,answer);CHECK(writes==0&&rx.offset==0);}
  break;
 case 18:start(1,1,0);chunk(1,0,data,2);CHECK(reply_value()==AF_SIZE&&aborts==1&&!writes);break;
 case 19:start(1,2,ab_crc(data,2));chunk(1,0,data,2);start(1,2,ab_crc(data,2));CHECK(reply_value()==2&&begins==1&&writes==1);break;
 case 20:{ /* Real bridge queue + CRC/sequence assembly, crossing 16-bit wrap. */
  ABQueue q={0};ABAssembler assembly={0};uint8_t frame[20];uint16_t sequence=65530;unsigned offset=0,part;
  n=af_begin(copy,15,64,ab_crc(data,64),"sample.bin",10);
  for(i=0;i<3;i++){
   if(i==1)n=af_data(copy,15,0,data,64);else if(i==2)n=af_end(copy,'E',15);
   offset=0;while(offset<n){part=n-offset;if(part>8)part=8;
    CHECK(ab_encode(frame,AB_TEXT,sequence++,(!offset?AB_START:0)|(offset+part==n?AB_END:0),(const uint8_t*)copy+offset,part));
    CHECK(ab_push(&q,frame)==1&&ab_push(&q,frame)==2&&ab_peek(&q,frame));
    if(ab_assemble(&assembly,frame)==1)af_receive(&rx,&ops,1,(const char*)assembly.bytes,assembly.used,answer);
    CHECK(ab_ack(&q,ab_u16(frame+4)));offset+=part;
   }
  }
  CHECK(rx.state==AF_COMPLETE&&used==64&&commits==1);break;}
 case 21:start(1,0,0);end(1);start(1,1,0);CHECK(reply_value()==AF_ORDER&&begins==1&&commits==1);break;
 case 22:
  n=af_begin(message,1,AF_LIMIT,0,"a",1);CHECK(n);af_hex(message+16,AF_LIMIT+1);
  af_receive(&rx,&ops,1,message,n,answer);CHECK(reply_value()==AF_SIZE&&!begins);break;
 default:return -1;
 }
 return 0;
}
void Entry(void){}
#ifdef AF_HOST_TEST
#include <stdio.h>
int main(void){unsigned i;for(i=0;i<23;i++){int r=Test(i);if(r){printf("FAIL case %u line %d\n",i,r);return 1;}}puts("PASS 23 streaming file-transfer cases");return 0;}
#endif
