#ifndef AZERA_USB_NETWORK_CLIENT_H
#define AZERA_USB_NETWORK_CLIENT_H
#include "usb-stream.h"
#define AC_UNSUPPORTED 0x2001u
#define AC_IO 0x2002u
#define AC_SEQUENCE 0x2003u
#define AC_SOURCE 0x2004u
/* Callbacks never hold a mailbox lock across USB. Every ring operation checks
   the CE session again, so completion of an old transfer cannot consume a new
   session's bytes. transfer() owns/pins its DMA buffer until close succeeds. */
typedef struct {
 void*ctx;
 uint32_t(*session)(void*);
 unsigned(*peek)(void*,uint32_t,uint8_t*,unsigned);
 int(*consume)(void*,uint32_t,unsigned);
 int(*deliver)(void*,uint32_t,const uint8_t*,unsigned);
 void(*publish)(void*,uint32_t,unsigned,uint32_t);
 int(*transfer)(void*,int,unsigned,uint8_t*,unsigned);
} ACIO;
typedef struct {
 uint32_t session,failed_session,error,tx_next,rx_next;
 unsigned known,status_errors,tx_errors,ack_errors,pending;
 uint8_t tx[AU_FRAME_BYTES];
} ACClient;
static int ac_fault(ACClient*c,const ACIO*io,uint32_t session,uint32_t error){
 c->failed_session=session;c->error=error;io->publish(io->ctx,session,0,error);return 0;}
static int ac_command(const ACIO*io,unsigned op,uint32_t session,uint32_t seq){uint8_t p[AU_COMMAND_BYTES];
 au_command(p,op,session,seq);return io->transfer(io->ctx,0,AU_COMMAND,p,sizeof(p));}
/* One bounded exchange cycle. -1 means optional service unavailable until
   reattach; zero means waiting/backpressure; one means serial data progressed. */
static int ac_tick(ACClient*c,const ACIO*io){uint8_t status[AU_STATUS_BYTES],frame[AU_FRAME_BYTES];uint32_t session=io->session(io->ctx),device_session,tx,rx,seq;unsigned n,progress=0;
 if(!io->transfer(io->ctx,1,AU_STATUS,status,sizeof(status))||!au_valid_status(status,sizeof(status))){
  if(++c->status_errors<(c->known?8u:3u))return 0;
  if(c->known)return ac_fault(c,io,session,AC_IO);
  c->error=AC_UNSUPPORTED;io->publish(io->ctx,session,0,c->error);return -1;
 }
 c->known=1;c->status_errors=0;device_session=ab_u32(status+8);tx=ab_u32(status+12);rx=ab_u32(status+16);
 if(session!=c->session){c->session=0;c->pending=c->tx_errors=c->ack_errors=0;c->tx_next=c->rx_next=0;}
 if(!session){
  c->failed_session=c->error=0;if(device_session)ac_command(io,AU_STOP,device_session,0);
  io->publish(io->ctx,0,1,0);return 0;
 }
 if(c->failed_session==session){if(device_session)ac_command(io,AU_STOP,device_session,0);io->publish(io->ctx,session,0,c->error);return 0;}
 if(device_session!=session){
  if(c->session==session)return ac_fault(c,io,session,AC_SEQUENCE); /* Unexpected board reset. */
  if(device_session)ac_command(io,AU_STOP,device_session,0);else ac_command(io,AU_START,session,0);
  io->publish(io->ctx,session,1,0);return 0;
 }
 if(status[5]==AU_FAULT)return ac_fault(c,io,session,0x21000000u|ab_u32(status+24));
 if(!c->session){if(tx||rx)return ac_fault(c,io,session,AC_SEQUENCE);c->session=session;}
 io->publish(io->ctx,session,1,0);
 if(status[5]!=AU_LISTENING&&status[5]!=AU_LINKED)return 0;
 if(c->pending&&tx==c->tx_next+1){
  if(!io->consume(io->ctx,session,c->pending))return ac_fault(c,io,session,AC_SOURCE);
  c->pending=0;c->tx_next++;c->tx_errors=0;progress=1;
 }
 if(tx!=c->tx_next)return ac_fault(c,io,session,AC_SEQUENCE);
 if(!c->pending&&ab_u16(status+22)){
  n=io->peek(io->ctx,session,frame,AU_PAYLOAD);
  if(n){if(n>AU_PAYLOAD||c->tx_next==0xffffffffu)return ac_fault(c,io,session,AC_SEQUENCE);
   au_frame(c->tx,session,c->tx_next,frame,n);c->pending=n;}
 }
 if(c->pending&&ab_u16(status+22)){
  if(io->transfer(io->ctx,0,AU_PUT,c->tx,sizeof(c->tx))){
   if(!io->consume(io->ctx,session,c->pending))return ac_fault(c,io,session,AC_SOURCE);
   c->pending=0;c->tx_next++;c->tx_errors=0;progress=1;
  }else if(++c->tx_errors>=8)return ac_fault(c,io,session,AC_IO);
 }
 if(rx!=c->rx_next&&!(c->rx_next&&rx==c->rx_next-1))return ac_fault(c,io,session,AC_SEQUENCE);
 /* 2.0.14: nothing waiting for the car (status out_count 0, no unacked frame,
  * rx in step, nothing sent this tick): skip the 256-byte peek, 4 chunked control transfers per tick */
 if(!progress&&!ab_u16(status+20)&&rx==c->rx_next)return 0;   /* a tick that sent data still peeks: replies arrive at once */
 if(!io->transfer(io->ctx,1,AU_PEEK,frame,sizeof(frame))){if(++c->ack_errors>=8)return ac_fault(c,io,session,AC_IO);return progress;}
 if(!au_valid_frame(frame,sizeof(frame),1)||ab_u32(frame+8)!=session)return ac_fault(c,io,session,AC_SEQUENCE);
 n=ab_u16(frame+6);seq=ab_u32(frame+12);
 if(!n){if(seq!=c->rx_next)return ac_fault(c,io,session,AC_SEQUENCE);return progress;}
 if(seq==c->rx_next){
  if(!io->deliver(io->ctx,session,frame+16,n))return progress;
  c->rx_next++;progress=1;
 }else if(!c->rx_next||seq!=c->rx_next-1)return ac_fault(c,io,session,AC_SEQUENCE);
 if(ac_command(io,AU_ACK,session,seq))c->ack_errors=0;
 else if(++c->ack_errors>=8)return ac_fault(c,io,session,AC_IO);
 return progress;
}
#endif
