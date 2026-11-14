/* Production bridge exercised with explicit local CE/USB API fixtures. */
#include "ntb.c"
#include "ncm.c"
#include "ce-net-ncm.c"
static CP_NET_SHARED shared;static CP_CE_NET_NCM bridge;static CP_CE_IO transport;
static CP_NCM_PARAMS params={3,16384,32768,4,0,4,4,0,4,1514,1};
static uint8_t mac[6]={2,1,2,3,4,5},wire_in[32768],wire_out[32768],frame[1516],out[1516];
static uint32_t in_bytes,out_bytes,read_calls,write_calls,read_mode,write_mode,lock_result,events,unmaps,closes,clock_now=10000,last_error=183;
CPNH CreateFileMappingW(CPNH f,void*s,uint32_t p,uint32_t h,uint32_t n,const CPNW*name){(void)f;(void)s;(void)p;(void)h;(void)n;(void)name;return (CPNH)21;}
void* MapViewOfFile(CPNH h,uint32_t a,uint32_t x,uint32_t y,uint32_t n){(void)h;(void)a;(void)x;(void)y;(void)n;return &shared;}
int UnmapViewOfFile(void*p){(void)p;unmaps++;return 1;}
CPNH CreateMutexW(void*s,int own,const CPNW*name){(void)s;(void)own;(void)name;return (CPNH)11;}
int ReleaseMutex(CPNH h){(void)h;return 1;}
CPNH CreateEventW(void*s,int m,int initial,const CPNW*name){(void)s;(void)m;(void)initial;(void)name;return (CPNH)12;}
int EventModify(CPNH h,uint32_t mode){(void)h;if(mode==3)events++;return 1;}
uint32_t WaitForSingleObject(CPNH h,uint32_t timeout){(void)h;(void)timeout;return lock_result;}
int CloseHandle(CPNH h){(void)h;closes++;return 1;}
uint32_t GetTickCount(void){return clock_now;}
uint32_t GetLastError(void){return last_error;}
uint32_t cp_ceio_write(CP_CE_IO*io,const uint8_t*p,uint32_t n,uint32_t timeout){(void)io;(void)timeout;write_calls++;out_bytes=n;cpn_copy(wire_out,p,n);return write_mode;}
uint32_t cp_ceio_read(CP_CE_IO*io,uint8_t*p,uint32_t cap,uint32_t timeout,uint32_t*got){(void)io;(void)timeout;read_calls++;*got=0;
 if(!read_mode)return CPIO_TIMEOUT;if(read_mode==2)return CPIO_RETAINED;
 if(in_bytes>cap)return CPIO_IO;cpn_copy(p,wire_in,in_bytes);*got=in_bytes;read_mode=0;return 0;}
