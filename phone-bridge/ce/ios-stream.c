#include "ios-stream.h"
static int is_current(IOS_STREAM*c){return c&&c->active&&c->io.lease&&*c->io.lease==c->epoch;}
static void is_wipe(void*p,uint32_t n){volatile uint8_t*v=p;while(n--)*v++=0;}
void ios_stream_stop(IOS_STREAM*c){if(!c)return;azpc_channel_stop(&c->channel);is_wipe(c->packet,sizeof c->packet);is_wipe(c->tx,sizeof c->tx);is_wipe(c->record,sizeof c->record);ip_zero(&c->mux,sizeof c->mux);c->active=c->epoch=c->payload_at=c->payload_bytes=c->packet_bytes=0;ip_zero(&c->io,sizeof c->io);}
static uint32_t is_fail(IOS_STREAM*c,uint32_t error){ios_stream_stop(c);c->error=error;return error;}
static int is_exact(IOS_STREAM*c,uint8_t*p,uint32_t n,int write){uint32_t got,at=c->io.clock(c->io.context);while(n){if(!is_current(c)||(uint32_t)(c->io.clock(c->io.context)-at)>10000)return 0;got=0;if(!(write?c->io.write(c->io.context,p,n,&got):c->io.read(c->io.context,p,n,&got))||!got||got>n)return 0;p+=got;n-=got;}return is_current(c);}
static int is_packet(IOS_STREAM*c){uint32_t n;if(c->payload_bytes)return 0;if(!is_exact(c,c->packet,8,0))return 0;n=ip_be32(c->packet+4);if(n<8||n>sizeof c->packet)return 0;if(!is_exact(c,c->packet+8,n-8,0))return 0;c->packet_bytes=n;return 1;}
static int is_ack(IOS_STREAM*c){uint32_t n=ip_tcp(&c->mux,c->tx,16,0,0);return is_exact(c,c->tx,n,1);}
static int is_send(IOS_STREAM*c,const uint8_t*p,uint32_t n){uint32_t take,packet,flight;while(n){flight=c->mux.tx_tcp-c->mux.acked;take=n;if(take>sizeof c->tx-36)take=sizeof c->tx-36;if(flight>=c->mux.peer_window||take>c->mux.peer_window-flight)return 0;packet=ip_tcp(&c->mux,c->tx,16,p,take);if(!is_exact(c,c->tx,packet,1))return 0;c->mux.tx_tcp+=take;p+=take;n-=take;}return 1;}
static int is_receive(IOS_STREAM*c,uint8_t*out,uint32_t n){uint32_t count=0,take,bytes;const uint8_t*payload;int r;
 while(n){if(!is_current(c))return 0;if(!c->payload_bytes){if(++count>128||!is_packet(c)||ip_tcp_refused(&c->mux,c->packet,c->packet_bytes))return 0;r=ip_tcp_input(&c->mux,c->packet,c->packet_bytes,0,&payload,&bytes);if(!r)return 0;if(r==2){if(!is_ack(c))return 0;continue;}if(!bytes)continue;c->payload_at=(uint32_t)(payload-c->packet);c->payload_bytes=bytes;}
  take=n<c->payload_bytes?n:c->payload_bytes;ip_copy(out,c->packet+c->payload_at,take);c->payload_at+=take;c->payload_bytes-=take;out+=take;n-=take;if(!c->payload_bytes&&!is_ack(c))return 0;
 }return 1;
}
static int is_overlap(const void*a,uint32_t an,const void*b,uint32_t bn){return (uintptr_t)a<(uintptr_t)b+bn&&(uintptr_t)b<(uintptr_t)a+an;}
static int is_span(const void*p,uint32_t n){return p&&(uintptr_t)p<=UINTPTR_MAX-n;}
uint32_t ios_stream_begin(IOS_STREAM*c,const IOS_STREAM_IO*io,uint32_t epoch,const uint8_t key[32],uint32_t port){uint32_t n,bytes;const uint8_t*payload;uint8_t transcript[72],reply[96],proof[64];int version;
 if(!is_span(c,sizeof(*c))||!is_span(io,sizeof(*io))||!is_span(key,32)||!epoch||(port!=32414&&port!=32415)||!io->read||!io->write||!io->random||!io->clock||!is_span(io->lease,4)||*io->lease!=epoch||c->active||is_overlap(c,sizeof(*c),io,sizeof(*io))||is_overlap(c,sizeof(*c),key,32)||is_overlap(c,sizeof(*c),io->lease,4))return IOS_STREAM_INVALID;
 ios_stream_stop(c);c->io=*io;c->epoch=epoch;c->active=1;c->error=c->received_records=c->sent_records=0;
 n=ip_hello(c->tx);if(!is_exact(c,c->tx,n,1)||!is_packet(c)||(version=ip_version(c->packet,c->packet_bytes))==0)return is_fail(c,IOS_STREAM_IO_ERROR);
 c->mux.version=(unsigned)version;c->mux.target_port=port;
 if(version==2){n=ip_setup(&c->mux,c->tx);if(!is_exact(c,c->tx,n,1))return is_fail(c,IOS_STREAM_IO_ERROR);}
 n=ip_tcp(&c->mux,c->tx,2,0,0);
 if(!is_exact(c,c->tx,n,1)||!is_packet(c)||!ip_tcp_input(&c->mux,c->packet,c->packet_bytes,1,&payload,&bytes)||!is_ack(c))return is_fail(c,IOS_STREAM_IO_ERROR);
 ip_copy(transcript,"AZPC0001",8);
 if(!c->io.random(c->io.context,transcript+8,32)||!is_send(c,transcript,40)||!is_receive(c,reply,sizeof reply)){is_wipe(transcript,sizeof transcript);is_wipe(reply,sizeof reply);return is_fail(c,IOS_STREAM_IO_ERROR);}
 ip_copy(transcript+40,reply,32);
 n=azpc_channel_begin(&c->channel,key,transcript,reply+32,0)?IOS_STREAM_AUTH:0;
 if(!n&&azpc_proof(proof,key,transcript,0))n=IOS_STREAM_AUTH;
 if(!n&&!is_send(c,proof,64))n=IOS_STREAM_IO_ERROR;
 is_wipe(transcript,sizeof transcript);is_wipe(reply,sizeof reply);is_wipe(proof,sizeof proof);
 if(n)return is_fail(c,n==IOS_STREAM_IO_ERROR?IOS_STREAM_IO_ERROR:IOS_STREAM_AUTH);return 0;
}
uint32_t ios_stream_read_record(IOS_STREAM*c,uint8_t*out,uint32_t*bytes){uint32_t n,error=IOS_STREAM_IO_ERROR;
 if(!is_span(c,sizeof(*c))||!is_span(out,AZPC_FRAME_MAX)||!is_span(bytes,4)||is_overlap(c,sizeof(*c),out,AZPC_FRAME_MAX)||is_overlap(c,sizeof(*c),bytes,4)||is_overlap(out,AZPC_FRAME_MAX,bytes,4))return IOS_STREAM_INVALID;
 *bytes=0;if(!is_current(c)){error=IOS_STREAM_STALE;goto failed;}
 if(!is_receive(c,c->record,12))goto failed;n=ip_le32(c->record);if(n>AZPC_FRAME_MAX){error=IOS_STREAM_INVALID;goto failed;}
 if(!is_receive(c,c->record+12,n+16))goto failed;if(azpc_open(&c->channel,out,bytes,c->record,n+28)){error=IOS_STREAM_AUTH;goto failed;}is_wipe(c->record,sizeof c->record);c->received_records++;return 0;
failed:is_wipe(out,AZPC_FRAME_MAX);*bytes=0;return is_fail(c,error);
}
uint32_t ios_stream_write_record(IOS_STREAM*c,const uint8_t*p,uint32_t bytes){uint32_t n;static const uint8_t empty=0;if(!is_current(c)){if(c)is_fail(c,IOS_STREAM_STALE);return IOS_STREAM_STALE;}if(bytes>AZPC_FRAME_MAX||(bytes&&!p)||is_overlap(c,sizeof(*c),p,bytes))return is_fail(c,IOS_STREAM_INVALID);if(!p)p=&empty;if(azpc_seal(&c->channel,c->record,&n,p,bytes)||!is_send(c,c->record,n))return is_fail(c,IOS_STREAM_IO_ERROR);is_wipe(c->record,sizeof c->record);c->sent_records++;return 0;}
