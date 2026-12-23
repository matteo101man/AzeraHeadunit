/* G Market's internet features through the ESP32 Wi-Fi bridge (cloud/API.md).
 *
 * One worker thread makes every request, one at a time (the gateway serves one
 * request at a time and answers 503 otherwise), through runtime/net-http.c.
 * runtime/cloud-sched.c decides when: only while the bridge's PPP link is
 * online (gm_wifi_view.network.state==AS_ONLINE), never faster than the
 * API.md minimums, and resting 30 s -> 30 min after any error or 429.
 * The UI thread never waits: it trades small fields with the worker under a
 * mutex it only tries (WaitForSingleObject(...,0)), and every file-system call
 * (\DiskA3, the USB stick) happens on the worker.
 *
 * Files:
 *   \DiskA3\GMarket\car-key.txt      X-Car-Key, made once with CryptGenRandom
 *   \DiskA3\GMarketInbox\GMarket-<v>.azup   downloaded update (.part, then rename)
 *   \DiskA3\GMarket\logstage\        logs GMarketBoot staged for upload (ops-logs.h)
 *   \DiskA3\GMarket\logupload.tmp    the single bundle POSTed to /logs, then deleted
 *   \DiskB\Music\                    synced and assistant-downloaded music (ASCII names only)
 *   \DiskB\GMarket\Chat\<conv>.txt   ChatGPT page history (UTF-8 lines "U\t", "A\t", "N\t") */
#include "../runtime/net-http.c"
#include "../runtime/cloud-sched.c"
extern U32 SetFilePointer(H,int,int*,U32);
extern U32 GetFileSize(H,U32*);
#define GM_CLOUD_KEY_FILE L("\\DiskA3\\GMarket\\car-key.txt")
#define GM_CLOUD_DIR L("\\DiskA3\\GMarket")
#define GM_CLOUD_INBOX L("\\DiskA3\\GMarketInbox")
#define GM_CLOUD_STAGE L("\\DiskA3\\GMarket\\logstage")
#define GM_CLOUD_BUNDLE L("\\DiskA3\\GMarket\\logupload.tmp")
#define GM_CLOUD_MUSIC L("\\DiskB\\Music")
#define GM_CLOUD_START_MS 15000u      /* after G Market starts: let the car link come up first */
#define GM_CHAT_DIR L("\\DiskB\\GMarket\\Chat")
#define GM_CHAT_PARENT L("\\DiskB\\GMarket")
#define GM_RADIO_MAX 40
#define GM_SYNC_MAX 40
#define GM_ART 96
#define GM_COUNTRY_MAX 220
#define GM_STATIONS_MAX 100   /* 2.0.17: one country's stations, fetched GM_STATIONS_PAGE at a time */
#define GM_STATIONS_PAGE 10
#define GM_CHAT_MSGS 40       /* messages kept on screen / loaded from a history file */
#define GM_CHAT_LIST 24       /* recent conversations listed */
#define GM_CHAT_TEXT 300      /* characters per message on the car */
#define GM_DL_QUEUE 2         /* assistant downloads waiting */
#define GM_PIECE (1u<<20)     /* big files come in 1 MB ranges: each request ends well inside the gateway's 120 s */
typedef struct{W name[48],genre[24];char url[200];short lat10,lon10;} GM_STATION;   /* lat/lon in tenths of a degree, 9990 = unknown */
typedef struct{char cc[3];unsigned char pad;U32 count;} GM_RCOUNTRY;
typedef struct{U32 who;W text[GM_CHAT_TEXT];} GM_CHAT_MSG;   /* who: 1 you, 2 ChatGPT, 3 note */
typedef struct{char conv[17];W title[44];} GM_CHAT_ITEM;
typedef struct{char name[76],fetch[24];U32 size;unsigned char sha[32];} GM_DL;
/* Now playing on the phone, from the ESP32's Apple Media Service link.
 * The bridge DLL (phone-bridge/network/nowplay.h, polled from its network worker
 * once a second) reads the ESP32's "AZNP" block (cloud/API.md "Now playing (USB)"),
 * checks its CRC, decodes the UTF-8 text and publishes this shared block
 * ("AzeraBridgeLab.NowPlaying.v1", same layout as nowplay.h NPShared). With no
 * bridge plugged in nothing writes it and the heartbeat check below ignores it. */
#define GM_NP_MAGIC 0x31504e41u   /* "ANP1" */
typedef struct{U32 magic,size,sequence,heartbeat,playing,elapsed_ms,duration_ms,sample_tick;W title[96],artist[96],album[64];U32 reserved[4];} GM_NOWPLAY;
/* UI <-> worker. Guarded by gm_cloud_guard; big buffers below use seq/taken handshakes. */
typedef struct{
 /* UI -> worker */
 U32 online,day,stop;char installed[32];
 U32 song,song_lyrics,song_seconds;W song_artist[96],song_title[96];
 U32 want_radio,want_countries,want_stations,want_sync,stations_offset;char stations_cc[3];
 U32 want_chat,chat_samples,want_chat_list,want_chat_load;char chat_conv[17],load_conv[17],chat_context[160];
 U32 want_logs,logs_auto,logs_wait_until;char logs_reason[128];
 U32 voice_ready,voice_samples;
 U32 lyrics_taken,art_taken,voice_taken;
 /* worker -> UI */
 U32 key_state,job,rest_ms,failures,last_status,last_error,ws_ready;char car_id[17];
 U32 time_seq,time_utc,time_tick;int tz_min;
 U32 weather_seq;GM_WEATHER weather;
 U32 lyrics_seq,lyrics_song,lyrics_len;int lyrics_status;
 U32 art_seq,art_song;
 U32 radio_seq,radio_count;int radio_status;GM_STATION radio[GM_RADIO_MAX];
 U32 countries_seq,country_count;int countries_status;GM_RCOUNTRY countries[GM_COUNTRY_MAX];
 U32 stations_seq,station_count,stations_total;int stations_status;char stations_of[3];GM_STATION stations[GM_STATIONS_MAX];
 U32 chat_seq;int chat_status;W chat_heard[200],chat_text[600],chat_play_name[48];char chat_play_url[200];U32 chat_sync,chat_downloads;
 U32 dl_seq;int dl_status;W dl_name[76];U32 dl_waiting;
 U32 chat_list_seq,chat_list_n;GM_CHAT_ITEM chat_list[GM_CHAT_LIST];
 U32 chat_load_seq,chat_load_n;char chat_loaded_conv[17];
 U32 sync_seq,sync_state,sync_done,sync_total,sync_failed;
 U32 update_seq,update_state;char update_version[32];
 U32 logs_seq;int logs_result;
 U32 voice_seq,voice_frames;int voice_status;W voice_text[160];
} GM_CLOUD_SHARED;
enum{GM_UPD_NONE,GM_UPD_CHECKING,GM_UPD_CURRENT,GM_UPD_DOWNLOADING,GM_UPD_READY,GM_UPD_FAILED,GM_UPD_UNMANAGED};
enum{GM_SYNC_IDLE,GM_SYNC_RUNNING,GM_SYNC_DONE,GM_SYNC_FAILED,GM_SYNC_NO_USB};
static H gm_cloud_guard,gm_cloud_stop_event,gm_cloud_thread;
static U32 gm_cloud_closing,gm_cloud_close_at,gm_cloud_started_at;
typedef struct{char name[72];U32 size;unsigned char sha[32];} GM_SYNC_FILE;
/* Everything big lives in one block allocated when the worker starts (about
 * 1.3 MB), not in the image: nothing is reserved while the cloud is unused. */
typedef struct{
 GM_CLOUD_SHARED sh,in;                                    /* shared fields; the worker's copy */
 unsigned char vout[GM_CV_ANSWER_RATE*2u*15u+2048];        /* voice answer: up to 15 s (first: 4-byte aligned) */
 short pcm[GM_CV_MAX];                                     /* the recording (ui/cloud-voice.c) */
 unsigned char lyr[65536],np_lrc[65536];                   /* worker's LRC; the UI's copy */
 unsigned char buf[32768],chunk[4096];                     /* kv bodies; file copy */
 unsigned short art_px[GM_ART*GM_ART],art_ui[GM_ART*GM_ART];unsigned char art_in[GM_ART*GM_ART*2+128];   /* RGB565 */
 GM_STATION radio_ui[GM_RADIO_MAX],stations_ui[GM_STATIONS_MAX];GM_RCOUNTRY countries_ui[GM_COUNTRY_MAX];
 GM_CHAT_MSG chat_load[GM_CHAT_MSGS],chat_ui[GM_CHAT_MSGS];GM_CHAT_ITEM chat_list_ui[GM_CHAT_LIST];   /* worker's load; the page's copies */
 char chat_line[2048];                                     /* one history line being written / read */
 unsigned char piece[GM_PIECE+16];                         /* one ranged download piece (gm_cloud_get_file) */
 GM_SYNC_FILE sync[GM_SYNC_MAX];
} GM_CLOUD_MEM;
static GM_CLOUD_MEM*gm_cm;
extern void*VirtualAlloc(void*,U32,U32,U32);
#define gm_cloud_sh (gm_cm->sh)
#define gm_cloud_lyr (gm_cm->lyr)
#define gm_cloud_art_px (gm_cm->art_px)
#define gm_cloud_vout (gm_cm->vout)
#define gm_cloud_buf (gm_cm->buf)

/* ---- worker: Winsock (ws2.dll, loaded at run time; coredll has no sockets) ---- */
static H gm_ws_lib;static int(*gm_ws_startup)(unsigned short,void*);static int(*gm_ws_cleanup)(void);
static GM_NET_OPS gm_net;
static int gm_cloud_stopping(void*unused){(void)unused;return WaitForSingleObject(gm_cloud_stop_event,0)==0;}
static U32 gm_cloud_tick(void){return GetTickCount();}
static void*gm_cf_open_write(void*c,const W*p){H f;(void)c;f=CreateFileW(p,0x40000000u,0,0,2,0x80,0);return f==(H)0xffffffffu?0:f;}
static void*gm_cf_open_read(void*c,const W*p,U32*size){H f;U32 hi=0;(void)c;f=CreateFileW(p,0x80000000u,1,0,3,0x80,0);if(f==(H)0xffffffffu)return 0;
 *size=GetFileSize(f,&hi);if(hi||*size==0xffffffffu){CloseHandle(f);return 0;}return f;}
static int gm_cf_write(void*f,const void*d,U32 n){U32 w=0;return WriteFile(f,d,n,&w,0)&&w==n;}
static int gm_cf_read(void*f,void*d,U32 n,U32*got){*got=0;return ReadFile(f,d,n,got,0);}
static int gm_cf_close(void*f,int flush){int ok=1;if(flush)ok=FlushFileBuffers(f);return CloseHandle(f)&&ok;}
static int gm_cf_delete(void*c,const W*p){(void)c;return DeleteFileW(p);}
static int gm_cf_rename(void*c,const W*a,const W*b){(void)c;return MoveFileW(a,b);}
static int gm_cloud_bind(void){unsigned char wsa[512];
 gm_ws_lib=LoadLibraryW(L("ws2.dll"));if(!gm_ws_lib)return 0;
 gm_ws_startup=(void*)GetProcAddressW(gm_ws_lib,L("WSAStartup"));gm_ws_cleanup=(void*)GetProcAddressW(gm_ws_lib,L("WSACleanup"));
 gm_net.socket=(void*)GetProcAddressW(gm_ws_lib,L("socket"));gm_net.connect=(void*)GetProcAddressW(gm_ws_lib,L("connect"));
 gm_net.ioctl=(void*)GetProcAddressW(gm_ws_lib,L("ioctlsocket"));gm_net.select=(void*)GetProcAddressW(gm_ws_lib,L("select"));
 gm_net.send=(void*)GetProcAddressW(gm_ws_lib,L("send"));gm_net.recv=(void*)GetProcAddressW(gm_ws_lib,L("recv"));
 gm_net.close=(void*)GetProcAddressW(gm_ws_lib,L("closesocket"));gm_net.error=(void*)GetProcAddressW(gm_ws_lib,L("WSAGetLastError"));
 gm_net.tick=gm_cloud_tick;gm_net.stopping=gm_cloud_stopping;gm_net.fopen_write=gm_cf_open_write;gm_net.fopen_read=gm_cf_open_read;
 gm_net.fwrite=gm_cf_write;gm_net.fread=gm_cf_read;gm_net.fclose=gm_cf_close;gm_net.fdelete=gm_cf_delete;gm_net.frename=gm_cf_rename;
 if(!gm_ws_startup||!gm_ws_cleanup||!gm_net.socket||!gm_net.connect||!gm_net.ioctl||!gm_net.select||!gm_net.send||!gm_net.recv||!gm_net.close||!gm_net.error){FreeLibrary(gm_ws_lib);gm_ws_lib=0;return 0;}
 gn_zero(wsa,sizeof wsa);if(gm_ws_startup(0x202,wsa)){FreeLibrary(gm_ws_lib);gm_ws_lib=0;return 0;}
 return 1;}

