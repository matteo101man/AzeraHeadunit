#include "usb-stream.h"
#ifdef HOST_TEST
#define EXPORT __declspec(dllexport)
#else
#define EXPORT
#endif
#define CHECK(v) do{if(!(v))return __LINE__;}while(0)
static AUStream stream;
static uint8_t data[AU_OUTPUT_BYTES],frame[AU_FRAME_BYTES],other[AU_FRAME_BYTES],command[AU_COMMAND_BYTES],out[AU_PAYLOAD];
EXPORT unsigned Test(unsigned test){unsigned i,j,n;au_clear(&stream);for(i=0;i<sizeof(data);i++)data[i]=(uint8_t)(i*17+3);
 if(test==0){
  for(i=1;i<=3;i++){au_command(command,i,7,i==3?12:0);CHECK(au_valid_command(command,20));command[7]=1;ab_w32(command+16,ab_crc(command,16));CHECK(!au_valid_command(command,20));}
  au_command(command,AU_START,7,0);for(i=0;i<20;i++){command[i]^=1;CHECK(!au_valid_command(command,20));command[i]^=1;}
  CHECK(!au_valid_command(command,19));CHECK(!au_valid_command(command,21));au_command(command,AU_START,0,0);CHECK(!au_valid_command(command,20));
 }else if(test==1){
  CHECK(au_begin(&stream,7));CHECK(au_frame(frame,7,0,data,19));CHECK(au_put(&stream,frame,256)==1);CHECK(au_put(&stream,frame,256)==2);
  CHECK(stream.in_count==1&&stream.tx_next==1);au_frame(other,7,0,data+1,19);CHECK(!au_put(&stream,other,256));
  au_frame(other,7,2,data,19);CHECK(!au_put(&stream,other,256));au_frame(other,8,1,data,19);CHECK(!au_put(&stream,other,256));
  n=au_input(&stream,out);CHECK(n==19&&au_equal(out,data,19));CHECK(!au_input(&stream,out));CHECK(au_put(&stream,frame,256)==2);CHECK(!au_input(&stream,out));
 }else if(test==2){
  CHECK(au_begin(&stream,7));for(i=0;i<AU_INPUT_SLOTS;i++){au_frame(frame,7,i,data+i,AU_PAYLOAD);CHECK(au_put(&stream,frame,256)==1);}
  CHECK(au_put(&stream,frame,256)==2);au_frame(frame,7,AU_INPUT_SLOTS,data,1);CHECK(!au_put(&stream,frame,256));CHECK(stream.tx_next==AU_INPUT_SLOTS);
  for(i=0;i<AU_INPUT_SLOTS;i++){CHECK(au_input(&stream,out)==AU_PAYLOAD);CHECK(au_equal(out,data+i,AU_PAYLOAD));}
  CHECK(au_put(&stream,frame,256)==1);CHECK(au_input(&stream,out)==1&&out[0]==data[0]);
 }else if(test==3){
  CHECK(au_begin(&stream,7));CHECK(au_output(&stream,data,3));CHECK(au_peek(&stream,frame));CHECK(ab_u16(frame+6)==3);
  CHECK(au_output(&stream,data+3,5));CHECK(au_peek(&stream,other)&&au_equal(frame,other,256));au_command(command,AU_ACK,7,0);CHECK(au_ack(&stream,command,20)==1);
  CHECK(stream.out_count==5&&stream.rx_next==1);CHECK(au_ack(&stream,command,20)==2);CHECK(stream.out_count==5);
  CHECK(au_peek(&stream,frame)&&ab_u16(frame+6)==5&&au_equal(frame+16,data+3,5));au_command(command,AU_ACK,8,1);CHECK(!au_ack(&stream,command,20));
  au_command(command,AU_ACK,7,1);CHECK(au_ack(&stream,command,20)==1);CHECK(au_peek(&stream,frame)&&!ab_u16(frame+6));
  au_command(command,AU_ACK,7,2);CHECK(!au_ack(&stream,command,20));
 }else if(test==4){
  CHECK(au_begin(&stream,7));for(j=0;j<3;j++){
   CHECK(au_output(&stream,data,sizeof(data)));i=0;while(i<sizeof(data)){CHECK(au_peek(&stream,frame));n=ab_u16(frame+6);CHECK(n&&au_equal(frame+16,data+i,n));
    au_command(command,AU_ACK,7,ab_u32(frame+12));CHECK(au_ack(&stream,command,20));i+=n;}
   CHECK(!stream.out_count);}
 }else if(test==5){
  CHECK(!au_begin(&stream,0));CHECK(au_begin(&stream,7));stream.state=AU_LINKED;stream.flags=AU_WIFI|AU_NAPT;
  CHECK(au_output(&stream,data,sizeof(data)));CHECK(au_begin(&stream,7)&&stream.out_count==sizeof(data));CHECK(!au_begin(&stream,8));
  CHECK(!au_output(&stream,data,1));CHECK(stream.state==AU_FAULT&&stream.error==AU_ERR_OVERFLOW);CHECK(!au_peek(&stream,frame));
  au_status(&stream,frame);CHECK(au_valid_status(frame,32)&&frame[6]==AU_WIFI);
  au_clear(&stream);CHECK(au_begin(&stream,8));au_frame(frame,7,0,data,19);CHECK(!au_put(&stream,frame,256));CHECK(!stream.in_count&&!stream.out_count);
  stream.tx_next=0xffffffffu;au_frame(frame,8,0xffffffffu,data,19);CHECK(!au_put(&stream,frame,256));CHECK(stream.state==AU_FAULT&&stream.error==AU_ERR_SEQUENCE);
  au_clear(&stream);CHECK(au_begin(&stream,8));
  stream.rx_next=0xffffffffu;CHECK(!au_peek(&stream,frame));CHECK(stream.error==AU_ERR_SEQUENCE);
 }else if(test==6){
  au_frame(frame,7,0,data,AU_PAYLOAD);CHECK(au_valid_frame(frame,256,0));for(i=0;i<256;i++){frame[i]^=1;CHECK(!au_valid_frame(frame,256,0));frame[i]^=1;}
  CHECK(!au_valid_frame(frame,255,0));CHECK(!au_valid_frame(frame,257,0));au_frame(frame,7,0,data,0);CHECK(!au_valid_frame(frame,256,0)&&au_valid_frame(frame,256,1));
  au_frame(frame,7,0,data,3);frame[20]=1;ab_w32(frame+252,ab_crc(frame,252));CHECK(!au_valid_frame(frame,256,0));
  au_status(&stream,frame);CHECK(au_valid_status(frame,32));for(i=0;i<32;i++){frame[i]^=1;CHECK(!au_valid_status(frame,32));frame[i]^=1;}
  frame[5]=AU_LINKED;frame[6]=AU_NAPT;ab_w32(frame+8,7);ab_w32(frame+28,ab_crc(frame,28));CHECK(!au_valid_status(frame,32));
  frame[6]|=AU_WIFI;ab_w32(frame+28,ab_crc(frame,28));CHECK(au_valid_status(frame,32));
 }else return 999;
 return 0;
}
void Entry(void){}
