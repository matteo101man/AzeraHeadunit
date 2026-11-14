#include "screen-stream.h"
CP_SCREEN_STREAM stream;
uint8_t input[CP_SCREEN_MAX+128],body[CP_SCREEN_MAX],plain[CP_SCREEN_MAX],key[32],shared[32],identifier[96],derived[32];
uint32_t epoch=71,now=1000,capacity=262144,input_bytes,consumed,token,view_bytes,view_token,id_bytes=1,low,high,meta[16];const uint8_t*view;
uint32_t Run(uint32_t op){uint32_t i;switch(op){
 case 0:return cp_screen_begin(&stream,epoch,key,body,plain,capacity);
 case 1:return cp_screen_feed(&stream,epoch,input,input_bytes,&consumed,now);
 case 2:return cp_screen_output(&stream,epoch,&view,&view_bytes,&view_token,now);
 case 3:return cp_screen_consume(&stream,epoch,token,now);
 case 4:return cp_screen_tick(&stream,now);
 case 5:return cp_screen_eof(&stream,epoch,now);
 case 6:cp_screen_stop(&stream);return 0;
 case 7:return cp_screen_key(derived,shared,identifier,id_bytes);
 case 8:return sizeof stream;
 case 9:meta[0]=stream.active;meta[1]=stream.error;meta[2]=stream.ready;meta[3]=stream.kind;meta[4]=stream.codec;meta[5]=stream.authenticated;meta[6]=(uint32_t)stream.counter;meta[7]=(uint32_t)(stream.counter>>32);meta[8]=stream.header_have;meta[9]=stream.body_have;meta[10]=stream.next_token;return 0;
 case 10:stream.counter=((uint64_t)high<<32)|low;return 0;
 case 11:stream.next_token=token;return 0;
 case 12:for(i=0;i<capacity;i++)if(body[i]||plain[i])return 0;for(i=0;i<32;i++)if(stream.key[i])return 0;return 1;
 case 13:return (uint32_t)body;
 case 14:return (uint32_t)plain;
 case 15:return cp_screen_feed(&stream,epoch,body,1,&consumed,now);
 case 16:return cp_screen_begin(&stream,epoch,key,body,body,capacity);
 }return 99;}