/* ---- worker: the car key ---- */
static char gm_cloud_key[65];
static int gm_cloud_random(unsigned char r[32]){H core=GetModuleHandleW(L("coredll.dll"));U32 prov=0;int ok=0;
 int(*acquire)(U32*,const W*,const W*,U32,U32)=(void*)oemexport(core,L("CryptAcquireContextW"));
 int(*gen)(U32,U32,unsigned char*)=(void*)oemexport(core,L("CryptGenRandom"));int(*release)(U32,U32)=(void*)oemexport(core,L("CryptReleaseContext"));
 int(*cegen)(U32,unsigned char*)=(void*)oemexport(core,L("CeGenRandom"));
 if(acquire&&gen&&release&&acquire(&prov,0,0,1,0xf0000000u)){ok=gen(prov,32,r);release(prov,0);}   /* PROV_RSA_FULL, CRYPT_VERIFYCONTEXT */
 if(!ok&&cegen)ok=cegen(32,r);
 {U32 i,nz=0;for(i=0;i<32;i++)nz|=r[i];if(!nz)ok=0;}return ok;}
/* 1 ready, 2 cannot (no randomness / unwritable / damaged file: never re-keyed silently). */
static U32 gm_cloud_key_load(void){H f;char t[96];U32 n=0;unsigned char r[32];
 f=CreateFileW(GM_CLOUD_KEY_FILE,0x80000000u,1,0,3,0x80,0);
 if(f!=(H)0xffffffffu){ReadFile(f,t,sizeof t,&n,0);CloseHandle(f);
  if(gn_key_valid(t,n,gm_cloud_key))return 1;logline(L("Cloud: car-key.txt is damaged; left alone (delete it to make a new key, then register it again)."));return 2;}
 CreateDirectoryW(GM_CLOUD_DIR,0);
 if(!gm_cloud_random(r)){logline(L("Cloud: no random source for a car key."));return 2;}
 gn_key_from_random(r,gm_cloud_key);gn_zero(r,sizeof r);
 f=CreateFileW(GM_CLOUD_KEY_FILE,0x40000000u,0,0,1,0x80,0);   /* CREATE_NEW: never overwrite */
 if(f==(H)0xffffffffu){gn_zero(gm_cloud_key,sizeof gm_cloud_key);return 2;}
 {U32 w=0;char line[68];int ok;gn_copy(line,gm_cloud_key,64);line[64]='\r';line[65]='\n';ok=WriteFile(f,line,66,&w,0)&&w==66&&FlushFileBuffers(f);CloseHandle(f);
  if(!ok){DeleteFileW(GM_CLOUD_KEY_FILE);gn_zero(gm_cloud_key,sizeof gm_cloud_key);return 2;}}
 logline(L("Cloud: new car key made (car-key.txt). Register its SHA-256 (Information page) in Firestore cars/."));return 1;}
/* Car ID = SHA-256(key) in hex: the Firestore document cars/{id} that enables
 * this car. Not secret, so it is written to car-id.txt (copied with the logs to
 * the USB stick) and the runtime log; the screen shows its first 16 digits. */
static void gm_cloud_car_id(char out[17]){GN_SHA s;unsigned char h[32];static const char hx[]="0123456789abcdef";char full[68];int i;
 gn_sha_init(&s);gn_sha_add(&s,gm_cloud_key,64);gn_sha_done(&s,h);for(i=0;i<32;i++){full[i*2]=hx[h[i]>>4];full[i*2+1]=hx[h[i]&15];}
 gn_copy(out,full,16);out[16]=0;full[64]='\r';full[65]='\n';
 if(GetFileAttributesW(L("\\DiskA3\\GMarket\\car-id.txt"))==0xffffffffu){H f=CreateFileW(L("\\DiskA3\\GMarket\\car-id.txt"),0x40000000u,0,0,2,0x80,0);U32 w=0;if(f!=(H)0xffffffffu){WriteFile(f,full,66,&w,0);FlushFileBuffers(f);CloseHandle(f);}}
 {W line[100],*o=controller_copy(line,L("Cloud: car ID (register as Firestore cars/<ID>): "));for(i=0;i<64;i++)*o++=(W)full[i];*o=0;logline(line);}}

/* ---- worker helpers ---- */
static GC_SCHED gm_cs;static U32 gm_cloud_job_day;
static void gm_cloud_lock(void){WaitForSingleObject(gm_cloud_guard,2000);}
static void gm_cloud_unlock(void){ReleaseMutex(gm_cloud_guard);}
static void gm_cloud_status(U32 job,const GN_RESULT*r){gm_cloud_lock();gm_cloud_sh.job=job;gm_cloud_sh.last_status=(U32)r->status;gm_cloud_sh.last_error=(U32)r->error;
 gm_cloud_sh.failures=gm_cs.failures;gm_cloud_sh.rest_ms=gc_rest_left(&gm_cs,GetTickCount());gm_cloud_unlock();}
/* One request for a job: counts it, makes it, settles the backoff. */
static void gm_cloud_call(int job,U32 song,GN_REQUEST*q,GN_RESULT*r){
 q->key=gm_cloud_key;if(!q->total_ms)q->total_ms=30000;if(!q->idle_ms)q->idle_ms=15000;
 gc_begin(&gm_cs,job,GetTickCount(),song,gm_cloud_job_day);
 gm_cloud_lock();gm_cloud_sh.job=(U32)job+1;gm_cloud_unlock();
 gn_request(&gm_net,q,r);
 if(r->error!=GN_ERR_STOPPED)gc_end(&gm_cs,job,GetTickCount(),r->status,r->status!=0,r->retry_after);
 if(r->status==401){static U32 told;if(!told){told=1;logline(L("Cloud: 401 - this car key is not registered (or disabled) in Firestore cars/."));}}
 gm_cloud_status(0,r);}
static int gm_cloud_get(int job,U32 song,const char*path,unsigned char*out,U32 cap,GN_RESULT*r){GN_REQUEST q;
 gn_zero(&q,sizeof q);q.method="GET";q.path=path;q.out=out;q.out_cap=cap;gm_cloud_call(job,song,&q,r);return r->error==GN_OK&&r->status==200;}
static char*gm_cloud_q(char*o,const char*end,const char*name,const W*v){o=gn_cat(o,end,name);return gn_url_add(o,end,v);}
static int gm_cloud_ascii_name(const char*s,int allow_lrc){U32 n=0,dot=0;
 if(!s[0]||s[0]=='.'||s[0]==' ')return 0;
 for(n=0;s[n];n++){char c=s[n];if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c==' '||c=='.'||c=='_'||c=='-'||c=='('||c==')'))return 0;if(c=='.')dot=n;if(n>=70)return 0;}
 if(!dot)return 0;
 {const char*e=s+dot+1;static const char*ok[]={"mp3","m4a","aac","flac","wav","lrc",0};int k;for(k=0;ok[k];k++){int i=0;while(ok[k][i]&&gn_lower(e[i])==ok[k][i])i++;if(!ok[k][i]&&!e[i])return k<5||allow_lrc;}}
 return 0;}
static void gm_cloud_wpath(W*out,const W*dir,const char*name){U32 i=0,k;for(k=0;dir[k]&&i<250;k++)out[i++]=dir[k];out[i++]='\\';for(k=0;name[k]&&i<298;k++)out[i++]=(W)(unsigned char)name[k];out[i]=0;}
static int gm_cloud_exists(const W*p,U32*size){H f;U32 hi=0;if(GetFileAttributesW(p)==0xffffffffu)return 0;
 if(size){f=CreateFileW(p,0x80000000u,1,0,3,0x80,0);*size=0;if(f!=(H)0xffffffffu){*size=GetFileSize(f,&hi);CloseHandle(f);}}return 1;}
static int gm_cloud_usb(void){U32 a=GetFileAttributesW(L("\\DiskB"));return a!=0xffffffffu&&(a&16);}

/* A whole file (size and SHA-256 known) in 1 MB ranges into "<dst>.part", checked,
 * then renamed to dst. The cloud serves at most 4 MB per request (cloud/API.md) and the
 * gateway caps each request at 120 s, so one GET could never bring a large song or
 * update. r reports the last request; 1 = the file is complete and verified. */
static int gm_cloud_get_file(int job,const char*path,const W*dst,U32 size,const unsigned char*sha,GN_RESULT*r){W part[300];H f;GN_SHA s;U32 off=0,i,w;unsigned char h[32];
 gn_zero(r,sizeof*r);if(!size){r->error=GN_ERR_ARG;return 0;}
 for(i=0;dst[i]&&i<290;i++)part[i]=dst[i];part[i++]='.';part[i++]='p';part[i++]='a';part[i++]='r';part[i++]='t';part[i]=0;
 f=CreateFileW(part,0x40000000u,0,0,2,0x80,0);if(f==(H)0xffffffffu){r->error=GN_ERR_FILE;return 0;}
 gn_sha_init(&s);
 while(off<size){GN_REQUEST q;U32 n=size-off>GM_PIECE?GM_PIECE:size-off;
  if(gm_cloud_stopping(0)){r->error=GN_ERR_STOPPED;break;}
  gn_zero(&q,sizeof q);q.method="GET";q.path=path;q.out=gm_cm->piece;q.out_cap=GM_PIECE+8;q.range_from=off;q.range_to=off+n-1;q.total_ms=115000;q.idle_ms=30000;
  gm_cloud_call(job,0,&q,r);
  if(r->error||(r->status!=206&&!(r->status==200&&!off&&n==size))||r->bytes!=n){if(!r->error)r->error=GN_ERR_TRUNCATED;break;}
  if(!WriteFile(f,gm_cm->piece,n,&w,0)||w!=n){r->error=GN_ERR_FILE;break;}
  gn_sha_add(&s,gm_cm->piece,n);off+=n;}
 if(off==size){gn_sha_done(&s,h);for(i=0;i<32&&h[i]==sha[i];i++){}if(i<32&&!r->error)r->error=GN_ERR_HASH;}
 if(!FlushFileBuffers(f)&&!r->error)r->error=GN_ERR_FILE;CloseHandle(f);
 if(off!=size||r->error){DeleteFileW(part);return 0;}
 DeleteFileW(dst);if(!MoveFileW(part,dst)){DeleteFileW(part);r->error=GN_ERR_FILE;return 0;}
 r->status=200;return 1;}

/* ---- jobs ---- */
static void gm_cloud_time(void){GN_RESULT r;char v[24];int ok;
 if(!gm_cloud_get(GC_TIME,0,"/time",gm_cloud_buf,sizeof gm_cloud_buf,&r))return;
 {U32 utc=0;int tz=0,t_ok=0;
  if(gn_kv((char*)gm_cloud_buf,r.bytes,"utc",v,sizeof v)>0)utc=gn_atou(v,&ok),t_ok=ok;
  if(t_ok&&gn_kv((char*)gm_cloud_buf,r.bytes,"tz_offset_min",v,sizeof v)>0)tz=gn_atoi(v,&ok),t_ok=ok;else t_ok=0;
  if(!t_ok)return;gm_cloud_lock();gm_cloud_sh.time_utc=utc;gm_cloud_sh.tz_min=tz;gm_cloud_sh.time_tick=GetTickCount();gm_cloud_sh.time_seq++;gm_cloud_unlock();}}
static void gm_cloud_weather(void){GN_RESULT r;GM_WEATHER w;char v[96];int ok,i;static const char*nums[]={"temp_f","temp_c","hi_f","lo_f","rain_pct","code"};int*dst[6];
 if(!gm_cloud_get(GC_WEATHER,0,"/weather",gm_cloud_buf,sizeof gm_cloud_buf,&r))return;
 gn_zero(&w,sizeof w);dst[0]=&w.temp_f;dst[1]=&w.temp_c;dst[2]=&w.hi_f;dst[3]=&w.lo_f;dst[4]=&w.rain;dst[5]=&w.code;
 for(i=0;i<6;i++){if(gn_kv((char*)gm_cloud_buf,r.bytes,nums[i],v,sizeof v)<=0){if(i<2||i==5)return;continue;}*dst[i]=gn_atoi(v,&ok);if(!ok&&(i<2||i==5))return;}
 if(w.temp_f<-80||w.temp_f>150)return;
 if(gn_kv((char*)gm_cloud_buf,r.bytes,"city",v,sizeof v)>0)gn_utf8_to_w(v,gn_len(v),w.city,32);
 if(gn_kv((char*)gm_cloud_buf,r.bytes,"text",v,sizeof v)>0)gn_utf8_to_w(v,gn_len(v),w.text,32);
 if(gn_kv((char*)gm_cloud_buf,r.bytes,"updated",v,sizeof v)>0)w.updated=gn_atou(v,&ok);
 w.valid=1;gm_cloud_lock();gm_cloud_sh.weather=w;gm_cloud_sh.weather_seq++;gm_cloud_unlock();}
static void gm_cloud_lyrics(U32 song,const W*artist,const W*title,U32 seconds){static char path[960];char*o=path,*end=path+sizeof path-1;GN_REQUEST q;GN_RESULT r;
 o=gm_cloud_q(o,end,"/lyrics?artist=",artist);o=gm_cloud_q(o,end,"&title=",title);o=gn_cat(o,end,"&duration=");gn_utoa(o,end,seconds);
 gn_zero(&q,sizeof q);q.method="GET";q.path=path;q.out=gm_cloud_lyr;q.out_cap=sizeof gm_cloud_lyr;gm_cloud_call(GC_LYRICS,song,&q,&r);
 if(r.status!=200&&r.status!=404)return;
 gm_cloud_lock();gm_cloud_sh.lyrics_song=song;gm_cloud_sh.lyrics_status=r.error?-1:r.status;gm_cloud_sh.lyrics_len=r.status==200&&!r.error?r.bytes:0;gm_cloud_sh.lyrics_seq++;gm_cloud_unlock();}
