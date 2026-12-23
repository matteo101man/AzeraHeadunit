/* Phone "now playing" (Apple Media Service on the ESP32) -> G Market.
 *
 * Wire (cloud/API.md "Now playing (USB)"): vendor IN request 0x4b, 192 bytes,
 * "AZNP" v1, little endian, CRC32 (ab_crc) over bytes 0..187.
 * Published as the shared block "AzeraBridgeLab.NowPlaying.v1" in the layout
 * G Market reads (usb-sky-menu/source-replacement/ui/cloud.c GM_NOWPLAY).
 *
 * Polled at most once per second (API.md rule). Firmware without the service
 * stalls the request: then we try only every 30 s, so an old board can never
 * flood the link. A bad block is ignored (not published) and retried next time. */
#ifndef AZERA_NOWPLAY_H
#define AZERA_NOWPLAY_H
#define NP_REQUEST 0x4b
#define NP_WIRE 192
#define NP_MAGIC 0x31504e41u   /* "ANP1": the shared-block magic G Market checks */
typedef struct{uint32_t magic,size,sequence,heartbeat,playing,elapsed_ms,duration_ms,sample_tick;
 uint16_t title[96],artist[96],album[64];uint32_t reserved[4];} NPShared;   /* == GM_NOWPLAY */
static HANDLE np_mapping;static NPShared*np_shared;static DWORD np_next,np_fail;
static uint32_t np_u32(const uint8_t*p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
/* UTF-8 (BMP only) -> UTF-16, at most cap-1 units, always terminated. */
static void np_utf8(uint16_t*out,unsigned cap,const uint8_t*s,unsigned n){unsigned i=0,o=0;
 while(i<n&&o+1<cap){unsigned c=s[i];
  if(c<0x80){i++;}
  else if((c>>5)==6&&i+1<n){c=(c&31)<<6|(s[i+1]&63);i+=2;}
  else if((c>>4)==14&&i+2<n){c=(c&15)<<12|(s[i+1]&63)<<6|(s[i+2]&63);i+=3;}
  else{i+=(c>>3)==30?4:1;c='?';}   /* outside the BMP or broken: one '?' */
  if(!c)break;out[o++]=(uint16_t)c;}
 out[o]=0;}
/* 1 = a valid block was decoded into *v (flags 0 gives an empty, not-playing block). */
static int np_decode(const uint8_t*w,NPShared*v,DWORD now){unsigned tl,al;uint32_t flags,age;int32_t rate;
 if(w[0]!='A'||w[1]!='Z'||w[2]!='N'||w[3]!='P'||w[4]!=1)return 0;
 if(ab_crc(w,188)!=np_u32(w+188))return 0;
 tl=w[28];al=w[29];if(tl>80||al>76)return 0;
 ab_zero(v,sizeof*v);v->magic=NP_MAGIC;v->size=sizeof*v;v->heartbeat=now;v->sample_tick=now;
 flags=w[5];v->sequence=np_u32(w+8);
 if(!(flags&2))return 1;   /* no track: nothing to show */
 np_utf8(v->title,96,w+32,tl);np_utf8(v->artist,96,w+112,al);
 v->duration_ms=np_u32(w+12);
 rate=(int32_t)np_u32(w+20);age=np_u32(w+24);
 v->playing=(flags&4)&&w[6]==1;
 v->elapsed_ms=np_u32(w+16);if(v->playing&&rate>0&&age<600000u)v->elapsed_ms+=(uint32_t)((uint64_t)age*(uint32_t)rate/1000u);
 return 1;}
static void np_publish(const NPShared*v){
 if(!np_mapping)np_mapping=CreateFileMappingW((HANDLE)0xffffffffu,0,4,0,sizeof(NPShared),W("AzeraBridgeLab.NowPlaying.v1"));
 if(np_mapping&&!np_shared)np_shared=(NPShared*)MapViewOfFile(np_mapping,2,0,0,sizeof(NPShared));
 if(np_shared)ab_copy(np_shared,v,sizeof*v);}
/* Call from the network worker; does at most one 192-byte control transfer per call. */
static void np_poll(int(*transfer)(void*,int,unsigned,uint8_t*,unsigned)){uint8_t w[NP_WIRE];NPShared v;DWORD now=GetTickCount();
 if(np_next&&(int)(now-np_next)<0)return;
 if(!transfer(0,1,NP_REQUEST,w,NP_WIRE)){np_fail++;np_next=(now+(np_fail>=3?30000u:1000u))|1u;return;}
 np_fail=0;np_next=(now+1000u)|1u;
 /* 2.0.14: once a second while a song plays, every 2 s otherwise (G Market keeps
  * the info fresh for 5 s): each read is 3 chunked control transfers */
 if(np_decode(w,&v,now)){np_publish(&v);if(!v.playing)np_next=(now+2000u)|1u;}}
#endif
