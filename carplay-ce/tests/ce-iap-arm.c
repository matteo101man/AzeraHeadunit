/* Production adapter with explicit USB and link boundaries for fault injection. */
#include "ce-iap.c"
static CP_CE_IAP adapter;static CP_CE_IO io;static CP_IAP_LINK link;
static uint32_t reads,writes,eofs,outputs,read_error,write_error,tick_error,feed_error,output_error,held,partial,zero_read;
static void clear(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
uint32_t cp_iap_start(CP_IAP_LINK*c,uint32_t epoch,int initiate,uint32_t now){(void)initiate;c->epoch=epoch;c->state=CP_IAP_DETECT;c->now=now;return 0;}
void cp_iap_eof(CP_IAP_LINK*c,uint32_t epoch){(void)epoch;eofs++;c->state=CP_IAP_STOPPED;}
uint32_t cp_iap_tick(CP_IAP_LINK*c,uint32_t epoch,uint32_t now){(void)c;(void)epoch;(void)now;return tick_error;}
uint32_t cp_iap_output(CP_IAP_LINK*c,uint8_t*p,uint32_t cap,uint32_t*n){(void)c;(void)cap;if(output_error)return output_error;if(!outputs)return CP_IAP_WAIT;outputs--;p[0]=0xff;p[1]=0x5a;*n=2;return 0;}
uint32_t cp_iap_feed(CP_IAP_LINK*c,uint32_t epoch,const uint8_t*p,uint32_t n,uint32_t now,uint32_t*used){(void)c;(void)epoch;(void)p;(void)now;*used=0;if(feed_error)return feed_error;if(!n)return held?CP_IAP_WAIT:0;if(partial){*used=3;partial=0;return CP_IAP_WAIT;}*used=n;return 0;}
uint32_t cp_ceio_read(CP_CE_IO*c,uint8_t*p,uint32_t cap,uint32_t timeout,uint32_t*n){uint32_t i;(void)c;(void)cap;(void)timeout;reads++;*n=0;if(read_error)return read_error;if(zero_read)return 0;for(i=0;i<8;i++)p[i]=(uint8_t)i;*n=8;return 0;}
uint32_t cp_ceio_write(CP_CE_IO*c,const uint8_t*p,uint32_t n,uint32_t timeout){(void)c;(void)timeout;writes++;if(n!=2||p[0]!=0xff||p[1]!=0x5a)return CPIO_IO;return write_error;}
static int seed(void){clear(&adapter,sizeof adapter);clear(&io,sizeof io);clear(&link,sizeof link);reads=writes=eofs=outputs=read_error=write_error=tick_error=feed_error=output_error=held=partial=zero_read=0;io.epoch=link.epoch=23;io.opened=1;return cp_ce_iap_start(&adapter,&io,&link,23,0,100)==0;}
uint32_t Run(void){uint32_t ok=0,r,count;
 if(seed()&&adapter.active&&adapter.io==&io&&adapter.link==&link&&link.state==CP_IAP_DETECT)ok|=1;
 seed();read_error=CPIO_TIMEOUT;r=cp_ce_iap_step(&adapter,101,10,100);if(r==CP_IAPIO_WAIT&&adapter.active&&adapter.idle_timeouts==1&&!eofs)ok|=2;
 seed();outputs=5;read_error=CPIO_TIMEOUT;cp_ce_iap_step(&adapter,101,10,100);if(writes==4&&outputs==1&&adapter.tx_frames==4&&adapter.tx_bytes==8){cp_ce_iap_step(&adapter,102,10,100);if(writes==5&&!outputs)ok|=4;}
 seed();partial=1;r=cp_ce_iap_step(&adapter,101,10,100);if(r==CP_IAPIO_WAIT&&adapter.rx_size==8&&adapter.rx_offset==3&&reads==1){read_error=CPIO_TIMEOUT;cp_ce_iap_step(&adapter,102,10,100);if(!adapter.rx_size&&!adapter.rx_offset&&reads==2&&adapter.rx_bytes==8)ok|=8;}
 seed();adapter.rx_size=8;adapter.rx_offset=3;held=1;r=cp_ce_iap_step(&adapter,101,10,100);if(r==CP_IAPIO_WAIT&&!reads&&adapter.rx_size==8&&adapter.rx_offset==3)ok|=16;
 seed();outputs=2;write_error=CPIO_RETAINED;r=cp_ce_iap_step(&adapter,101,10,100);count=writes;cp_ce_iap_step(&adapter,102,10,100);if(r==CP_IAPIO_IO&&!adapter.active&&eofs==1&&writes==count&&!reads&&outputs==1&&adapter.last_io==CPIO_RETAINED)ok|=32;
 seed();read_error=CPIO_RETAINED;r=cp_ce_iap_step(&adapter,101,10,100);count=reads;cp_ce_iap_step(&adapter,102,10,100);if(r==CP_IAPIO_IO&&!adapter.active&&eofs==1&&reads==count)ok|=64;
 seed();zero_read=1;r=cp_ce_iap_step(&adapter,101,10,100);if(r==CP_IAPIO_WAIT&&adapter.active&&adapter.rx_transfers==1&&!adapter.rx_bytes&&!adapter.rx_size)ok|=128;
 seed();io.epoch=24;r=cp_ce_iap_step(&adapter,101,10,100);if(r==CP_IAPIO_STALE&&!adapter.active&&eofs==1&&!reads&&!writes)ok|=256;
 seed();io.pending=(void*)123;cp_ce_iap_stop(&adapter);if(!adapter.active&&!adapter.io&&!adapter.link&&!adapter.rx_size&&io.opened==1&&io.pending==(void*)123&&link.state==CP_IAP_STOPPED)ok|=512;
 seed();tick_error=CP_IAP_DEAD;r=cp_ce_iap_step(&adapter,101,10,100);if(r==CP_IAPIO_LINK&&!adapter.active&&eofs==1&&!reads&&!writes)ok|=1024;
 seed();feed_error=CP_IAP_LIMIT;r=cp_ce_iap_step(&adapter,101,10,100);if(r==CP_IAPIO_LINK&&!adapter.active&&eofs==1&&!reads)ok|=2048;
 seed();io.opened=2;r=cp_ce_iap_step(&adapter,101,10,100);if(r==CP_IAPIO_INVALID&&!adapter.active&&!reads&&!writes)ok|=4096;
 seed();output_error=CP_IAP_LIMIT;r=cp_ce_iap_step(&adapter,101,10,100);if(r==CP_IAPIO_LINK&&!adapter.active&&!reads&&!writes)ok|=8192;
 seed();cp_ce_iap_stop(&adapter);clear(&adapter,sizeof adapter);link.state=CP_IAP_IDLE;io.pending=(void*)123;r=cp_ce_iap_start(&adapter,&io,&link,23,0,100);if(r==CP_IAPIO_INVALID&&!adapter.active&&!adapter.io)ok|=16384;
 if(cp_ce_iap_step(0,101,10,100)==CP_IAPIO_INVALID)ok|=32768;
 return ok;
}