static void gm_cloud_art(U32 song,const W*artist,const W*title){static char path[960];unsigned char*a=gm_cm->art_in;char*o=path,*end=path+sizeof path-1;GN_REQUEST q;GN_RESULT r;U32 e=0,w=0,h=0;
 o=gm_cloud_q(o,end,"/art?artist=",artist);o=gm_cloud_q(o,end,"&title=",title);gn_cat(o,end,"&size=96");
 gn_zero(&q,sizeof q);q.method="GET";q.path=path;q.out=a;q.out_cap=sizeof gm_cm->art_in;gm_cloud_call(GC_ART,song,&q,&r);
 if(r.error||r.status!=200)return;
 while(e<r.bytes&&e<64&&a[e]!='\n')e++;if(e>=r.bytes||a[e]!='\n')return;
 {U32 i;for(i=0;i+2<e;i++){int ok;if(a[i]=='w'&&a[i+1]=='=')w=gn_atou((char*)a+i+2,&ok);if(a[i]=='h'&&a[i+1]=='=')h=gn_atou((char*)a+i+2,&ok);}}
 if(w!=GM_ART||h!=GM_ART||r.bytes-e-1!=GM_ART*GM_ART*2)return;
 {U32 i;const unsigned char*p=a+e+1;gm_cloud_lock();for(i=0;i<GM_ART*GM_ART;i++)gm_cloud_art_px[i]=(unsigned short)(p[i*2]|p[i*2+1]<<8);gm_cloud_sh.art_song=song;gm_cloud_sh.art_seq++;gm_cloud_unlock();}}
/* "station=<name>|<http url>|<genre>[|<lat>|<lon>|<id>]" lines -> st[] (plain http only: the car does no TLS). */
static U32 gm_cloud_parse_stations(const char*b,U32 bytes,GM_STATION*st,U32 max){U32 n=0,pos=0;char v[420],f[200];
 while(n<max&&gn_kv_next(b,bytes,&pos,"station",v,sizeof v)>=0){U32 i;int bad=0,ok;
  gn_zero(&st[n],sizeof st[n]);st[n].lat10=st[n].lon10=9990;if(gn_field(v,1,f,sizeof f)<8)continue;
  if(gn_lower(f[0])!='h'||gn_lower(f[1])!='t'||gn_lower(f[2])!='t'||gn_lower(f[3])!='p'||f[4]!=':'||f[5]!='/'||f[6]!='/')continue;
  for(i=0;f[i];i++)if((unsigned char)f[i]<=' '||(unsigned char)f[i]>=127)bad=1;if(bad)continue;
  gn_copy(st[n].url,f,gn_len(f)+1);
  if(gn_field(v,0,f,sizeof f)<=0)continue;gn_utf8_to_w(f,gn_len(f),st[n].name,48);
  if(gn_field(v,2,f,sizeof f)>0)gn_utf8_to_w(f,gn_len(f),st[n].genre,24);
  /* "48.86" -> 488 (tenths); "999" = unknown */
  {int k;for(k=0;k<2;k++){if(gn_field(v,3+k,f,sizeof f)>0){int neg=f[0]=='-',whole,tenth=0;char*p=f+neg;U32 j=0;while(p[j]&&p[j]!='.')j++;
     {char c=p[j];p[j]=0;whole=gn_atoi(p,&ok);p[j]=c;}if(p[j]=='.'&&p[j+1]>='0'&&p[j+1]<='9')tenth=p[j+1]-'0';
     if(ok&&whole<=180){int t=(whole*10+tenth)*(neg?-1:1);if(k)st[n].lon10=(short)t;else st[n].lat10=(short)t;}}}}
  if(st[n].lat10<-900||st[n].lat10>900||st[n].lon10<-1800||st[n].lon10>1800)st[n].lat10=st[n].lon10=9990;
  n++;}
 return n;}
static void gm_cloud_radio(void){GN_RESULT r;GM_STATION st[GM_RADIO_MAX];U32 n;
 if(!gm_cloud_get(GC_RADIO,0,"/radio",gm_cloud_buf,sizeof gm_cloud_buf,&r)){gm_cloud_lock();gm_cloud_sh.radio_status=r.status?r.status:-1;gm_cloud_sh.radio_seq++;gm_cloud_unlock();return;}
 n=gm_cloud_parse_stations((char*)gm_cloud_buf,r.bytes,st,GM_RADIO_MAX);
 gm_cloud_lock();gn_copy(gm_cloud_sh.radio,st,sizeof st);gm_cloud_sh.radio_count=n;gm_cloud_sh.radio_status=200;gm_cloud_sh.radio_seq++;gm_cloud_unlock();}
/* Globe: countries that have stations ("country=<CC>|<name>|<count>|<lat>|<lon>"). */
static void gm_cloud_countries(void){GN_RESULT r;static GM_RCOUNTRY c[GM_COUNTRY_MAX];U32 n=0,pos=0;char v[160],f[48];
 if(!gm_cloud_get(GC_RADIO,0,"/radio/countries",gm_cloud_buf,sizeof gm_cloud_buf,&r)){gm_cloud_lock();gm_cloud_sh.countries_status=r.status?r.status:-1;gm_cloud_sh.countries_seq++;gm_cloud_unlock();return;}
 while(n<GM_COUNTRY_MAX&&gn_kv_next((char*)gm_cloud_buf,r.bytes,&pos,"country",v,sizeof v)>=0){int ok;
  if(gn_field(v,0,f,sizeof f)!=2||f[0]<'A'||f[0]>'Z'||f[1]<'A'||f[1]>'Z')continue;
  gn_zero(&c[n],sizeof c[n]);c[n].cc[0]=f[0];c[n].cc[1]=f[1];
  if(gn_field(v,2,f,sizeof f)>0)c[n].count=gn_atou(f,&ok);n++;}
 gm_cloud_lock();gn_copy(gm_cloud_sh.countries,c,sizeof c);gm_cloud_sh.country_count=n;gm_cloud_sh.countries_status=200;gm_cloud_sh.countries_seq++;gm_cloud_unlock();}
/* Globe: one country's stations, with coordinates when known. 2.0.17: a page of
 * GM_STATIONS_PAGE at a time ("total=", "offset=" then station lines), appended to
 * the pages already loaded; a backend without paging sends its whole list (up to 40,
 * no "total="), which is then taken as complete. A failed page keeps the earlier ones. */
static void gm_cloud_stations(const char*cc,U32 off){GN_RESULT r;static GM_STATION st[GM_STATIONS_MAX];static U32 have,total;static char of[3];static char path[80];U32 n;char v[24];int ok;
 {char*o=gn_cat(path,path+sizeof path-1,"/radio/stations?country=");o[0]=cc[0];o[1]=cc[1];o[2]=0;o+=2;
  o=gn_cat(o,path+sizeof path-1,"&offset=");o=gn_utoa(o,path+sizeof path-1,off);o=gn_cat(o,path+sizeof path-1,"&limit=");gn_utoa(o,path+sizeof path-1,GM_STATIONS_PAGE);}
 if(of[0]!=cc[0]||of[1]!=cc[1]){have=total=0;of[0]=cc[0];of[1]=cc[1];of[2]=0;}
 if(!off)have=total=0;
 if(off>have)off=have;
 if(!gm_cloud_get(GC_STATIONS,0,path,gm_cloud_buf,sizeof gm_cloud_buf,&r)){gm_cloud_lock();gm_cloud_sh.stations_status=r.status?r.status:-1;gm_cloud_sh.stations_of[0]=cc[0];gm_cloud_sh.stations_of[1]=cc[1];gm_cloud_sh.stations_of[2]=0;gm_cloud_sh.stations_seq++;gm_cloud_unlock();return;}
 if(gn_kv((char*)gm_cloud_buf,r.bytes,"total",v,sizeof v)>0){total=gn_atou(v,&ok);if(!ok)total=0;if(total>GM_STATIONS_MAX)total=GM_STATIONS_MAX;
  n=gm_cloud_parse_stations((char*)gm_cloud_buf,r.bytes,st+off,GM_STATIONS_MAX-off);have=off+n;if(!n||have>total)total=have;}
 else{n=gm_cloud_parse_stations((char*)gm_cloud_buf,r.bytes,st,GM_STATIONS_MAX);have=total=n;}   /* backend without paging */
 gm_cloud_lock();gn_copy(gm_cloud_sh.stations,st,sizeof st);gm_cloud_sh.station_count=have;gm_cloud_sh.stations_total=total;gm_cloud_sh.stations_status=200;
 gm_cloud_sh.stations_of[0]=cc[0];gm_cloud_sh.stations_of[1]=cc[1];gm_cloud_sh.stations_of[2]=0;gm_cloud_sh.stations_seq++;gm_cloud_unlock();}

/* ---- ChatGPT page (ui/chat.c) ----
 * History: \DiskB\GMarket\Chat\<conv>.txt, one UTF-8 line per message: "U\t" you,
 * "A\t" ChatGPT, "N\t" a note (download saved, station started). The worker does
 * every file call (a stuck stick must not freeze the screen). */
static int gm_chat_cmp(const char*a,const char*b){while(*a&&*a==*b){a++;b++;}return (int)(unsigned char)*a-(int)(unsigned char)*b;}
static void gm_chat_path(W*out,const char*conv){char n[24];U32 i=0;while(conv[i]&&i<16){n[i]=conv[i];i++;}n[i++]='.';n[i++]='t';n[i++]='x';n[i++]='t';n[i]=0;gm_cloud_wpath(out,GM_CHAT_DIR,n);}
static int gm_chat_conv_ok(const char*c){U32 i;for(i=0;c[i];i++)if(!((c[i]>='0'&&c[i]<='9')||(c[i]>='a'&&c[i]<='f'))||i>=16)return 0;return i>=8;}
/* W text -> UTF-8 (tabs/newlines become spaces) */
static U32 gm_chat_utf8(const W*s,char*o,U32 cap){U32 n=0;while(*s&&n+4<cap){U32 c=*s++;if(c=='\t'||c=='\r'||c=='\n')c=' ';
  if(c<0x80)o[n++]=(char)c;else if(c<0x800){o[n++]=(char)(0xc0|c>>6);o[n++]=(char)(0x80|(c&63));}else{o[n++]=(char)(0xe0|c>>12);o[n++]=(char)(0x80|((c>>6)&63));o[n++]=(char)(0x80|(c&63));}}
 o[n]=0;return n;}
static void gm_chat_append(const char*conv,char who,const W*text){W p[300];H f;U32 n,w=0;char*l=gm_cm->chat_line;
 if(!gm_cloud_usb()||!gm_chat_conv_ok(conv))return;
 CreateDirectoryW(GM_CHAT_PARENT,0);CreateDirectoryW(GM_CHAT_DIR,0);gm_chat_path(p,conv);
 l[0]=who;l[1]='\t';n=2+gm_chat_utf8(text,l+2,sizeof gm_cm->chat_line-4);l[n++]='\r';l[n++]='\n';
 f=CreateFileW(p,0x40000000u,1,0,4,0x80,0);if(f==(H)0xffffffffu)return;   /* OPEN_ALWAYS */
 SetFilePointer(f,0,0,2);WriteFile(f,l,n,&w,0);FlushFileBuffers(f);CloseHandle(f);}
/* Reads at most 64 KB from the end of a history file into gm_cloud_buf. */
static U32 gm_chat_read(const char*conv,U32 cap){W p[300];H f;U32 size,hi=0,got=0,start;
 gm_chat_path(p,conv);f=CreateFileW(p,0x80000000u,1,0,3,0x80,0);if(f==(H)0xffffffffu)return 0;
 size=GetFileSize(f,&hi);if(hi||size==0xffffffffu){CloseHandle(f);return 0;}
 start=size>cap-1?size-(cap-1):0;if(start)SetFilePointer(f,(int)start,0,0);
 if(!ReadFile(f,gm_cloud_buf,cap-1,&got,0))got=0;CloseHandle(f);gm_cloud_buf[got]=0;return got;}
static void gm_cloud_chat_load(const char*conv){U32 n=gn_len((char*)gm_cloud_buf),at=0,count=0,got;GM_CHAT_MSG*m=gm_cm->chat_load;(void)n;
 got=gm_cloud_usb()&&gm_chat_conv_ok(conv)?gm_chat_read(conv,sizeof gm_cloud_buf<65536u?sizeof gm_cloud_buf:65536u):0;
 /* keep the last GM_CHAT_MSGS complete lines */
 {U32 lines=0,i;for(i=0;i<got;i++)if(gm_cloud_buf[i]=='\n')lines++;
  while(at<got&&lines>GM_CHAT_MSGS){if(gm_cloud_buf[at++]=='\n')lines--;}}
 while(at<got&&count<GM_CHAT_MSGS){U32 e=at;char who;while(e<got&&gm_cloud_buf[e]!='\n')e++;
  who=(char)gm_cloud_buf[at];
  if(e-at>2&&gm_cloud_buf[at+1]=='\t'&&(who=='U'||who=='A'||who=='N')){U32 len=e-at-2;if(len&&gm_cloud_buf[at+2+len-1]=='\r')len--;
   gm_cloud_lock();m[count].who=who=='U'?1u:who=='A'?2u:3u;gn_utf8_to_w((char*)gm_cloud_buf+at+2,len,m[count].text,GM_CHAT_TEXT);gm_cloud_unlock();count++;}
  at=e+1;}
 gm_cloud_lock();gm_cloud_sh.chat_load_n=count;gn_copy(gm_cloud_sh.chat_loaded_conv,conv,17);gm_cloud_sh.chat_load_seq++;gm_cloud_unlock();}
