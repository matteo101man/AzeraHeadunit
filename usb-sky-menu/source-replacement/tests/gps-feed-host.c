/* Host test for ui/gps-feed.c (validate-gps-feed.py): the real reader against a
 * fake DrFish process image. Checks the code anchors, the two-read comparison,
 * field decoding (doubles without FP), the page text, and the log records. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
typedef uint32_t U32;typedef uint16_t W;typedef void*H;
#define L(s) ((const W*)u##s)
static int fails;
#define CHECK(c,...) do{if(!(c)){fails++;printf("FAIL: ");printf(__VA_ARGS__);printf("\n");}else{printf("ok: ");printf(__VA_ARGS__);printf("\n");}}while(0)
/* fake process memory: code anchors + datagram */
static unsigned char mem[0xA4BF0+0x200];static int torn,anchors_bad,opened,closed;static unsigned char logbuf[200000];static U32 loglen;
static W*controller_copy(W*o,const W*s){while(*s)*o++=*s++;*o=0;return o;}
static W*controller_number(W*o,int v){char b[16];int i,n=sprintf(b,"%d",v);for(i=0;i<n;i++)*o++=(W)b[i];*o=0;return o;}
static H LoadLibraryW(const W*n){(void)n;return (H)1;}
typedef struct {U32 size,usage,pid,heap,module,threads,parent;long pri;U32 flags;W exe[260];U32 membase,accesskey;} PE;
static H snap(U32 a,U32 b){(void)a;(void)b;return (H)5;}
static int step;
static void setexe(PE*e,const char*s){int i;for(i=0;s[i];i++)e->exe[i]=(W)s[i];e->exe[i]=0;}
static int first(H s,PE*e){(void)s;step=0;setexe(e,"device.exe");e->pid=1;return 1;}
static int next(H s,PE*e){(void)s;step++;if(step==1){setexe(e,"DrFish.exe");e->pid=0x77;return 1;}if(step==2){setexe(e,"HMA2Navi.exe");e->pid=0x78;return 1;}return 0;}
static int closesnap(H s){(void)s;return 1;}
static void*GetProcAddressW(H h,const W*n){(void)h;if(n[0]=='C'&&n[1]=='r')return (void*)snap;if(n[7]=='3'&&n[9]=='F')return (void*)first;if(n[7]=='3'&&n[9]=='N')return (void*)next;return (void*)closesnap;}
static H OpenProcess(U32 a,int b,U32 pid){(void)b;opened++;return a==0x10&&pid==0x77?(H)9:0;}
static int reads;
static int ReadProcessMemory(H p,const void*va,void*out,U32 n,U32*got){U32 a=(U32)(uintptr_t)va;(void)p;
 if(a+n>sizeof mem)return 0;memcpy(out,mem+a,n);
 if(anchors_bad&&a==0x15270)((unsigned char*)out)[0]^=1;
 if(torn&&a==0xA4BF0){reads++;if(reads%2==0)((unsigned char*)out)[100]^=0xff;}
 *got=n;return 1;}
static int CloseHandle(H h){(void)h;closed++;return 1;}
static int CreateDirectoryW(const W*p,void*s){(void)p;(void)s;return 1;}
static U32 GetFileAttributesW(const W*p){(void)p;return 0x10;}   /* the stick is in */
static U32 GetModuleFileNameW(H h,W*o,U32 n){(void)h;(void)o;(void)n;return 0;}
static H CreateFileW(const W*p,U32 a,U32 s,void*x,U32 d,U32 f,H t){(void)p;(void)a;(void)s;(void)x;(void)d;(void)f;(void)t;return (H)3;}
static U32 SetFilePointer(H h,int a,int*b,U32 c){(void)h;(void)a;(void)b;(void)c;return 0;}
static int WriteFile(H h,const void*d,U32 n,U32*w,void*o){(void)h;(void)o;if(loglen+n<sizeof logbuf){memcpy(logbuf+loglen,d,n);loglen+=n;}*w=n;return 1;}
#define extern static
#include "../ui/gps-feed.c"
#undef extern
static void put32(U32 at,U32 v){memcpy(mem+at,&v,4);}
static void putd(U32 at,double v){memcpy(mem+at,&v,8);}
static void msg(U32 seq,int fix,int sats,double lat,double lon,double mps,double hdg){U32 b=0xA4BF0;
 put32(b,1001);put32(b+4,seq);put32(b+0x44,(U32)(int)(lon*3600000.0));put32(b+0x48,(U32)(int)(lat*3600000.0));
 putd(b+0x50,hdg);putd(b+0x58,mps);put32(b+0xA0,(U32)sats);put32(b+0xA4,(U32)fix);}
static void text(char*out){W t[200];int i;gm_gps_text(t);for(i=0;t[i];i++)out[i]=(char)t[i];out[i]=0;}
int main(void){char s[300];U32 now=1000;
 put32(0x15270,0xE3A03C71);put32(0x15278,0xE3830048);put32(0x1574C,0xE3A02C03);put32(0x15750,0xE38230E9);put32(0x15760,0xE3A02C02);
 msg(10,2,9,37.33721,-121.88954,13.4,271.5);
 gm_gps_poll(now);text(s);
 CHECK(gm_gps_state==GM_GPS_LIVE&&gm_gps_navi==1,"finds DrFish, sees HMA2Navi, anchors ok, live (state %u)",gm_gps_state);
 CHECK(gm_gps_fix==2&&gm_gps_sats==9,"fix 3D, 9 satellites");
 CHECK(gm_gps_speed10==134&&gm_gps_heading10==1785,"doubles decoded without FP + CCW-E->CW-N heading: speed x10=%d heading x10=%d",gm_gps_speed10,gm_gps_heading10);
 CHECK(!strncmp(s,"GPS 3D, 9 sat, 37.3372",22)&&strstr(s,", -121.8895")&&strstr(s,", 30 mph"),"page text: %s",s);
 CHECK(loglen==64*2+12+512&&!memcmp(logbuf,"#RUN",4)&&!memcmp(logbuf+64,"#RUN",4)&&!memcmp(logbuf+128,"HBMR",4),"log: #RUN lines (waiting, live) then an HBMR record, %u bytes",loglen);
 {U32 before=loglen;gm_gps_poll(now+300);CHECK(loglen==before,"at most one read a second");}
 {U32 before=loglen;gm_gps_poll(now+1100);CHECK(loglen==before,"same sequence number: no new record");}
 msg(11,0,3,0,0,0,0);gm_gps_poll(now+2200);text(s);CHECK(!strcmp(s,"GPS no fix, 3 sat"),"no fix text: %s",s);
 torn=1;msg(12,2,8,38.9,-77.03,0,0);{int f=gm_gps_fix;gm_gps_poll(now+3300);CHECK(gm_gps_fix==f,"torn copy (two reads differ) is ignored");}torn=0;
 gm_gps_poll(now+4400);CHECK(gm_gps_fix==2&&gm_gps_lat36==(int)(38.9*3600000.0),"next clean read accepted");
 /* a different DrFish build: refuse */
 gm_gps_drop();gm_gps_last_try=0;anchors_bad=1;gm_gps_state=0;gm_gps_poll(now+20000);text(s);
 CHECK(gm_gps_state==GM_GPS_WRONG_BUILD&&!gm_gps_process,"unknown DrFish build refused: %s",s);
 {FILE*f=fopen("gps-feed.bin","wb");if(f){fwrite(logbuf,1,loglen,f);fclose(f);}}
 printf("%s\n",fails?"FAILED":"ALL PASS");return fails!=0;}
