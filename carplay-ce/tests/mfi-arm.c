/* Production client/IPv6 adapter with explicit TCP boundaries for faults. */
#include "mfi-client.c"
#include "mfi-ip6.c"
struct{uint8_t before[16];CP_MFI_CLIENT client;uint8_t after[16];} guard;
static CP_MFI_IP6 adapter;static CP_MFI_TRANSPORT transport;static uint32_t lease=1;
static uint8_t peer[16]={0xfe,0x80,0,0,0,0,0,0,0,0,0,0,0,0,0,1};
static uint8_t rx[8200],tx[256],out[CP_MFI_MAX];static uint32_t rx_size,rx_at,tx_size,tcp_state,opens,closes,aborts,read_limit=127,write_limit=3,write_wait,read_lie,eof;
uint32_t cp_ip6_tcp_state(uint32_t slot,int32_t*error){(void)slot;*error=0;return tcp_state;}
uint32_t cp_ip6_tcp_connect(uint32_t slot,const uint8_t*p,uint16_t port){(void)slot;(void)p;(void)port;opens++;tcp_state=CP_TCP_CONNECTING;return 0;}
uint32_t cp_ip6_tcp_write(uint32_t slot,const uint8_t*p,uint32_t n,uint32_t*got){(void)slot;if(n>write_limit)n=write_limit;if(tx_size+n>sizeof tx)return CP_IP6_ERROR;mfi_copy(tx+tx_size,p,n);tx_size+=n;*got=n;return write_wait?CP_IP6_WAIT:CP_IP6_OK;}
uint32_t cp_ip6_tcp_read(uint32_t slot,uint8_t*p,uint32_t cap,uint32_t*got){uint32_t n=rx_size-rx_at;(void)slot;*got=0;if(read_lie){*got=cap+1;return 0;}if(!n){if(eof)tcp_state=CP_TCP_EOF;return CP_IP6_WAIT;}if(n>cap)n=cap;if(n>read_limit)n=read_limit;mfi_copy(p,rx+rx_at,n);rx_at+=n;*got=n;return 0;}
uint32_t cp_ip6_tcp_close(uint32_t slot){(void)slot;closes++;tcp_state=CP_TCP_UNUSED;return 0;}
void cp_ip6_tcp_abort(uint32_t slot){(void)slot;aborts++;tcp_state=CP_TCP_UNUSED;}
uint32_t Ctx(void){return (uint32_t)(uintptr_t)&guard.client;}
uint32_t State(void){return guard.client.state;}
uint32_t TxSize(void){return tx_size;}
uint32_t Tx(void){return (uint32_t)(uintptr_t)tx;}
void Connected(void){tcp_state=CP_TCP_CONNECTED;}
void Reply(const uint8_t*p,uint32_t n){mfi_copy(rx,p,n);rx_size=n;rx_at=0;}
uint32_t Guards(void){uint32_t i;for(i=0;i<16;i++)if(guard.before[i]!=0xa5||guard.after[i]!=0xa5)return 0;return 1;}
uint32_t Seed(void){uint32_t i;cp_mfi_stop(&guard.client);mfi_zero(&guard.client,sizeof guard.client);mfi_zero(&adapter,sizeof adapter);mfi_zero(&transport,sizeof transport);lease=1;rx_size=rx_at=tx_size=tcp_state=opens=closes=aborts=write_wait=read_lie=eof=0;read_limit=127;write_limit=3;for(i=0;i<16;i++)guard.before[i]=guard.after[i]=0xa5;
 if(cp_mfi_ip6_transport(&adapter,0,peer,45333,&lease,&transport))return 1;return cp_mfi_bind(&guard.client,&transport,23);}