/* Newest conversations first (names are hex start times, so names sort by age). */
static void gm_cloud_chat_list(void){static GM_CHAT_ITEM items[GM_CHAT_LIST];U32 n=0,i,j;W pat[300];GM_STORAGE_FIND fd;H h;
 if(gm_cloud_usb()){gm_cloud_wpath(pat,GM_CHAT_DIR,"*.txt");h=FindFirstFileW(pat,&fd);
  if(h!=(H)0xffffffffu){do{char conv[17];U32 k=0;GM_CHAT_ITEM it;if(fd.attr&16)continue;
    while(fd.name[k]&&fd.name[k]!='.'&&k<16){conv[k]=(char)fd.name[k];k++;}conv[k]=0;if(!gm_chat_conv_ok(conv))continue;
    gn_zero(&it,sizeof it);gn_copy(it.conv,conv,17);
    /* insert sorted, newest (largest) first */
    for(i=0;i<n&&gm_chat_cmp(items[i].conv,conv)>0;i++){}
    if(i>=GM_CHAT_LIST)continue;
    for(j=n<GM_CHAT_LIST?n:GM_CHAT_LIST-1;j>i;j--)items[j]=items[j-1];items[i]=it;if(n<GM_CHAT_LIST)n++;}while(FindNextFileW(h,&fd));FindClose(h);}}
 /* title = start of the first question */
 for(i=0;i<n;i++){U32 got=gm_chat_read(items[i].conv,2048),k=0;
  while(k+2<got&&!(gm_cloud_buf[k]=='U'&&gm_cloud_buf[k+1]=='\t')){while(k<got&&gm_cloud_buf[k]!='\n')k++;k++;}
  if(k+2<got){U32 e=k+2;while(e<got&&gm_cloud_buf[e]!='\r'&&gm_cloud_buf[e]!='\n'&&e-k<120)e++;gn_utf8_to_w((char*)gm_cloud_buf+k+2,e-k-2,items[i].title,44);}
  else gn_utf8_to_w("(empty)",7,items[i].title,44);}
 gm_cloud_lock();gn_copy(gm_cloud_sh.chat_list,items,sizeof items);gm_cloud_sh.chat_list_n=n;gm_cloud_sh.chat_list_seq++;gm_cloud_unlock();}
/* Assistant downloads, one per worker turn (GC_FILE): GET /fetch/file -> \DiskB\Music\<name>. */
static GM_DL gm_dl_queue[GM_DL_QUEUE];static U32 gm_dl_count;static char gm_dl_conv[17];
static void gm_cloud_dl_publish(int status,const char*name){gm_cloud_lock();gm_cloud_sh.dl_status=status;gn_utf8_to_w(name,gn_len(name),gm_cloud_sh.dl_name,76);gm_cloud_sh.dl_waiting=gm_dl_count;gm_cloud_sh.dl_seq++;gm_cloud_unlock();}
static void gm_cloud_dl_step(void){GM_DL d=gm_dl_queue[0];GN_REQUEST q;GN_RESULT r;static char path[64];W dst[300],note[120],*o;U32 i;
 for(i=1;i<gm_dl_count;i++)gm_dl_queue[i-1]=gm_dl_queue[i];gm_dl_count--;
 if(!gm_cloud_usb()){gm_cloud_dl_publish(-2,d.name);return;}
 CreateDirectoryW(GM_CLOUD_MUSIC,0);gm_cloud_wpath(dst,GM_CLOUD_MUSIC,d.name);
 {char*e=gn_cat(path,path+sizeof path-1,"/fetch/file?id=");gn_cat(e,path+sizeof path-1,d.fetch);}
 (void)q;
 {int ok=gm_cloud_get_file(GC_FILE,path,dst,d.size,d.sha,&r);
  o=controller_copy(note,ok?L("Saved to Music: "):L("Download failed: "));gn_utf8_to_w(d.name,gn_len(d.name),o,(U32)(note+119-o));
  if(gm_dl_conv[0])gm_chat_append(gm_dl_conv,'N',note);
  gm_cloud_dl_publish(ok?1:-1,d.name);}}
/* One question: POST /chat with the recording; append the exchange to the history. */
static void gm_cloud_chat(const short*pcm,U32 samples,const char*conv,const char*context){GN_REQUEST q;GN_RESULT r;static char path[400],v[2048];char f[120];U32 pos=0,dl=0;int ok;   /* v: a 600-character answer can be 1800 UTF-8 bytes */
 static W heard[200],text[600],pname[48];static char purl[200];U32 sync=0;
 {char*o=gn_cat(path,path+sizeof path-1,"/chat?rate=16000&conv=");o=gn_cat(o,path+sizeof path-1,conv);o=gn_cat(o,path+sizeof path-1,"&context=");
  {W wc[160];U32 i;for(i=0;context[i]&&i<159;i++)wc[i]=(W)(unsigned char)context[i];wc[i]=0;gn_url_add(o,path+sizeof path-1,wc);}}
 gn_zero(&q,sizeof q);q.method="POST";q.path=path;q.body=pcm;q.body_len=samples*2;q.out=gm_cloud_buf;q.out_cap=sizeof gm_cloud_buf;q.total_ms=115000;q.idle_ms=110000;
 heard[0]=text[0]=pname[0]=0;purl[0]=0;gm_cloud_call(GC_CHAT,0,&q,&r);
 ok=!r.error&&r.status==200&&gn_kv((char*)gm_cloud_buf,r.bytes,"text",v,sizeof v)>0;
 if(ok){gn_utf8_to_w(v,gn_len(v),text,600);if(gn_kv((char*)gm_cloud_buf,r.bytes,"heard",v,sizeof v)>0)gn_utf8_to_w(v,gn_len(v),heard,200);
  if(gn_kv((char*)gm_cloud_buf,r.bytes,"play",v,sizeof v)>0&&gn_field(v,1,purl,sizeof purl)>7&&purl[0]=='h'&&purl[4]==':'){if(gn_field(v,0,f,sizeof f)>0)gn_utf8_to_w(f,gn_len(f),pname,48);}else purl[0]=0;
  if(gn_kv((char*)gm_cloud_buf,r.bytes,"sync",v,sizeof v)>0)sync=1;
  while(gn_kv_next((char*)gm_cloud_buf,r.bytes,&pos,"download",v,sizeof v)>=0){GM_DL d;int k;
   gn_zero(&d,sizeof d);if(gn_field(v,0,f,sizeof f)<=0||gm_chat_cmp(f,"music"))continue;
   if(gn_field(v,1,d.name,sizeof d.name)<=0||!gm_cloud_ascii_name(d.name,0))continue;   /* plain ASCII only */
   if(gn_field(v,2,f,sizeof f)<=0)continue;d.size=gn_atou(f,&k);if(!k||!d.size||d.size>(40u<<20))continue;
   if(gn_field(v,3,f,sizeof f)!=64||!gn_unhex32(f,d.sha))continue;
   if(gn_field(v,4,d.fetch,sizeof d.fetch)!=20)continue;
   if(gm_dl_count<GM_DL_QUEUE){gm_dl_queue[gm_dl_count++]=d;dl++;}}
  if(heard[0])gm_chat_append(conv,'U',heard);gm_chat_append(conv,'A',text);
  if(dl)gn_copy(gm_dl_conv,conv,17);}
 else{const W*why=r.status==429?L("ChatGPT has answered enough for today (limit reached)."):r.status==401?L("This car is not registered with the G Market cloud."):r.status==503?L("ChatGPT is not set up in the cloud yet (OpenAI key)."):
   r.error==GN_ERR_TIMEOUT?L("The answer took too long."):r.status?L("The answer did not arrive."):L("Can't reach the internet right now.");U32 i;for(i=0;why[i]&&i<599;i++)text[i]=why[i];text[i]=0;}
 gm_cloud_lock();gm_cloud_sh.want_chat=0;gm_cloud_sh.chat_status=ok?1:-1;gn_copy(gm_cloud_sh.chat_heard,heard,sizeof heard);gn_copy(gm_cloud_sh.chat_text,text,sizeof text);
 gn_copy(gm_cloud_sh.chat_play_name,pname,sizeof pname);gn_copy(gm_cloud_sh.chat_play_url,purl,sizeof purl);gm_cloud_sh.chat_sync=sync;gm_cloud_sh.chat_downloads=dl;gm_cloud_sh.dl_waiting=gm_dl_count;gm_cloud_sh.chat_seq++;gm_cloud_unlock();}
/* Music sync: manifest, then one missing file per worker turn. */
#define gm_sync_list (gm_cm->sync)
static U32 gm_sync_count,gm_sync_next,gm_sync_active;
static void gm_cloud_sync_publish(U32 state,U32 done,U32 failed){gm_cloud_lock();gm_cloud_sh.sync_state=state;gm_cloud_sh.sync_done=done;gm_cloud_sh.sync_total=gm_sync_count;gm_cloud_sh.sync_failed=failed;gm_cloud_sh.sync_seq++;gm_cloud_unlock();}
static U32 gm_sync_done_n,gm_sync_failed_n;
static void gm_cloud_sync_start(void){GN_RESULT r;U32 pos=0;static char v[260];char f[80];
 gm_sync_count=gm_sync_next=gm_sync_done_n=gm_sync_failed_n=0;
 if(!gm_cloud_usb()){gm_cloud_sync_publish(GM_SYNC_NO_USB,0,0);return;}
 if(!gm_cloud_get(GC_MUSIC,0,"/music/manifest",gm_cloud_buf,sizeof gm_cloud_buf,&r)){gm_cloud_sync_publish(GM_SYNC_FAILED,0,0);return;}
 CreateDirectoryW(GM_CLOUD_MUSIC,0);
 while(gm_sync_count<GM_SYNC_MAX&&gn_kv_next((char*)gm_cloud_buf,r.bytes,&pos,"file",v,sizeof v)>=0){GM_SYNC_FILE*s=&gm_sync_list[gm_sync_count];int ok;W p[300];U32 have=0;
  if(gn_field(v,0,s->name,sizeof s->name)<=0||!gm_cloud_ascii_name(s->name,1))continue;   /* plain ASCII only (1.9.8: accented names hung the stick) */
  if(gn_field(v,1,f,sizeof f)<=0)continue;s->size=gn_atou(f,&ok);if(!ok||!s->size||s->size>(200u<<20))continue;
  if(gn_field(v,2,f,sizeof f)!=64||!gn_unhex32(f,s->sha))continue;
  gm_cloud_wpath(p,GM_CLOUD_MUSIC,s->name);if(gm_cloud_exists(p,&have)&&have==s->size)continue;   /* already on the stick */
  gm_sync_count++;}
 gm_sync_active=gm_sync_count>0;gm_cloud_sync_publish(gm_sync_count?GM_SYNC_RUNNING:GM_SYNC_DONE,0,0);}
static void gm_cloud_sync_step(void){GM_SYNC_FILE*s=&gm_sync_list[gm_sync_next];GN_REQUEST q;GN_RESULT r;static char path[200];W dst[300];W wn[72];U32 i;
 for(i=0;s->name[i]&&i<71;i++)wn[i]=(W)(unsigned char)s->name[i];wn[i]=0;
 {char*o=gn_cat(path,path+sizeof path-1,"/music/file?name=");gn_url_add(o,path+sizeof path-1,wn);}
 gm_cloud_wpath(dst,GM_CLOUD_MUSIC,s->name);
 (void)q;
 if(gm_cloud_get_file(GC_FILE,path,dst,s->size,s->sha,&r))gm_sync_done_n++;else gm_sync_failed_n++;
 gm_sync_next++;if(gm_sync_next>=gm_sync_count||r.error==GN_ERR_STOPPED||gm_sync_failed_n>=3)gm_sync_active=0;
 gm_cloud_sync_publish(gm_sync_active?GM_SYNC_RUNNING:gm_sync_failed_n?GM_SYNC_FAILED:GM_SYNC_DONE,gm_sync_done_n,gm_sync_failed_n);}
