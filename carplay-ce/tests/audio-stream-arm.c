#include "audio-stream.h"
CP_AUDIO_STREAM stream;
uint8_t input[CP_AUDIO_MAX+36],output[CP_AUDIO_MAX+36],plain[CP_AUDIO_MAX],payload[CP_AUDIO_MAX],pcm[CP_AUDIO_MAX],keys[64],shared[32],identifier[96];
uint32_t epoch=71,now=1000,capacity=CP_AUDIO_MAX,input_bytes,payload_bytes,samples=320,output_bytes,view_bytes,view_token,token,id_bytes=1,meta[24],low,high;
const uint8_t*view;
uint32_t Run(uint32_t op){uint32_t i;switch(op){
 case 0:return cp_audio_begin(&stream,epoch,keys,96,plain,capacity);
 case 1:return cp_audio_receive(&stream,epoch,input,input_bytes,now);
 case 2:return cp_audio_output(&stream,epoch,&view,&view_bytes,&view_token,now);
 case 3:return cp_audio_consume(&stream,epoch,token,now);
 case 4:return cp_audio_tick(&stream,now);
 case 5:return cp_audio_seal(&stream,epoch,output,sizeof output,&output_bytes,payload,payload_bytes,samples);
 case 6:cp_audio_stop(&stream);return 0;
 case 7:return cp_audio_keys(keys,shared,identifier,id_bytes);
 case 8:return sizeof stream;
 case 9:meta[0]=stream.active;meta[1]=stream.ready;meta[2]=stream.bytes;meta[3]=stream.sample;meta[4]=stream.ssrc;meta[5]=stream.sequence;meta[6]=stream.token;meta[7]=stream.next_token;meta[8]=stream.seen;meta[9]=(uint32_t)stream.high;meta[10]=(uint32_t)(stream.high>>32);meta[11]=(uint32_t)stream.window;meta[12]=(uint32_t)(stream.window>>32);meta[13]=(uint32_t)stream.nonce;meta[14]=(uint32_t)(stream.nonce>>32);meta[15]=stream.tx_sequence;meta[16]=stream.tx_sample;return 0;
 case 10:stream.nonce=((uint64_t)high<<32)|low;return 0;
 case 11:stream.next_token=token;return 0;
 case 12:for(i=0;i<sizeof plain;i++)if(plain[i])return 0;for(i=0;i<64;i++)if(((uint8_t*)stream.read_key)[i])return 0;return 1;
 case 13:return cp_audio_pcm16(pcm,payload,payload_bytes);
 case 14:return cp_audio_pcm16(payload,payload,payload_bytes);
 case 15:return cp_audio_pcm16(payload+1,payload,payload_bytes);
 case 16:return cp_audio_seal(&stream,epoch,plain,stream.capacity,&output_bytes,payload,payload_bytes,samples);
 case 17:return cp_audio_output(&stream,epoch,(const uint8_t**)&stream.read_key,&view_bytes,&view_token,now);
 case 18:return cp_audio_begin(&stream,epoch,keys,96,keys,64);
 case 19:stream.tx_sequence=low;stream.tx_sample=high;return 0;
 case 20:return cp_audio_receive(&stream,epoch,plain,input_bytes,now);
 case 21:return cp_audio_keys(keys,keys,identifier,id_bytes);
 }return 99;}