static uint32_t step(uint32_t count){uint32_t r=CP_MFI_WAIT;while(count--){r=cp_mfi_step(&guard.client,23,1);if(r!=CP_MFI_WAIT)break;}return r;}
uint32_t Run(void){CP_MFI_CLIENT*c=&guard.client;uint32_t bits=0,r,n,i;uint8_t data[]={0,0,2,0xab,0xcd},challenge[128];for(i=0;i<128;i++)challenge[i]=(uint8_t)i;
 Seed();if(cp_mfi_start(c,23,1,2,challenge,0,0)==CP_MFI_INVALID&&cp_mfi_start(c,23,1,2,challenge,129,0)==CP_MFI_INVALID&&!opens)bits|=1;
 Seed();if(!cp_mfi_start(c,23,1,1,0,0,0)&&c->state==CP_MFI_CONNECTING&&opens==1&&step(1)==CP_MFI_WAIT&&!tx_size)bits|=2;
 Seed();cp_mfi_start(c,23,1,1,0,0,0);tcp_state=CP_TCP_FAILED;if(step(1)==CP_MFI_IO&&closes==1&&c->state==CP_MFI_FAILED)bits|=4;
 Seed();cp_mfi_start(c,23,1,2,challenge,128,0);Connected();write_wait=1;Reply(data,sizeof data);if(!step(100)&&tx_size==131&&tx[0]==2&&!tx[1]&&tx[2]==128&&closes==1){for(i=0;i<128&&tx[i+3]==i;i++);if(i==128)bits|=8;}
 Seed();read_limit=1;cp_mfi_start(c,23,1,1,0,0,0);Connected();Reply(data,sizeof data);if(!step(20)&&!cp_mfi_take(c,23,1,out,sizeof out,&n)&&n==2&&out[0]==0xab&&out[1]==0xcd&&Guards())bits|=16;
 Seed();cp_mfi_start(c,23,1,1,0,0,0);Connected();data[0]=1;Reply(data,3);r=step(20);if(r==CP_MFI_REMOTE&&closes==1&&!c->response_bytes&&cp_mfi_start(c,23,2,1,0,0,1)==CP_MFI_REMOTE&&opens==1)bits|=32;data[0]=0;
 Seed();cp_mfi_start(c,23,1,1,0,0,0);Connected();data[1]=0x1f;data[2]=0xf7;Reply(data,3);if(step(20)==CP_MFI_LIMIT&&Guards())bits|=64;data[1]=0;
 Seed();cp_mfi_start(c,23,1,3,0,0,0);Connected();data[2]=1;data[3]=4;Reply(data,4);if(step(20)==CP_MFI_INVALID)bits|=128;
 Seed();cp_mfi_start(c,23,1,1,0,0,0);Connected();data[2]=0;Reply(data,3);if(step(20)==CP_MFI_INVALID)bits|=256;
 Seed();cp_mfi_start(c,23,1,1,0,0,0);Connected();Reply(data,2);eof=1;if(step(20)==CP_MFI_DEAD&&closes==1)bits|=512;
 Seed();cp_mfi_start(c,23,1,1,0,0,0xfffffff0u);if(cp_mfi_step(c,23,4983)==CP_MFI_WAIT&&cp_mfi_step(c,23,4984)==CP_MFI_TIMEOUT&&closes==1)bits|=1024;
 Seed();cp_mfi_start(c,23,1,1,0,0,0);Connected();r=cp_mfi_step(c,24,1);lease=2;cp_mfi_stop(c);if(r==CP_MFI_STALE&&tcp_state==CP_TCP_CONNECTED&&!closes&&!aborts&&!adapter.owned)bits|=2048;
 Seed();cp_mfi_start(c,23,1,2,challenge,128,0);cp_mfi_stop(c);for(i=0;i<sizeof c->response&&c->response[i]==0;i++);if(!c->bound&&!c->transport.context&&!c->transport.open&&!c->transport.read&&!c->token&&i==sizeof c->response&&closes==1)bits|=4096;
 Seed();cp_mfi_start(c,23,1,1,0,0,0);Connected();read_lie=1;if(step(20)==CP_MFI_INVALID&&Guards())bits|=8192;
 Seed();cp_mfi_start(c,23,1,1,0,0,0);Connected();data[2]=2;data[3]=0xab;Reply(data,5);step(20);if(cp_mfi_take(c,24,1,out,sizeof out,&n)==CP_MFI_STALE&&cp_mfi_take(c,23,2,out,sizeof out,&n)==CP_MFI_STALE&&cp_mfi_take(c,23,1,out,1,&n)==CP_MFI_LIMIT&&State()==CP_MFI_DONE&&!cp_mfi_take(c,23,1,out,sizeof out,&n)&&cp_mfi_start(c,23,1,1,0,0,1)==CP_MFI_INVALID)bits|=16384;
 Seed();tcp_state=CP_TCP_CONNECTED;if(cp_mfi_start(c,23,1,1,0,0,0)==CP_MFI_IO&&!opens&&!closes&&!aborts&&tcp_state==CP_TCP_CONNECTED)bits|=32768;
 return bits;
}