/* Update: check, then (separately, as a file job) download into the inbox. */
static char gm_upd_ver[32],gm_upd_path[64];static U32 gm_upd_size,gm_upd_pending;static unsigned char gm_upd_sha[32];
static void gm_cloud_update_publish(U32 state){gm_cloud_lock();gm_cloud_sh.update_state=state;gn_copy(gm_cloud_sh.update_version,gm_upd_ver,32);gm_cloud_sh.update_seq++;gm_cloud_unlock();}
static void gm_upd_inbox(W*out,const char*suffix){char n[64],*o=gn_cat(n,n+40,"GMarket-");o=gn_cat(o,n+56,gm_upd_ver);gn_cat(o,n+63,suffix);gm_cloud_wpath(out,GM_CLOUD_INBOX,n);}
static void gm_cloud_update_check(const char*installed){GN_RESULT r;char v[96];int ok;U32 i;W p[300];
 if(!gm_cloud_get(GC_UPDATE,0,"/update/latest",gm_cloud_buf,sizeof gm_cloud_buf,&r)){gm_cloud_update_publish(GM_UPD_FAILED);return;}
 if(gn_kv((char*)gm_cloud_buf,r.bytes,"version",gm_upd_ver,sizeof gm_upd_ver)<=0){gm_cloud_update_publish(GM_UPD_FAILED);return;}
 for(i=0;gm_upd_ver[i];i++){char c=gm_upd_ver[i];if(!((c>='0'&&c<='9')||(c>='A'&&c<='Z')||(c>='a'&&c<='z')||c=='.'||c=='_'||c=='-')){gm_upd_ver[0]=0;gm_cloud_update_publish(GM_UPD_FAILED);return;}}
 if(!installed[0]){gm_cloud_update_publish(GM_UPD_UNMANAGED);return;}   /* not installed by Setup: nothing would apply it */
 if(gn_version_cmp(gm_upd_ver,installed)<=0){gm_cloud_update_publish(GM_UPD_CURRENT);return;}
 if(gn_kv((char*)gm_cloud_buf,r.bytes,"size",v,sizeof v)<=0||!(gm_upd_size=gn_atou(v,&ok))||!ok||gm_upd_size>(32u<<20)){gm_cloud_update_publish(GM_UPD_FAILED);return;}
 if(gn_kv((char*)gm_cloud_buf,r.bytes,"sha256",v,sizeof v)!=64||!gn_unhex32(v,gm_upd_sha)){gm_cloud_update_publish(GM_UPD_FAILED);return;}
 if(gn_kv((char*)gm_cloud_buf,r.bytes,"path",v,sizeof v)<=0)gn_copy(v,"update/file",12);
 for(i=0;v[i];i++){char c=v[i];if(!((c>='a'&&c<='z')||c=='/'||c=='_'||c=='-')||i>50){gm_cloud_update_publish(GM_UPD_FAILED);return;}}
 gm_upd_path[0]='/';gn_copy(gm_upd_path+(v[0]=='/'?0:1),v,gn_len(v)+1);
 gm_upd_inbox(p,".azup");if(gm_cloud_exists(p,0)){gm_cloud_update_publish(GM_UPD_READY);return;}
 gm_upd_inbox(p,".azup.rejected");if(gm_cloud_exists(p,0)){logline(L("Cloud: this update was rejected by the launcher before; not downloading it again."));gm_cloud_update_publish(GM_UPD_FAILED);return;}
 gm_upd_pending=1;gm_cloud_update_publish(GM_UPD_DOWNLOADING);}
static void gm_cloud_update_get(void){GN_REQUEST q;GN_RESULT r;W dst[300];
 gm_upd_pending=0;CreateDirectoryW(GM_CLOUD_INBOX,0);gm_upd_inbox(dst,".azup");
 (void)q;
 if(gm_cloud_get_file(GC_FILE,gm_upd_path,dst,gm_upd_size,gm_upd_sha,&r)){logline(L("Cloud: update downloaded into GMarketInbox (the launcher checks its signature)."));gm_cloud_update_publish(GM_UPD_READY);}
 else gm_cloud_update_publish(GM_UPD_FAILED);}
/* Logs: one bundle file, POSTed once. */
static int gm_cloud_bundle_add(H out,const W*path,const char*title,U32 cap,U32*total){H f;U32 size,hi=0,n,w;unsigned char*chunk=gm_cm->chunk;char head[200],*o;
 if(*total>=(5u<<20)-4096)return 0;
 f=CreateFileW(path,0x80000000u,1,0,3,0x80,0);if(f==(H)0xffffffffu)return 0;size=GetFileSize(f,&hi);if(hi||size==0xffffffffu){CloseHandle(f);return 0;}
 if(size>cap){SetFilePointer(f,(int)(size-cap),0,0);}   /* the newest part of a long log */
 if(*total+(size>cap?cap:size)+256>(5u<<20)-4096){CloseHandle(f);return 0;}
 o=gn_cat(head,head+190,"\r\n===== ");o=gn_cat(o,head+190,title);o=gn_cat(o,head+190," (");o=gn_utoa(o,head+190,size);o=gn_cat(o,head+190,size>cap?" bytes, last part) =====\r\n":" bytes) =====\r\n");
 WriteFile(out,head,(U32)(o-head),&w,0);*total+=w;
 for(;;){n=0;if(!ReadFile(f,chunk,sizeof gm_cm->chunk,&n,0)||!n)break;if(!WriteFile(out,chunk,n,&w,0)||w!=n)break;*total+=w;if(*total>=(5u<<20)-4096)break;}
 CloseHandle(f);return 1;}
static int gm_cloud_bundle(const char*reason,int*staged){H out;U32 total=0,w;char t[400],*o,an[80];GM_STORAGE_FIND fd;H h;W p[300],best[100];
 *staged=0;out=CreateFileW(GM_CLOUD_BUNDLE,0x40000000u,0,0,2,0x80,0);if(out==(H)0xffffffffu)return 0;
 o=gn_cat(t,t+390,"G Market log upload\r\nversion: ");o=gn_cat(o,t+390,gm_cloud_sh.installed[0]?gm_cloud_sh.installed:"(not installed by Setup)");
 o=gn_cat(o,t+390,"\r\nreason: ");o=gn_cat(o,t+390,reason);o=gn_cat(o,t+390,"\r\nuptime ms: ");o=gn_utoa(o,t+390,GetTickCount());
 o=gn_cat(o,t+390,"\r\ncloud failures: ");o=gn_utoa(o,t+390,gm_cs.failures);o=gn_cat(o,t+390,"  successes: ");o=gn_utoa(o,t+390,gm_cs.successes);o=gn_cat(o,t+390,"\r\n");
 WriteFile(out,t,(U32)(o-t),&w,0);total+=w;
 if(gm_boot_sibling(p,L("gmarket-state.txt")))gm_cloud_bundle_add(out,p,"gmarket-state.txt",65536,&total);
 /* staged by GMarketBoot (install/ops-logs.h op_collect_logs_stage) */
 {W pat[300];U32 k;for(k=0;GM_CLOUD_STAGE[k];k++)pat[k]=GM_CLOUD_STAGE[k];pat[k++]='\\';pat[k++]='*';pat[k]=0;
  h=FindFirstFileW(pat,&fd);
  if(h!=(H)0xffffffffu){do{U32 i;if(fd.attr&16)continue;for(i=0;i<79&&fd.name[i];i++)an[i]=fd.name[i]<128?(char)fd.name[i]:'?';an[i]=0;
    {U32 j=0;for(k=0;GM_CLOUD_STAGE[k];k++)p[j++]=GM_CLOUD_STAGE[k];p[j++]='\\';for(i=0;fd.name[i]&&j<298;i++)p[j++]=fd.name[i];p[j]=0;}
    if(gm_cloud_bundle_add(out,p,an,1u<<20,&total))(*staged)++;}while(FindNextFileW(h,&fd));FindClose(h);}}
 /* newest G Market runtime log on the USB stick, if one is in */
 if(gm_cloud_usb()){best[0]=0;h=FindFirstFileW(L("\\DiskB\\GMarketLogs\\Runtime\\Azera-menu-runtime-*.txt"),&fd);
  if(h!=(H)0xffffffffu){do{U32 i;for(i=0;best[i]&&best[i]==fd.name[i];i++){}if(!best[0]||fd.name[i]>best[i]){for(i=0;i<99&&fd.name[i];i++)best[i]=fd.name[i];best[i]=0;}}while(FindNextFileW(h,&fd));FindClose(h);}
  if(best[0]){U32 i,j=0;const W*d=L("\\DiskB\\GMarketLogs\\Runtime\\");for(i=0;d[i];i++)p[j++]=d[i];for(i=0;best[i];i++)p[j++]=best[i];p[j]=0;gm_cloud_bundle_add(out,p,"runtime log (USB)",1u<<20,&total);}}
 FlushFileBuffers(out);CloseHandle(out);return total>0;}
static void gm_cloud_stage_clear(void){GM_STORAGE_FIND fd;H h;W pat[300],p[300];U32 k,i,j;
 for(k=0;GM_CLOUD_STAGE[k];k++)pat[k]=GM_CLOUD_STAGE[k];pat[k++]='\\';pat[k++]='*';pat[k]=0;h=FindFirstFileW(pat,&fd);if(h==(H)0xffffffffu)return;
 do{if(fd.attr&16)continue;j=0;for(k=0;GM_CLOUD_STAGE[k];k++)p[j++]=GM_CLOUD_STAGE[k];p[j++]='\\';for(i=0;fd.name[i]&&j<298;i++)p[j++]=fd.name[i];p[j]=0;DeleteFileW(p);}while(FindNextFileW(h,&fd));FindClose(h);}
static void gm_cloud_logs(const char*reason){GN_REQUEST q;GN_RESULT r;static char path[120];int staged=0;GM_CLOCK_TIME t;char*o,*end=path+sizeof path-1;
 if(!gm_cloud_bundle(reason,&staged)){gm_cloud_lock();gm_cloud_sh.logs_result=-1;gm_cloud_sh.logs_seq++;gm_cloud_unlock();return;}
 GetLocalTime(&t);o=gn_cat(path,end,"/logs?name=gmarket-");
 if(gm_clock_valid(&t)){o=gn_utoa(o,end,t.year);*o++=(char)('0'+t.month/10);*o++=(char)('0'+t.month%10);*o++=(char)('0'+t.day/10);*o++=(char)('0'+t.day%10);*o++='-';
  *o++=(char)('0'+t.hour/10);*o++=(char)('0'+t.hour%10);*o++=(char)('0'+t.minute/10);*o++=(char)('0'+t.minute%10);*o++=(char)('0'+t.second/10);*o++=(char)('0'+t.second%10);*o=0;}
 else o=gn_utoa(o,end,GetTickCount());
 gn_cat(o,end,".txt");
 gn_zero(&q,sizeof q);q.method="POST";q.path=path;q.body_file=GM_CLOUD_BUNDLE;q.out=gm_cloud_buf;q.out_cap=sizeof gm_cloud_buf;q.total_ms=120000;q.idle_ms=30000;
 gm_cloud_call(GC_LOGS,0,&q,&r);
 if(!r.error&&r.status==200){DeleteFileW(GM_CLOUD_BUNDLE);if(staged)gm_cloud_stage_clear();logline(L("Cloud: logs uploaded."));}
 gm_cloud_lock();gm_cloud_sh.logs_result=!r.error&&r.status==200?1:-2;gm_cloud_sh.logs_seq++;gm_cloud_unlock();}
static void gm_cloud_voice(const short*pcm,U32 samples){GN_REQUEST q;GN_RESULT r;W text[160];U32 off=0,frames=0;int ok;
 gn_zero(&q,sizeof q);q.method="POST";q.path="/voice?rate=16000";q.body=pcm;q.body_len=samples*2;q.out=gm_cloud_vout;q.out_cap=sizeof gm_cloud_vout;q.total_ms=95000;q.idle_ms=90000;
 text[0]=0;gm_cloud_call(GC_VOICE,0,&q,&r);
 ok=!r.error&&r.status==200&&gm_cv_parse_reply(gm_cloud_vout,r.bytes,text,160,&off,&frames);
 if(ok){U32 i,n=frames*2;for(i=0;i<n;i++)gm_cloud_vout[i]=gm_cloud_vout[off+i];}   /* PCM to the aligned start (strict alignment on this CPU) */
 else{const W*why=r.status==429?L("K.K. has answered enough for today (limit reached)."):r.status==401?L("This car is not registered with the G Market cloud."):
   r.error==GN_ERR_TIMEOUT?L("K.K.'s answer took too long."):r.status?L("K.K.'s answer did not arrive."):L("K.K. can't reach the internet right now.");U32 i;for(i=0;why[i]&&i<159;i++)text[i]=why[i];text[i]=0;}
 gm_cloud_lock();gm_cloud_sh.voice_ready=0;gm_cloud_sh.voice_frames=ok?frames:0;gm_cloud_sh.voice_status=ok?1:-1;gn_copy(gm_cloud_sh.voice_text,text,sizeof text);gm_cloud_sh.voice_seq++;gm_cloud_unlock();}