static void seed(void){cpn_zero(&shared,sizeof shared);cpn_zero(&bridge,sizeof bridge);cpn_zero(&transport,sizeof transport);
 shared.magic=CPN_MAGIC;shared.size=sizeof shared;shared.version=1;shared.epoch=23;transport.epoch=23;transport.opened=1;
 read_calls=write_calls=read_mode=write_mode=lock_result=events=unmaps=closes=0;last_error=183;
}
static int open(void){return cp_ce_net_ncm_open(&bridge,&transport,&params,mac,23,1)==0;}
static void txframe(uint32_t n){uint32_t i;for(i=0;i<n;i++)frame[i]=(uint8_t)i;cpn_put(&shared.tx,frame,n);}
static void multi(void){uint32_t i,j,at;cpn_zero(wire_in,sizeof wire_in);ncm_put32(wire_in,0x484d434e);ncm_put16(wire_in+4,12);ncm_put16(wire_in+10,12);
 ncm_put32(wire_in+12,0x304d434e);ncm_put16(wire_in+16,140);
 for(i=0;i<32;i++){at=154+16*i;ncm_put16(wire_in+20+4*i,at);ncm_put16(wire_in+22+4*i,14);for(j=0;j<14;j++)wire_in[at+j]=(uint8_t)i;}
 in_bytes=664;ncm_put16(wire_in+8,in_bytes);read_mode=1;
}
/* Each bit is an independent invariant; Python requires all bits. */
uint32_t Run(void){uint32_t ok=0,i,j,r,reads;CP_NTB_VIEW view;
 seed();if(open()&&shared.online&&shared.mac[5]==5&&shared.heartbeat==clock_now)ok|=1;
 txframe(1514);r=cp_ce_net_ncm_step(&bridge,10,1000);
 if(r==CP_NET_WAIT&&write_calls==1&&bridge.tx_frames==1&&bridge.sequence==1&&shared.tx.read==1&&!cp_ncm_parse(&params,wire_out,out_bytes,&view)&&view.count==1&&view.length[0]==1514){
  for(i=0;i<1514&&wire_out[view.offset[0]+i]==(uint8_t)i;i++);if(i==1514)ok|=2;}
 if(shared.online&&bridge.timeouts==1&&!bridge.error)ok|=4;
 multi();r=cp_ce_net_ncm_step(&bridge,10,1000);reads=read_calls;
 if(r==CP_NET_WAIT&&bridge.rx_index==16&&bridge.view.count==32&&shared.rx.write==16)ok|=8;
 for(i=0;i<16;i++){if(cpn_get(&shared.rx,out)!=14)break;for(j=0;j<14&&out[j]==i;j++);if(j!=14)break;}
 if(i==16)ok|=16;
 r=cp_ce_net_ncm_step(&bridge,10,1000);
 if(!r&&read_calls==reads&&bridge.rx_index==32&&bridge.rx_frames==32&&events==2)ok|=32;
 for(i=16;i<32;i++){if(cpn_get(&shared.rx,out)!=14)break;for(j=0;j<14&&out[j]==i;j++);if(j!=14)break;}
 if(i==32)ok|=64;
 cp_ce_net_ncm_close(&bridge);if(!shared.online&&!bridge.opened&&unmaps==1&&closes==3)ok|=128;
 seed();open();write_mode=CPIO_RETAINED;txframe(64);r=cp_ce_net_ncm_step(&bridge,10,1000);
 if(r==CP_NET_IO&&!shared.online&&bridge.error==CP_NET_IO&&write_calls==1&&!read_calls&&shared.tx.read==1){cp_ce_net_ncm_step(&bridge,10,1000);if(write_calls==1)ok|=256;}
 seed();open();read_mode=2;r=cp_ce_net_ncm_step(&bridge,10,1000);if(r==CP_NET_IO&&!shared.online&&bridge.last_io==CPIO_RETAINED)ok|=512;
 seed();open();multi();wire_in[0]=0;r=cp_ce_net_ncm_step(&bridge,10,1000);if(r==CP_NET_INVALID&&!shared.online&&!shared.rx.write)ok|=1024;
 seed();open();shared.epoch++;r=cp_ce_net_ncm_step(&bridge,10,1000);if(r==CP_NET_STALE&&!write_calls&&!read_calls)ok|=2048;
 seed();open();lock_result=258;r=cp_ce_net_ncm_step(&bridge,10,1000);if(r==CP_NET_WAIT&&!read_calls&&!write_calls&&shared.online)ok|=4096;
 seed();open();lock_result=128;r=cp_ce_net_ncm_step(&bridge,10,1000);if(r==CP_NET_STALE&&!read_calls&&!write_calls)ok|=8192;
 seed();shared.initialized=1;shared.online=1;if(!open()&&!bridge.mapping&&!bridge.opened&&unmaps==1&&closes==3&&shared.online==1)ok|=16384;
 seed();last_error=0;if(!open()&&!bridge.mapping&&!bridge.opened&&closes==1)ok|=32768;
 seed();open();multi();cp_ce_net_ncm_step(&bridge,10,1000);txframe(64);cp_ce_net_ncm_link(&bridge,0);
 if(!shared.online&&shared.tx.read==shared.tx.write&&shared.rx.read==shared.rx.write&&!bridge.view.count&&!bridge.rx_index)ok|=65536;
 seed();params.rx_divisor=0;if(!open()&&!bridge.mapping&&!bridge.opened&&!closes)ok|=131072;params.rx_divisor=4;
 return ok;
}
