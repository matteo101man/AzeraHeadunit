/* Production profile/dispatch/transport, explicit TCP and clock boundaries. */
#define Run TransportRun
#include "rtsp-ip6-arm.c"
#undef Run
#include "bplist.c"
#include "receiver-info.c"
#include "rtsp-unpaired.c"
static CP_BP_BUILD scratch;static CP_RECEIVER_INFO profile={"Azera Headunit","AzeraCE","Community","AZERA-LAB-ONLY","0.1-lab",0,0};
static uint32_t starts(const uint8_t*p,const char*s){uint32_t i=0;while(s[i]){if(p[i]!=(uint8_t)s[i])return 0;i++;}return 1;}
static uint32_t dispatch(const char*text,const CP_RECEIVER_INFO*cfg,CP_BP_BUILD*temp){uint32_t n=0,i;while(text[n])n++;if(!seed())return 1;push(text,n);for(i=0;i<50&&!conn.token;i++)cp_rtsp_ip6_step(&conn,100);if(!conn.token)return 2;if(cp_rtsp_unpaired_step(&conn,cfg,temp,100))return 3;for(i=0;i<50&&!conn.responses;i++)cp_rtsp_ip6_step(&conn,100);return conn.responses==1?0:4;}
uint32_t Run(void){uint32_t bits=0,t,i;if(TransportRun()!=65535)return bits;/* The preceding independent suite deliberately exhausts its token source. */conn.next_token=0;bits|=1;
 i=dispatch("GET /info RTSP/1.0\r\nCSeq: 1\r\n\r\n",&profile,&scratch);if(i)return 0x10000+i;if(!starts(output,"RTSP/1.0 200 OK\r\nContent-Type: application/x-apple-binary-plist\r\n"))return 0x20000+conn.error;if(!scratch.bytes)return 0x30000+scratch.error;bits|=2;
 if(dispatch("POST rtsp://receiver/INFO RTSP/1.0\r\nCSeq: 2\r\n\r\n",&profile,&scratch)||!starts(output,"RTSP/1.0 200 OK"))return bits;bits|=4;
 if(dispatch("GET /info RTSP/1.0\r\nContent-Length: 1\r\n\r\nx",&profile,&scratch)||!starts(output,"RTSP/1.0 400 Bad Request"))return bits;bits|=8;
 if(dispatch("SETUP /info RTSP/1.0\r\n\r\n",&profile,&scratch)||!starts(output,"RTSP/1.0 400 Bad Request"))return bits;bits|=16;
 if(dispatch("GET /info RTSP/1.0\r\n\r\n",0,&scratch)||!starts(output,"RTSP/1.0 500 Internal Server Error"))return bits;bits|=32;
 if(dispatch("GET /info RTSP/1.0\r\n\r\n",&profile,0)||!starts(output,"RTSP/1.0 500 Internal Server Error"))return bits;bits|=64;
 for(i=0;i<3;i++){const char*text=i==0?"POST /pair-setup RTSP/1.0\r\n\r\n":i==1?"POST /pair-verify RTSP/1.0\r\n\r\n":"POST /auth-setup RTSP/1.0\r\n\r\n";if(dispatch(text,&profile,&scratch)||!starts(output,"RTSP/1.0 500 Internal Server Error"))return bits;}bits|=128;
 if(dispatch("SETUP /session RTSP/1.0\r\n\r\n",&profile,&scratch)||!starts(output,"RTSP/1.0 470 Connection Authorization Required"))return bits;bits|=256;
 if(dispatch("GET /info-other RTSP/1.0\r\n\r\n",&profile,&scratch)||!starts(output,"RTSP/1.0 470 Connection Authorization Required"))return bits;bits|=512;
 if(dispatch("OPTIONS * RTSP/1.0\r\n\r\n",0,0)||!starts(output,"RTSP/1.0 200 OK"))return bits;bits|=1024;
 if(!seed())return bits;push(options,sizeof options-1);if(take(&t)||cp_rtsp_unpaired_step(&conn,&profile,&scratch,100)!=CP_RTSP_WAIT||conn.output.bytes)return bits;bits|=2048;
 if(!seed())return bits;push(options,sizeof options-1);for(i=0;i<10&&!conn.token;i++)cp_rtsp_ip6_step(&conn,100);lease=2;if(cp_rtsp_unpaired_step(&conn,&profile,&scratch,100)!=CP_RTSP_STALE||aborts)return bits;bits|=4096;
 profile.night=2;if(dispatch("GET /info RTSP/1.0\r\n\r\n",&profile,&scratch)||!starts(output,"RTSP/1.0 500 Internal Server Error")||scratch.bytes)return bits;bits|=8192;
 return bits;
}