/* ---- the worker ---- */
static U32 gm_cloud_run(void*unused){U32 key_state,ws=0;int stage_pending;GM_CLOUD_SHARED*ip=&gm_cm->in;(void)unused;
 gc_init(&gm_cs);key_state=gm_cloud_key_load();ws=gm_cloud_bind();
 stage_pending=GetFileAttributesW(L("\\DiskA3\\GMarket\\logstage\\ready.txt"))!=0xffffffffu;   /* a crash was staged by GMarketBoot */
 gm_cloud_lock();gm_cloud_sh.key_state=key_state;gm_cloud_sh.ws_ready=(U32)ws;if(key_state==1)gm_cloud_car_id(gm_cloud_sh.car_id);gm_cloud_unlock();
 if(!ws)logline(L("Cloud: ws2.dll sockets unavailable; internet features off."));
 while(WaitForSingleObject(gm_cloud_stop_event,250)==258){U32 now=GetTickCount();int online;
  gm_cloud_lock();*ip=gm_cloud_sh;gm_cloud_sh.rest_ms=gc_rest_left(&gm_cs,now);gm_cloud_unlock();
  online=ip->online&&ws&&key_state==1;gm_cloud_job_day=ip->day;
  if(stage_pending&&!ip->want_logs){ip->want_logs=1;ip->logs_auto=1;ip->logs_wait_until=0;gn_copy(ip->logs_reason,"automatic: G Market stopped unexpectedly (staged by GMarketBoot)",65);}
  /* 1. voice: the user is waiting */
  if(ip->voice_ready){if(gc_voice_allowed(&gm_cs,now,online,ip->day))gm_cloud_voice(gm_cm->pcm,ip->voice_samples>GM_CV_MAX?GM_CV_MAX:ip->voice_samples);
   else{const W*why=!online?L("K.K. can't reach the internet right now."):gm_cs.resting?L("The cloud is resting after an error; try again shortly."):L("K.K. needs a short break between questions.");U32 i;
    gm_cloud_lock();gm_cloud_sh.voice_ready=0;gm_cloud_sh.voice_frames=0;gm_cloud_sh.voice_status=-1;for(i=0;why[i]&&i<159;i++)gm_cloud_sh.voice_text[i]=why[i];gm_cloud_sh.voice_text[i]=0;gm_cloud_sh.voice_seq++;gm_cloud_unlock();}
   continue;}
  /* 2. ChatGPT page question: the user is waiting too */
  if(ip->want_chat){
   if(online&&gc_due(&gm_cs,GC_CHAT,now,online,0))gm_cloud_chat(gm_cm->pcm,ip->chat_samples>GM_CV_MAX?GM_CV_MAX:ip->chat_samples,ip->chat_conv,ip->chat_context);
   else{const W*why=!online?L("ChatGPT needs Wi-Fi (Settings > Wi-Fi)."):gm_cs.resting?L("The cloud is resting after an error; try again shortly."):L("One moment: ChatGPT needs a short break between questions.");U32 i;
    gm_cloud_lock();gm_cloud_sh.want_chat=0;gm_cloud_sh.chat_status=-1;gm_cloud_sh.chat_heard[0]=0;for(i=0;why[i]&&i<599;i++)gm_cloud_sh.chat_text[i]=why[i];gm_cloud_sh.chat_text[i]=0;
    gm_cloud_sh.chat_play_url[0]=0;gm_cloud_sh.chat_sync=0;gm_cloud_sh.chat_downloads=0;gm_cloud_sh.chat_seq++;gm_cloud_unlock();}
   continue;}
  /* chat history on the stick: no network needed */
  if(ip->want_chat_load){gm_cloud_lock();gm_cloud_sh.want_chat_load=0;gm_cloud_unlock();gm_cloud_chat_load(ip->load_conv);continue;}
  if(ip->want_chat_list){gm_cloud_lock();gm_cloud_sh.want_chat_list=0;gm_cloud_unlock();gm_cloud_chat_list();continue;}
  if(!online)continue;
  if(gc_due(&gm_cs,GC_TIME,now,online,0)){gm_cloud_time();continue;}
  if(gc_due(&gm_cs,GC_WEATHER,now,online,0)){gm_cloud_weather();continue;}
  if(ip->song&&ip->song_lyrics&&ip->lyrics_taken==ip->lyrics_seq&&gc_due(&gm_cs,GC_LYRICS,now,online,ip->song)){gm_cloud_lyrics(ip->song,ip->song_artist,ip->song_title,ip->song_seconds);continue;}
  if(ip->song&&ip->art_taken==ip->art_seq&&gc_due(&gm_cs,GC_ART,now,online,ip->song)){gm_cloud_art(ip->song,ip->song_artist,ip->song_title);continue;}
  if(ip->want_radio&&gc_due(&gm_cs,GC_RADIO,now,online,0)){gm_cloud_lock();gm_cloud_sh.want_radio=0;gm_cloud_unlock();gm_cloud_radio();continue;}
  if(ip->want_stations&&gc_due(&gm_cs,GC_STATIONS,now,online,0)){char cc[3];U32 off;gm_cloud_lock();gm_cloud_sh.want_stations=0;cc[0]=gm_cloud_sh.stations_cc[0];cc[1]=gm_cloud_sh.stations_cc[1];cc[2]=0;off=gm_cloud_sh.stations_offset;gm_cloud_unlock();gm_cloud_stations(cc,off);continue;}
  if(ip->want_countries&&gc_due(&gm_cs,GC_RADIO,now,online,0)){gm_cloud_lock();gm_cloud_sh.want_countries=0;gm_cloud_unlock();gm_cloud_countries();continue;}
  if(gm_dl_count&&gc_due(&gm_cs,GC_FILE,now,online,0)){gm_cloud_dl_step();continue;}
  if(ip->want_logs&&(!ip->logs_wait_until||(int)(now-ip->logs_wait_until)>=0||GetFileAttributesW(L("\\DiskA3\\GMarket\\logstage\\ready.txt"))!=0xffffffffu)&&gc_due(&gm_cs,GC_LOGS,now,online,0)){
   gm_cloud_lock();gm_cloud_sh.want_logs=0;gm_cloud_unlock();stage_pending=0;gm_cloud_logs(ip->logs_reason);continue;}
  if(gm_upd_pending&&gc_due(&gm_cs,GC_FILE,now,online,0)){gm_cloud_update_get();continue;}
  if(gc_due(&gm_cs,GC_UPDATE,now,online,0)){gm_cloud_update_publish(GM_UPD_CHECKING);gm_cloud_update_check(ip->installed);continue;}
  if(ip->want_sync&&!gm_sync_active&&gc_due(&gm_cs,GC_MUSIC,now,online,0)){gm_cloud_lock();gm_cloud_sh.want_sync=0;gm_cloud_unlock();gm_cloud_sync_start();continue;}
  if(gm_sync_active&&gc_due(&gm_cs,GC_FILE,now,online,0)){gm_cloud_sync_step();continue;}
 }
 if(gm_ws_lib){gm_ws_cleanup();FreeLibrary(gm_ws_lib);gm_ws_lib=0;}
 gn_zero(gm_cloud_key,sizeof gm_cloud_key);return 0;}

/* ======================= UI thread ======================= */
static int gm_cloud_ui_lock(void){return gm_cloud_guard&&WaitForSingleObject(gm_cloud_guard,0)==0;}
typedef struct{U32 key_state,job,rest_ms,failures,last_status,last_error,ws_ready,time_seq,time_utc,time_tick,sync_state,sync_done,sync_total,sync_failed,update_state;int tz_min;char car_id[17],update_version[32];} GM_CLOUD_VIEW;
static GM_CLOUD_VIEW gm_cloud_view;   /* what the UI last took from the worker */
static U32 gm_cloud_seen_time,gm_cloud_seen_weather,gm_cloud_seen_lyrics,gm_cloud_seen_art,gm_cloud_seen_radio,gm_cloud_seen_countries,gm_cloud_seen_stations,gm_cloud_seen_chat,gm_cloud_seen_dl,gm_cloud_seen_chat_list,gm_cloud_seen_chat_load,gm_cloud_seen_sync,gm_cloud_seen_update,gm_cloud_seen_logs,gm_cloud_seen_voice;
static int gm_cloud_on(void){return gm_cloud_thread!=0;}
static int gm_cloud_online(void){return gm_wifi_thread&&gm_wifi_view.network.state==AS_ONLINE;}
/* Local day number (for the voice count); 0 when the clock is not valid. */
static U32 gm_cloud_epoch(const GM_CLOCK_TIME*t){U32 d=0;int y,m;for(y=1970;y<t->year;y++)d+=gm_clock_leap(y)?366u:365u;for(m=1;m<t->month;m++)d+=(U32)gm_clock_days(t->year,m);d+=t->day-1u;
 return d*86400u+t->hour*3600u+t->minute*60u+t->second;}
static U32 gm_cloud_today(void){GM_CLOCK_TIME t;GetLocalTime(&t);return gm_clock_valid(&t)&&t.year>=2020?gm_cloud_epoch(&t)/86400u:0;}
/* The clock from GET /time, applied like the iPhone's (clock-keep.c). */
static void gm_cloud_time_apply(U32 utc,int tz_min,U32 tick){GM_CLOCK_TIME t,now;U32 local,age=GetTickCount()-tick;
 if(utc<1700000000u||tz_min<-14*60||tz_min>14*60||age>60000u)return;
 local=utc+(U32)(tz_min*60)+age/1000u;GetLocalTime(&now);
 if(gm_clock_valid(&now)&&now.year>=2020){int d=(int)(local-gm_cloud_epoch(&now));if(d>-20&&d<20)return;}   /* already right */
 gm_clock_from_epoch(local,&t);
 if(!gm_clock_valid(&t)||!SetLocalTime(&t)){gm_clock_log(L("Clock: internet time could not be set"),&t);return;}
 gm_clock_log(L("Clock: set from the internet"),&t);gm_clock_save();gm_toast_show(GM_TOAST_TEXT,L("Clock set from the internet."),0);}
/* ---- now playing: phone (stub mailbox) and USB ---- */
static GM_NOWPLAY*gm_np_map;static GM_NOWPLAY gm_np;static U32 gm_np_ok,gm_np_key,gm_np_read_at;
#define gm_np_lrc (gm_cm->np_lrc)
static U32 gm_np_lrc_len,gm_np_lrc_song,gm_np_parsed;
static U32 gm_cloud_key_of(const W*a,const W*b){U32 h=2166136261u,i;for(i=0;a[i]&&i<96;i++)h=(h^a[i])*16777619u;h=(h^0x7c)*16777619u;for(i=0;b[i]&&i<96;i++)h=(h^b[i])*16777619u;return h|1u;}
static void gm_np_read(U32 now){
 if(!gm_np_map){static U32 tried;H m;if(tried&&now-tried<5000u)return;tried=now|1u;
  m=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(GM_NOWPLAY),L("AzeraBridgeLab.NowPlaying.v1"));if(m)gm_np_map=(GM_NOWPLAY*)MapViewOfFile(m,2,0,0,sizeof(GM_NOWPLAY));if(!gm_np_map)return;}
 gm_np=*gm_np_map;gm_np.title[95]=gm_np.artist[95]=0;
 gm_np_ok=gm_np.magic==GM_NP_MAGIC&&gm_np.size==sizeof(GM_NOWPLAY)&&(U32)(now-gm_np.heartbeat)<5000u&&gm_np.title[0]&&gm_np.artist[0];
 gm_np_key=gm_np_ok?gm_cloud_key_of(gm_np.artist,gm_np.title):0;}
static int gm_np_playing(U32 now){(void)now;return gm_np_ok&&gm_np.playing;}
static U32 gm_np_time(U32 now){U32 t=gm_np.elapsed_ms;if(gm_np_ok&&gm_np.playing){U32 d=now-gm_np.sample_tick;if(d<600000u)t+=d;}return t;}
static int gm_np_lyrics_on(void){return gm_np_ok&&gm_np_lrc_len&&gm_np_lrc_song==gm_np_key;}
static void gm_np_lyrics_lost(void){gm_np_parsed=0;}
/* Phone lyrics go into usb-music.c's song while the USB Music folder is not playing. */
static void gm_np_lyrics_apply(void){
 if(gm_usb_on())return;
 if(gm_usb_src&&!gm_np_lyrics_on()){gm_usb_src=0;gm_usb_lyrics=0;gm_usb_line=-2;gm_np_parsed=0;return;}   /* song changed or phone gone */
 if(!gm_np_parsed&&gm_np_lyrics_on()){gm_np_parsed=1;
  if(kl_parse(&gm_usb_song,gm_np_lrc,gm_np_lrc_len,KL_LRC)){gm_usb_src=1;gm_usb_lyrics=1;gm_usb_line=-2;gm_usb_loaded[0]=0;logline(L("Lyrics: phone song lyrics from the cloud."));}}}
/* ---- art ---- */
#define gm_art_px (gm_cm->art_ui)
static U32 gm_art_song;static H gm_art_dc,gm_art_bm;static void*gm_art_bits;static int gm_art_fresh;
static U32 gm_cloud_usb_song(void){if(gm_music_active&&gm_music&&gm_music_alive(GetTickCount())&&gm_music->title[0]&&gm_music->artist[0]&&!(gm_music->path[0]=='h'&&gm_music->path[1]=='t'))return gm_cloud_key_of(gm_music->artist,gm_music->title);return 0;}
static int gm_cloud_art_draw(H dc,int x,int y){U32 want=gm_music_active?gm_cloud_usb_song():gm_np_key;
 if(!gm_cm||!want||want!=gm_art_song)return 0;
 if(!gm_art_dc){struct{U32 size;int w,h;unsigned short planes,bits;U32 comp,image,xppm,yppm,used,important,mask[3];} bi={40,GM_ART,-GM_ART,1,16,3,0,0,0,0,0,{0xf800,0x07e0,0x001f}};
  gm_art_bm=CreateDIBSection(dc,&bi,0,&gm_art_bits,0,0);gm_art_dc=gm_art_bm?CreateCompatibleDC(dc):0;
  if(!gm_art_bm||!gm_art_dc||!gm_art_bits){if(gm_art_bm)DeleteObject(gm_art_bm);if(gm_art_dc)DeleteDC(gm_art_dc);gm_art_bm=gm_art_dc=0;return 0;}
  SelectObject(gm_art_dc,gm_art_bm);gm_art_fresh=1;}
 if(gm_art_fresh){U32 i;unsigned short*p=gm_art_bits;for(i=0;i<GM_ART*GM_ART;i++)p[i]=gm_art_px[i];gm_art_fresh=0;}
 BitBlt(dc,x,y,GM_ART,GM_ART,gm_art_dc,0,0,0x00cc0020);return 1;}
