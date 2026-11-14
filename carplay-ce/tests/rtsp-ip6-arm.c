/* Production owner/codec with explicit TCP/clock/lease boundaries. */
#include "rtsp.c"
#include "rtsp-ip6.c"
static CP_RTSP_IP6 conn;static uint32_t lease=1,state=CP_TCP_CONNECTED,read_at,read_bytes,write_limit=4096,read_limit=1024,aborts,closes,read_error,write_error,close_wait;
static uint8_t input[4096],output[4096];static uint32_t out_bytes;
static const uint8_t options[]="OPTIONS * RTSP/1.0\r\nCSeq: 1\r\n\r\n";
static void copy(void*d,const void*s,uint32_t n){uint8_t*a=d;const uint8_t*b=s;while(n--)*a++=*b++;}
uint32_t cp_ip6_tcp_state(uint32_t slot,int32_t*error){*error=0;return slot==1?state:CP_TCP_UNUSED;}
uint32_t cp_ip6_tcp_read(uint32_t slot,uint8_t*p,uint32_t cap,uint32_t*n){uint32_t k;(void)slot;*n=0;if(read_error)return read_error;k=read_bytes-read_at;if(k>cap)k=cap;if(k>read_limit)k=read_limit;copy(p,input+read_at,k);read_at+=k;*n=k;return k?CP_IP6_OK:CP_IP6_WAIT;}
uint32_t cp_ip6_tcp_write(uint32_t slot,const uint8_t*p,uint32_t n,uint32_t*sent){(void)slot;*sent=0;if(write_error)return write_error;if(n>write_limit)n=write_limit;if(out_bytes+n>sizeof output)return CP_IP6_ERROR;copy(output+out_bytes,p,n);out_bytes+=n;*sent=n;return n?CP_IP6_OK:CP_IP6_WAIT;}
uint32_t cp_ip6_tcp_close(uint32_t slot){(void)slot;closes++;if(close_wait)return CP_IP6_WAIT;state=CP_TCP_LISTENING;return 0;}
void cp_ip6_tcp_abort(uint32_t slot){(void)slot;aborts++;state=CP_TCP_LISTENING;}
static uint32_t seed(void){cp_rtsp_ip6_stop(&conn);lease=1;state=CP_TCP_CONNECTED;read_at=read_bytes=out_bytes=aborts=closes=read_error=write_error=close_wait=0;write_limit=4096;read_limit=1024;return cp_rtsp_ip6_begin(&conn,23,1,&lease)==0;}
static void push(const void*p,uint32_t n){copy(input+read_bytes,p,n);read_bytes+=n;}
static uint32_t take(uint32_t*token){const uint8_t*p;uint32_t n,i;for(i=0;i<100&&!conn.token;i++)cp_rtsp_ip6_step(&conn,100);return cp_rtsp_ip6_request(&conn,&p,&n,token);}
uint32_t Run(void){uint32_t bits=0,t,i,sequence,n;const uint8_t*p;
 if(!seed()||cp_rtsp_ip6_begin(&conn,24,1,&lease)!=CP_RTSP_INVALID)return bits;state=CP_TCP_LISTENING;cp_rtsp_ip6_stop(&conn);if(cp_rtsp_ip6_begin(&conn,23,1,&lease)!=CP_RTSP_WAIT)return bits;bits|=1;
 if(!seed())return bits;read_limit=1;push(options,sizeof options-1);if(take(&t)||!t||conn.requests!=1||conn.stream.view.cseq.bytes!=1)return bits;bits|=2;
 if(cp_rtsp_ip6_request(&conn,&p,&n,&i)!=CP_RTSP_WAIT||p||n||i||cp_rtsp_ip6_complete(&conn,24,t,200,0,0,0,0,100)!=CP_RTSP_STALE||cp_rtsp_ip6_complete(&conn,23,t+1,200,0,0,0,0,100)!=CP_RTSP_STALE)return bits;bits|=4;
 push(options,sizeof options-1);n=read_at;write_limit=0;if(cp_rtsp_ip6_complete(&conn,23,t,200,0,0,0,0,100))return bits;
 for(i=0;i<8;i++)cp_rtsp_ip6_step(&conn,100);if(read_at!=n||conn.responses||!conn.output.bytes)return bits;bits|=8;
 write_limit=1;for(i=0;i<256&&conn.responses<2;i++){cp_rtsp_ip6_step(&conn,100);if(conn.token&&!conn.taken){if(cp_rtsp_ip6_request(&conn,&p,&n,&t)||cp_rtsp_ip6_complete(&conn,23,t,470,0,0,0,0,100))return bits;}}
 if(conn.responses!=2||conn.requests!=2||conn.token||conn.output.bytes||!out_bytes)return bits;bits|=16;
 state=CP_TCP_EOF;if(cp_rtsp_ip6_step(&conn,100)!=CP_RTSP_CLOSED||conn.active||conn.lease||conn.owned||closes!=1)return bits;bits|=32;
 if(!seed())return bits;push(options,sizeof options-1);if(take(&t))return bits;sequence=conn.next_token;cp_rtsp_ip6_stop(&conn);if(aborts!=1||conn.lease||conn.token||conn.stream.bytes||conn.output.bytes)return bits;
 if(cp_rtsp_ip6_begin(&conn,24,1,&lease)!=CP_RTSP_WAIT)return bits;state=CP_TCP_CONNECTED;if(cp_rtsp_ip6_begin(&conn,24,1,&lease))return bits;read_at=0;if(take(&t)||t<=sequence)return bits;bits|=64;
 if(!seed())return bits;push(options,sizeof options-1);if(take(&t))return bits;lease=2;if(cp_rtsp_ip6_complete(&conn,23,t,200,0,0,0,0,100)!=CP_RTSP_STALE||aborts||conn.active||conn.lease)return bits;bits|=128;
 if(!seed())return bits;push(options,sizeof options-1);if(take(&t))return bits;if(cp_rtsp_ip6_step(&conn,10100)!=CP_RTSP_DEAD||conn.active||aborts!=1)return bits;bits|=256;
 if(!seed())return bits;push(options,sizeof options-1);if(take(&t)||cp_rtsp_ip6_complete(&conn,23,t,200,0,0,0,0,100))return bits;write_limit=0;if(cp_rtsp_ip6_step(&conn,10100)!=CP_RTSP_DEAD||conn.output.bytes||conn.active)return bits;bits|=512;
 if(!seed())return bits;push(options,5);state=CP_TCP_EOF;for(i=0;i<8&&conn.active;i++)cp_rtsp_ip6_step(&conn,100);if(conn.active||conn.error!=CP_RTSP_INVALID||!aborts)return bits;bits|=1024;
 if(!seed())return bits;{static const uint8_t partial[]="POST / RTSP/1.0\r\nContent-Length: 9\r\n\r\nabc";push(partial,sizeof partial-1);}state=CP_TCP_EOF;for(i=0;i<8&&conn.active;i++)cp_rtsp_ip6_step(&conn,100);if(conn.active||conn.error!=CP_RTSP_INVALID)return bits;bits|=2048;
 if(!seed())return bits;read_error=CP_IP6_ERROR;if(cp_rtsp_ip6_step(&conn,100)!=CP_RTSP_DEAD||!aborts)return bits;bits|=4096;
 if(!seed())return bits;push(options,sizeof options-1);if(take(&t)||cp_rtsp_ip6_complete(&conn,23,t,200,0,0,0,0,100))return bits;write_error=CP_IP6_ERROR;if(cp_rtsp_ip6_step(&conn,100)!=CP_RTSP_DEAD||!aborts||conn.output.bytes)return bits;bits|=8192;
 if(!seed())return bits;state=CP_TCP_EOF;close_wait=1;if(cp_rtsp_ip6_step(&conn,100)!=CP_RTSP_WAIT||!conn.closing||cp_rtsp_ip6_step(&conn,10100)!=CP_RTSP_DEAD)return bits;bits|=16384;
 if(!seed())return bits;push(options,sizeof options-1);conn.next_token=0xffffffffu;for(i=0;i<8&&conn.active;i++)cp_rtsp_ip6_step(&conn,100);if(conn.active||conn.error!=CP_RTSP_LIMIT)return bits;bits|=32768;
 return bits;
}