/* ---- UI state for the pages ---- */
#define gm_radio_list (gm_cm->radio_ui)
static U32 gm_radio_count,gm_radio_at;static int gm_radio_status;
/* globe (ui/radio-globe.c) */
#define gm_country_list (gm_cm->countries_ui)
#define gm_station_list (gm_cm->stations_ui)
static U32 gm_country_count,gm_country_at,gm_station_count,gm_station_total,gm_station_seq;static int gm_country_status,gm_station_status;static char gm_station_of[3];
static U32 gm_ask_countries,gm_ask_stations_offset;static char gm_ask_stations[3];
/* ChatGPT page (ui/chat.c): results the page takes by sequence number */
#define gm_chat_msgs_loaded (gm_cm->chat_ui)
#define gm_chat_items (gm_cm->chat_list_ui)
static U32 gm_chat_res_seq,gm_chat_res_sync,gm_chat_res_downloads;static int gm_chat_res_status;static W gm_chat_res_heard[200],gm_chat_res_text[600],gm_chat_res_play[48];static char gm_chat_res_url[200];
static U32 gm_chat_dl_seq,gm_chat_dl_waiting;static int gm_chat_dl_status;static W gm_chat_dl_name[76];
static U32 gm_chat_list_seq,gm_chat_list_n,gm_chat_load_seq,gm_chat_load_n;static char gm_chat_load_conv[17];
static U32 gm_ask_chat,gm_ask_chat_samples,gm_ask_chat_list,gm_ask_chat_load;static char gm_ask_chat_conv[17],gm_ask_load_conv[17],gm_ask_chat_context[160];
static int gm_chat_busy_in_cloud(void){return gm_ask_chat!=0;}
static U32 gm_logs_auto_n,gm_logs_auto_at,gm_logs_note_at;static int gm_logs_result;static U32 gm_logs_busy;
static U32 gm_ask_radio,gm_ask_sync;   /* page requests, handed to the worker by gm_cloud_poll */
static void gm_cloud_start(void){
 if(gm_cloud_thread||gm_cloud_closing)return;
 if(!gm_cm){gm_cm=(GM_CLOUD_MEM*)VirtualAlloc(0,sizeof(GM_CLOUD_MEM),0x1000u,4u);   /* MEM_COMMIT, PAGE_READWRITE: zeroed */
  if(!gm_cm){static int told;if(!told){told=1;logline(L("Cloud: no memory for the internet features."));}return;}}
 gn_zero(&gm_cloud_sh,sizeof gm_cloud_sh);
 {U32 i;for(i=0;i<31&&gm_boot_version[i];i++)gm_cloud_sh.installed[i]=gm_boot_version[i]<128?(char)gm_boot_version[i]:'?';gm_cloud_sh.installed[i]=0;
  if(!gm_boot_managed())gm_cloud_sh.installed[0]=0;}
 gm_cloud_guard=CreateMutexW(0,0,0);gm_cloud_stop_event=CreateEventW(0,1,0,0);
 if(gm_cloud_guard&&gm_cloud_stop_event)gm_cloud_thread=CreateThread(0,0,gm_cloud_run,0,0,0);
 if(!gm_cloud_thread){if(gm_cloud_guard)CloseHandle(gm_cloud_guard);if(gm_cloud_stop_event)CloseHandle(gm_cloud_stop_event);gm_cloud_guard=gm_cloud_stop_event=0;logline(L("Cloud: worker could not start."));}
 else logline(L("Cloud: worker started (requests only while the ESP32 link is online)."));}
static void gm_cloud_close(void){gm_cloud_closing=1;if(!gm_cloud_close_at)gm_cloud_close_at=GetTickCount()|1u;if(gm_cloud_stop_event)gm_event_set(gm_cloud_stop_event);gm_cv_close();}
/* A worker stuck inside a USB file-system call cannot be ended; after 5 s the
 * app closes anyway (its buffers are static, so nothing is freed under it). */
static int gm_cloud_drained(void){
 if(gm_cloud_thread&&WaitForSingleObject(gm_cloud_thread,0)==0){CloseHandle(gm_cloud_thread);gm_cloud_thread=0;}
 if(gm_cloud_thread&&gm_cloud_close_at&&GetTickCount()-gm_cloud_close_at>5000u){static int told;if(!told){told=1;logline(L("Cloud: worker still busy after 5 s; closing anyway."));}return 1;}
 return !gm_cloud_thread;}
/* Information > Send logs (manual) and faults (gm_autolog_request). */
static void gm_cloud_logs_request(const char*reason,int automatic){U32 now=GetTickCount(),i;
 if(!gm_cloud_thread){if(!automatic)gm_logs_result=-3;return;}
 if(automatic){if(gm_logs_auto_n>=4||(gm_logs_auto_at&&now-gm_logs_auto_at<1800000u))return;gm_logs_auto_n++;gm_logs_auto_at=now|1u;}   /* faults: 30 min apart, 4 per start */
 if(!gm_cloud_ui_lock()){if(!automatic)gm_logs_result=-4;return;}
 gm_cloud_sh.want_logs=1;gm_cloud_sh.logs_auto=(U32)automatic;
 /* under the launcher the logs are staged first (collect-logs.txt -> boot.c); wait up to 20 s for them */
 gm_cloud_sh.logs_wait_until=gm_boot_managed()?(now+20000u)|1u:0;
 for(i=0;reason[i]&&i<126;i++)gm_cloud_sh.logs_reason[i]=reason[i];gm_cloud_sh.logs_reason[i]=0;ReleaseMutex(gm_cloud_guard);
 if(!automatic){gm_logs_busy=1;gm_logs_result=0;}}
static void gm_cloud_logs_fault(const char*reason){char r[128],*o=gn_cat(r,r+120,"automatic: ");gn_cat(o,r+126,reason);gm_cloud_logs_request(r,1);}
static void gm_cloud_send_logs(void){
 if(!gm_cloud_thread){controller_status=L("Internet features are not running.");gm_ui_sound(GM_SFX_ERROR);return;}
 if(gm_logs_busy){controller_status=L("Logs are already being sent.");return;}
 gm_autolog_state("Information: Send logs");
 if(gm_boot_managed()){W p[280];H f;U32 n=0;if(gm_boot_sibling(p,L("collect-logs.txt"))&&GetFileAttributesW(p)==0xffffffffu){f=CreateFileW(p,0x40000000u,0,0,2,0x80,0);if(f!=(H)0xffffffffu){WriteFile(f,"Information: Send logs",22,&n,0);CloseHandle(f);}}}
 gm_cloud_logs_request("Information: Send logs",0);gm_ui_sound(GM_SFX_SELECT);
 controller_status=gm_cloud_online()?L("Sending logs to the G Market cloud..."):L("Logs will be sent when Wi-Fi is online.");}
/* ---- voice environment for ui/cloud-voice.c ---- */
static int gm_cv_env_ready(const W**why){
 if(!gm_cloud_thread||gm_cloud_view.key_state!=1){*why=gm_cloud_view.key_state==2?L("The car key is missing; voice is off."):L("Internet features are starting.");return 0;}
 if(!gm_cloud_online()){*why=L("K.K. needs Wi-Fi for that (Settings > Wi-Fi).");return 0;}
 if(gm_cloud_view.rest_ms){*why=L("The cloud is resting after an error; try again shortly.");return 0;}
 return 1;}
static int gm_cv_env_mic_free(void){int vidle=gm_ui_voice.phase==GM_VC_EMPTY||gm_ui_voice.phase==GM_VC_IDLE||gm_ui_voice.phase==GM_VC_QUIESCED;
 int call=bt_owner_available&&bt_route_state_ready&&bt_route_call_state!=255;return vidle&&!call;}
static void gm_cv_env_kk_pause(U32 now){kk_mic_close();kk_mic_wanted_at=0;kk_mic_failed_at=now|1u;}
static int gm_cv_env_bind(void){H core=GetModuleHandleW(L("coredll.dll"));
 if(!gm_cv_in_open){gm_cv_in_open=(void*)oemexport(core,L("waveInOpen"));gm_cv_in_hdr=(void*)oemexport(core,L("waveInPrepareHeader"));gm_cv_in_unhdr=(void*)oemexport(core,L("waveInUnprepareHeader"));
  gm_cv_in_add=(void*)oemexport(core,L("waveInAddBuffer"));gm_cv_in_start=(void*)oemexport(core,L("waveInStart"));gm_cv_in_reset=(void*)oemexport(core,L("waveInReset"));gm_cv_in_close=(void*)oemexport(core,L("waveInClose"));}
 return gm_cv_in_open!=0;}
static short*gm_cv_env_buffer(void){return gm_cm?gm_cm->pcm:0;}
static U32 gm_cv_sent;
static int gm_cv_env_send(const short*pcm,U32 samples){(void)pcm;
 if(!gm_cm||!gm_cloud_ui_lock())return 0;
 if(gm_cloud_sh.voice_ready||gm_cloud_sh.voice_taken!=gm_cloud_sh.voice_seq){ReleaseMutex(gm_cloud_guard);return 0;}
 gm_cloud_sh.voice_samples=samples;gm_cloud_sh.voice_ready=1;gm_cv_sent=gm_cloud_sh.voice_seq;ReleaseMutex(gm_cloud_guard);return 1;}
static W gm_cv_text[160];
static int gm_cv_env_reply(const short**pcm,U32*frames,const W**text){int r=0;
 if(!gm_cm||!gm_cloud_ui_lock())return 0;
 if(gm_cloud_sh.voice_seq!=gm_cv_sent){U32 i;for(i=0;i<159&&gm_cloud_sh.voice_text[i];i++)gm_cv_text[i]=gm_cloud_sh.voice_text[i];gm_cv_text[i]=0;*text=gm_cv_text;
  *pcm=(const short*)gm_cloud_vout;*frames=gm_cloud_sh.voice_frames;r=gm_cloud_sh.voice_status>0?1:-1;}
 ReleaseMutex(gm_cloud_guard);return r;}
static void gm_cv_env_release(void){if(gm_cm&&gm_cloud_guard){WaitForSingleObject(gm_cloud_guard,200);gm_cloud_sh.voice_taken=gm_cloud_sh.voice_seq;ReleaseMutex(gm_cloud_guard);}}
static void gm_cv_env_note(const W*text){gm_toast_show(GM_TOAST_TEXT,text,0);logline(text);}
/* ---- UI timer: 1 = repaint the current page ---- */
static int gm_chat_poll(U32 now);   /* ui/chat.c: tap-to-talk capture and taking answers */
static int gm_cloud_poll(U32 now){int repaint=0;U32 song=0,lyr=0;
 if(!gm_cloud_started_at)gm_cloud_started_at=now|1u;
#ifdef AZERA_STANDALONE
 /* The ESP32 bridge is optional. A small watcher (gm_wifi_open: silent, no USB or file waits)
  * looks for it from 15 s after start; the cloud worker, its memory (about 1.2 MB) and the car
  * key only come up once a bridge has actually been seen, so without one G Market is unchanged. */
 if(!gm_wifi_thread&&!gm_cloud_closing&&(U32)(now-gm_cloud_started_at)>=GM_CLOUD_START_MS)gm_wifi_open();
 if(!gm_cloud_thread&&!gm_cloud_closing&&gm_wifi_available())gm_cloud_start();
#endif
 gm_cv_poll(now);
 repaint|=gm_chat_poll(now);
 if(!gm_cloud_thread)return repaint;
 if((U32)(now-gm_np_read_at)>=1000u){gm_np_read_at=now;gm_np_read(now);}
 gm_np_lyrics_apply();
 /* the song that wants lyrics / art: USB Music (own .lrc files, so art only), else the phone */
 song=gm_cloud_usb_song();if(!song&&gm_np_ok){song=gm_np_key;lyr=1;}
 if(!gm_cloud_ui_lock())return 0;
 gm_cloud_sh.online=(U32)gm_cloud_online();gm_cloud_sh.day=gm_cloud_today();
 if(gm_ask_radio){gm_cloud_sh.want_radio=1;gm_ask_radio=0;}
 if(gm_ask_sync){gm_cloud_sh.want_sync=1;gm_ask_sync=0;}
 if(gm_ask_countries){gm_cloud_sh.want_countries=1;gm_ask_countries=0;}
 if(gm_ask_stations[0]){gm_cloud_sh.want_stations=1;gm_cloud_sh.stations_cc[0]=gm_ask_stations[0];gm_cloud_sh.stations_cc[1]=gm_ask_stations[1];gm_cloud_sh.stations_cc[2]=0;gm_cloud_sh.stations_offset=gm_ask_stations_offset;gm_ask_stations[0]=0;}
 if(gm_ask_chat&&!gm_cloud_sh.want_chat&&!gm_cloud_sh.voice_ready){gm_cloud_sh.want_chat=1;gm_cloud_sh.chat_samples=gm_ask_chat_samples;gn_copy(gm_cloud_sh.chat_conv,gm_ask_chat_conv,17);gn_copy(gm_cloud_sh.chat_context,gm_ask_chat_context,160);gm_ask_chat=0;}
 if(gm_ask_chat_list){gm_cloud_sh.want_chat_list=1;gm_ask_chat_list=0;}
 if(gm_ask_chat_load){gm_cloud_sh.want_chat_load=1;gn_copy(gm_cloud_sh.load_conv,gm_ask_load_conv,17);gm_ask_chat_load=0;}
 if(song!=gm_cloud_sh.song){U32 i;gm_cloud_sh.song=song;gm_cloud_sh.song_lyrics=lyr;
  if(song){const W*a=lyr?gm_np.artist:gm_music->artist,*t=lyr?gm_np.title:gm_music->title;for(i=0;i<95&&a[i];i++)gm_cloud_sh.song_artist[i]=a[i];gm_cloud_sh.song_artist[i]=0;for(i=0;i<95&&t[i];i++)gm_cloud_sh.song_title[i]=t[i];gm_cloud_sh.song_title[i]=0;
   gm_cloud_sh.song_seconds=lyr?gm_np.duration_ms/1000u:(gm_music?gm_music->duration_ms/1000u:0);}}
 /* results */
 gm_cloud_view.key_state=gm_cloud_sh.key_state;gm_cloud_view.rest_ms=gm_cloud_sh.rest_ms;gm_cloud_view.failures=gm_cloud_sh.failures;gm_cloud_view.last_status=gm_cloud_sh.last_status;
 gm_cloud_view.last_error=gm_cloud_sh.last_error;gm_cloud_view.job=gm_cloud_sh.job;gm_cloud_view.ws_ready=gm_cloud_sh.ws_ready;gn_copy(gm_cloud_view.car_id,gm_cloud_sh.car_id,17);
 if(gm_cloud_sh.time_seq!=gm_cloud_seen_time){gm_cloud_seen_time=gm_cloud_sh.time_seq;gm_cloud_view.time_utc=gm_cloud_sh.time_utc;gm_cloud_view.tz_min=gm_cloud_sh.tz_min;gm_cloud_view.time_tick=gm_cloud_sh.time_tick;gm_cloud_view.time_seq=1;}
 if(gm_cloud_sh.weather_seq!=gm_cloud_seen_weather){gm_cloud_seen_weather=gm_cloud_sh.weather_seq;gm_wx=gm_cloud_sh.weather;gm_wx_seq++;gm_wx_tick=now;}
 if(gm_cloud_sh.lyrics_seq!=gm_cloud_seen_lyrics){gm_cloud_seen_lyrics=gm_cloud_sh.lyrics_seq;
  gm_np_lrc_len=gm_cloud_sh.lyrics_len<=sizeof gm_np_lrc?gm_cloud_sh.lyrics_len:0;if(gm_np_lrc_len)gn_copy(gm_np_lrc,gm_cloud_lyr,gm_np_lrc_len);gm_np_lrc_song=gm_cloud_sh.lyrics_song;gm_np_parsed=0;
  if(gm_usb_src){gm_usb_src=0;gm_usb_lyrics=0;gm_usb_line=-2;}gm_cloud_sh.lyrics_taken=gm_cloud_sh.lyrics_seq;}
 if(gm_cloud_sh.art_seq!=gm_cloud_seen_art){gm_cloud_seen_art=gm_cloud_sh.art_seq;gn_copy(gm_art_px,gm_cloud_art_px,sizeof gm_art_px);gm_art_song=gm_cloud_sh.art_song;gm_art_fresh=1;gm_cloud_sh.art_taken=gm_cloud_sh.art_seq;if(gm_page==25)repaint=1;}
 if(gm_cloud_sh.radio_seq!=gm_cloud_seen_radio){gm_cloud_seen_radio=gm_cloud_sh.radio_seq;gm_radio_status=gm_cloud_sh.radio_status;if(gm_radio_status==200){gn_copy(gm_radio_list,gm_cloud_sh.radio,sizeof gm_radio_list);gm_radio_count=gm_cloud_sh.radio_count;gm_radio_at=now|1u;}if(gm_page==29)repaint=1;}
 if(gm_cloud_sh.countries_seq!=gm_cloud_seen_countries){gm_cloud_seen_countries=gm_cloud_sh.countries_seq;gm_country_status=gm_cloud_sh.countries_status;
  if(gm_country_status==200){gn_copy(gm_country_list,gm_cloud_sh.countries,sizeof gm_country_list);gm_country_count=gm_cloud_sh.country_count;gm_country_at=now|1u;}if(gm_page==29)repaint=1;}
 if(gm_cloud_sh.stations_seq!=gm_cloud_seen_stations){int same=gm_station_of[0]==gm_cloud_sh.stations_of[0]&&gm_station_of[1]==gm_cloud_sh.stations_of[1];
  gm_cloud_seen_stations=gm_cloud_sh.stations_seq;gm_station_status=gm_cloud_sh.stations_status;gn_copy(gm_station_of,gm_cloud_sh.stations_of,3);
  /* 2.0.17: a failed later page keeps the pages already shown */
  if(gm_station_status==200){gm_station_count=gm_cloud_sh.station_count;gm_station_total=gm_cloud_sh.stations_total;if(gm_station_count)gn_copy(gm_station_list,gm_cloud_sh.stations,sizeof gm_station_list);}
  else if(!same){gm_station_count=gm_station_total=0;}
  gm_station_seq++;if(gm_page==29)repaint=1;}
 if(gm_cloud_sh.chat_seq!=gm_cloud_seen_chat){gm_cloud_seen_chat=gm_cloud_sh.chat_seq;gm_chat_res_status=gm_cloud_sh.chat_status;gn_copy(gm_chat_res_heard,gm_cloud_sh.chat_heard,sizeof gm_chat_res_heard);
  gn_copy(gm_chat_res_text,gm_cloud_sh.chat_text,sizeof gm_chat_res_text);gn_copy(gm_chat_res_play,gm_cloud_sh.chat_play_name,sizeof gm_chat_res_play);gn_copy(gm_chat_res_url,gm_cloud_sh.chat_play_url,sizeof gm_chat_res_url);
  gm_chat_res_sync=gm_cloud_sh.chat_sync;gm_chat_res_downloads=gm_cloud_sh.chat_downloads;gm_chat_dl_waiting=gm_cloud_sh.dl_waiting;gm_chat_res_seq++;repaint|=gm_page==30;}
 if(gm_cloud_sh.dl_seq!=gm_cloud_seen_dl){gm_cloud_seen_dl=gm_cloud_sh.dl_seq;gm_chat_dl_status=gm_cloud_sh.dl_status;gn_copy(gm_chat_dl_name,gm_cloud_sh.dl_name,sizeof gm_chat_dl_name);gm_chat_dl_waiting=gm_cloud_sh.dl_waiting;gm_chat_dl_seq++;repaint|=gm_page==30;}
 if(gm_cloud_sh.chat_list_seq!=gm_cloud_seen_chat_list){gm_cloud_seen_chat_list=gm_cloud_sh.chat_list_seq;gm_chat_list_n=gm_cloud_sh.chat_list_n;gn_copy(gm_chat_items,gm_cloud_sh.chat_list,sizeof gm_chat_items);gm_chat_list_seq++;repaint|=gm_page==30;}
 if(gm_cloud_sh.chat_load_seq!=gm_cloud_seen_chat_load){gm_cloud_seen_chat_load=gm_cloud_sh.chat_load_seq;gm_chat_load_n=gm_cloud_sh.chat_load_n;gn_copy(gm_chat_load_conv,gm_cloud_sh.chat_loaded_conv,17);gn_copy(gm_chat_msgs_loaded,gm_cm->chat_load,sizeof gm_chat_msgs_loaded);gm_chat_load_seq++;repaint|=gm_page==30;}
 if(gm_cloud_sh.sync_seq!=gm_cloud_seen_sync){gm_cloud_seen_sync=gm_cloud_sh.sync_seq;gm_cloud_view.sync_state=gm_cloud_sh.sync_state;gm_cloud_view.sync_done=gm_cloud_sh.sync_done;gm_cloud_view.sync_total=gm_cloud_sh.sync_total;gm_cloud_view.sync_failed=gm_cloud_sh.sync_failed;if(gm_page==30)repaint=1;}
 if(gm_cloud_sh.update_seq!=gm_cloud_seen_update){gm_cloud_seen_update=gm_cloud_sh.update_seq;if(gm_cloud_sh.update_state==GM_UPD_READY&&gm_cloud_view.update_state!=GM_UPD_READY)gm_toast_show(GM_TOAST_TEXT,L("Update downloaded: Information > Restart to install."),0);
  gm_cloud_view.update_state=gm_cloud_sh.update_state;gn_copy(gm_cloud_view.update_version,gm_cloud_sh.update_version,32);if(gm_page==6)repaint=1;}
 if(gm_cloud_sh.logs_seq!=gm_cloud_seen_logs){gm_cloud_seen_logs=gm_cloud_sh.logs_seq;gm_logs_result=gm_cloud_sh.logs_result;gm_logs_busy=0;gm_logs_note_at=now|1u;
  if(!gm_cloud_sh.logs_auto){controller_status=gm_logs_result>0?L("Logs sent to the G Market cloud."):L("Logs could not be sent; G Market will not retry this one.");notice_until=now+3000;}if(gm_page==6)repaint=1;}
 ReleaseMutex(gm_cloud_guard);
 if(gm_cloud_view.time_seq){gm_cloud_view.time_seq=0;gm_cloud_time_apply(gm_cloud_view.time_utc,gm_cloud_view.tz_min,gm_cloud_view.time_tick);}
 return repaint;}
/* Information page line: what the cloud is doing. */
static void gm_cloud_status_text(W*o){static const W*jobs[GC_JOBS]={L("clock"),L("weather"),L("update check"),L("lyrics"),L("art"),L("radio list"),L("log upload"),L("music list"),L("ChatGPT"),L("download"),L("voice"),L("radio stations")};
 if(!gm_cloud_thread){controller_copy(o,gm_cloud_closing?L("Cloud: stopped"):L("Cloud: starting soon"));return;}
 if(!gm_cloud_view.ws_ready){controller_copy(o,L("Cloud: no sockets (ws2.dll)"));return;}
 if(gm_cloud_view.key_state==2){controller_copy(o,L("Cloud: car key problem"));return;}
 if(!gm_cloud_online()){controller_copy(o,L("Cloud: waiting for Wi-Fi"));return;}
 if(gm_cloud_view.job&&gm_cloud_view.job<=GC_JOBS){o=controller_copy(o,L("Cloud: "));controller_copy(o,jobs[gm_cloud_view.job-1]);return;}
 if(gm_cloud_view.rest_ms){o=controller_copy(o,L("Cloud: resting "));o=controller_number(o,(int)(gm_cloud_view.rest_ms/1000u+1u));controller_copy(o,gm_cloud_view.last_status==401?L(" s (car not registered)"):L(" s after an error"));return;}
 controller_copy(o,L("Cloud: online"));}
/* Information page, right column (x 610..760): Send logs and the cloud's state. */
static void gm_cloud_info_draw(H dc){
 {W t[80];shape(dc,1,610,66,150,52,16,gm_logs_busy?rgb(225,231,225):rgb(227,255,251),rgb(72,117,171),1);
  label(dc,gm_logs_busy?L("Sending..."):L("Send logs"),610,66,150,52,17,rgb(29,61,99),1);
  gm_cloud_status_text(t);label(dc,t,604,122,162,22,12,rgb(29,61,99),0);
  if(gm_cloud_view.car_id[0]){W*o=controller_copy(t,L("Car ID "));U32 i;for(i=0;i<16&&gm_cloud_view.car_id[i];i++)*o++=(W)gm_cloud_view.car_id[i];*o=0;label(dc,t,604,144,162,20,12,rgb(72,117,171),0);}
  {const W*u=gm_cloud_view.update_state==GM_UPD_CURRENT?L("Up to date"):gm_cloud_view.update_state==GM_UPD_DOWNLOADING?L("Downloading update"):gm_cloud_view.update_state==GM_UPD_READY?L("Update downloaded"):
   gm_cloud_view.update_state==GM_UPD_FAILED?L("Update check failed"):gm_cloud_view.update_state==GM_UPD_CHECKING?L("Checking for update"):0;if(u)label(dc,u,604,166,162,20,12,rgb(72,117,171),0);}
  if(gm_logs_note_at&&GetTickCount()-gm_logs_note_at<10000u)label(dc,gm_logs_result>0?L("Logs sent"):L("Logs not sent"),604,188,162,20,12,gm_logs_result>0?rgb(40,120,60):rgb(170,60,40),1);}
}
