/* Host check of ui/chat.c (validate-chat-page.py): the page's real code with stand-ins
 * for the microphone, cloud worker hand-off and drawing. Covers tap-to-talk, sending
 * (with the Microphone page's boost), answers, the play/sync/download actions, errors,
 * loading a conversation from the stick and the sidebar/scroll taps. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned int U32;typedef void*H;typedef unsigned short W;
#define L(s) ((const W*)u##s)
#define GM_CHAT_MSGS 40
#define GM_CHAT_LIST 24
#define GM_CHAT_TEXT 300
#define GM_CV_RATE 16000u
#define GM_CV_MAX (GM_CV_RATE*8u)
#define GM_CV_MIN (GM_CV_RATE/2u)
#define GM_CV_MAX_MS 8000u
typedef struct{U32 who;W text[GM_CHAT_TEXT];} GM_CHAT_MSG;
typedef struct{char conv[17];W title[44];} GM_CHAT_ITEM;
typedef struct{GM_CHAT_MSG chat_ui[GM_CHAT_MSGS];GM_CHAT_ITEM chat_list_ui[GM_CHAT_LIST];short pcm[GM_CV_MAX];} MEM;
static MEM mem,*gm_cm=&mem;
#define gm_chat_items (gm_cm->chat_list_ui)
enum{GM_SFX_TICK=1,GM_SFX_SELECT,GM_SFX_ERROR,GM_SFX_WARN,GM_SFX_OPEN,GM_SFX_DONE};enum{GM_ICON_PLUS=1,GM_ICON_UP,GM_ICON_NEXT};enum{GM_AERO_MIC=1};enum{GM_TOAST_TEXT};
enum{GM_SYNC_IDLE,GM_SYNC_RUNNING};
typedef struct{U32 sync_state;} VIEW;static VIEW gm_cloud_view;
typedef struct{int year,month,dow,day,hour,minute,second,ms;} GM_CLOCK_TIME;
typedef struct{W title[96],artist[96];} NP;static NP gm_np;static int gm_np_ok;
typedef struct{W title[96],artist[96];} MUSIC;static MUSIC music,*gm_music=&music;static int gm_music_active;
static int gm_page=30,sound,online=1,ready=1,micfree=1,opened,closed,usb=1,toasts;static U32 tick=1000;static const W*controller_status;
static U32 gm_microphone_gain=512;
/* cloud.c state the page reads/writes */
static U32 gm_chat_res_seq,gm_chat_res_sync,gm_chat_res_downloads;static int gm_chat_res_status;static W gm_chat_res_heard[200],gm_chat_res_text[600],gm_chat_res_play[48];static char gm_chat_res_url[200];
static U32 gm_chat_dl_seq,gm_chat_dl_waiting;static int gm_chat_dl_status;static W gm_chat_dl_name[76];
static U32 gm_chat_list_seq,gm_chat_list_n,gm_chat_load_seq,gm_chat_load_n;static char gm_chat_load_conv[17];
static U32 gm_ask_chat,gm_ask_chat_samples,gm_ask_chat_list,gm_ask_chat_load,gm_ask_sync;static char gm_ask_chat_conv[17],gm_ask_load_conv[17],gm_ask_chat_context[160];
/* cloud-voice.c pieces */
static short*gm_cv_pcm;static U32 gm_cv_samples;static int gm_cv_chat_mode,cv_busy;
static int gm_cv_busy(void){return cv_busy;}static int gm_cv_mic_busy(void){return 0;}
static int gm_cv_env_ready(const W**why){if(!ready)*why=L("needs wifi");return ready;}static int gm_cv_env_mic_free(void){return micfree;}
static void gm_cv_env_kk_pause(U32 now){(void)now;}static short*gm_cv_env_buffer(void){return mem.pcm;}
static int gm_cv_open(void){opened++;return 1;}static void gm_cv_close_wave(void){closed++;}
static U32 feed;static void gm_cv_collect(void){U32 i;for(i=0;i<feed&&gm_cv_samples<GM_CV_MAX;i++)gm_cv_pcm[gm_cv_samples++]=1000;feed=0;}
static int gm_cloud_online(void){return online;}static int gm_usb_present(void){return usb;}
static int gm_clock_valid(const GM_CLOCK_TIME*t){return t->year>=2020;}static void GetLocalTime(GM_CLOCK_TIME*t){memset(t,0,sizeof*t);t->year=2026;t->month=11;t->day=20;}
static U32 gm_cloud_epoch(const GM_CLOCK_TIME*t){(void)t;return 0x6a1b2c3du;}static U32 GetTickCount(void){return tick;}
static void gm_ui_sound(U32 s){sound=(int)s;}static void gm_toast_show(U32 k,const W*t,U32 l){(void)k;(void)t;(void)l;toasts++;}
static void gn_copy(void*d,const void*s,U32 n){memcpy(d,s,n);}
static int gm_chat_cmp(const char*a,const char*b){return strcmp(a,b);}
static W played[200];static void gm_usb_leave(void){}static void gm_music_play(const W*p){memcpy(played,p,sizeof played);gm_page=25;}
static W*controller_copy(W*o,const W*i){while(*i)*o++=*i++;*o=0;return o;}static W*controller_number(W*o,int v){char b[16];int i;sprintf(b,"%d",v);for(i=0;b[i];i++)*o++=(W)b[i];*o=0;return o;}
static U32 rgb(int r,int g,int b){return (U32)(r|g<<8|b<<16);}
typedef struct{int left,top,right,bottom;} RECTX;
static H font_cached(int s,int w){(void)s;(void)w;return (H)1;}static H font_for(const W*t,int n,int s,int w){(void)t;(void)n;return font_cached(s,w);}static H SelectObject(H d,H o){(void)d;return o;}static int SetBkMode(H d,int m){(void)d;(void)m;return 1;}static U32 SetTextColor(H d,U32 c){(void)d;return c;}
static int DrawTextW(H dc,const W*t,int n,void*r,U32 f){(void)dc;(void)t;(void)n;(void)f;((RECTX*)r)->bottom=((RECTX*)r)->top+18;return 18;}
static void shape(H dc,int k,int x,int y,int w,int h,int r,U32 c,U32 o,int ww){(void)dc;(void)k;(void)x;(void)y;(void)w;(void)h;(void)r;(void)c;(void)o;(void)ww;}
static void label(H dc,const W*t,int x,int y,int w,int h,int s,U32 c,int b){(void)dc;(void)t;(void)x;(void)y;(void)w;(void)h;(void)s;(void)c;(void)b;}
static void gm_symbol(H dc,int k,int x,int y,int s,int e){(void)dc;(void)k;(void)x;(void)y;(void)s;(void)e;}
static void gm_puffy_button(H dc,int x,int y,int w,int h,int e,int s){(void)dc;(void)x;(void)y;(void)w;(void)h;(void)e;(void)s;}
static void gm_aero_icon(H dc,int id,int x,int y,int s){(void)dc;(void)id;(void)x;(void)y;(void)s;}
#include "../ui/chat.c"

static int fails;
#define CHECK(c,...) do{if(!(c)){fails++;printf("FAIL %s:%d ",__FILE__,__LINE__);printf(__VA_ARGS__);printf("\n");}else printf("ok   " #c "\n");}while(0)
static void wset(W*d,const char*s){while(*s)*d++=(W)*s++;*d=0;}
static int weq(const W*a,const char*b){while(*b&&*a==(W)*b){a++;b++;}return !*b&&!*a;}
static int wstarts(const W*a,const char*b){while(*b&&*a==(W)*b){a++;b++;}return !*b;}
int main(void){
 gm_chat_open();CHECK(gm_chat_conv[0]&&strlen(gm_chat_conv)==12&&gm_ask_chat_list,"open: conversation id %s, list asked",gm_chat_conv);
 CHECK(!strncmp(gm_chat_conv,"6a1b2c3d",8),"id starts with the start time");
 /* offline: refused, nothing opened */
 ready=0;gm_chat_tap(500,390);CHECK(gm_chat_state==GM_CHAT_IDLE&&!opened&&gm_chat_status_text,"offline refuses");ready=1;
 /* tap mic: recording; tap again too early (<0.5 s): nothing sent */
 gm_chat_tap(500,390);CHECK(gm_chat_state==GM_CHAT_REC&&gm_cv_chat_mode&&opened==1,"recording");
 feed=4000;tick+=300;gm_chat_poll(tick);gm_chat_tap(500,390);CHECK(gm_chat_state==GM_CHAT_IDLE&&!gm_ask_chat&&!gm_cv_chat_mode,"short take not sent");
 /* real question, boosted x2 */
 gm_chat_tap(500,390);feed=24000;tick+=1500;gm_chat_poll(tick);gm_chat_tap(500,390);
 CHECK(gm_chat_state==GM_CHAT_WAIT&&gm_ask_chat&&gm_ask_chat_samples==24000&&!strcmp(gm_ask_chat_conv,gm_chat_conv),"sent 24000 samples");
 CHECK(mem.pcm[0]==2000,"Microphone page gain applied (%d)",mem.pcm[0]);
 /* tapping while it thinks does not start a second one */
 gm_chat_tap(500,390);CHECK(gm_chat_state==GM_CHAT_WAIT&&opened==2,"busy while thinking");
 /* answer with a station, a sync and a download */
 gm_ask_chat=0;gm_chat_res_status=1;wset(gm_chat_res_heard,"play some jazz");wset(gm_chat_res_text,"Playing Jazz FM. I am also syncing your music.");wset(gm_chat_res_play,"Jazz FM");
 strcpy(gm_chat_res_url,"http://jazz.example/live");gm_chat_res_sync=1;gm_chat_res_downloads=1;gm_chat_res_seq++;gm_chat_poll(tick);
 CHECK(gm_chat_state==GM_CHAT_IDLE&&gm_chat_n==5,"5 messages (%u)",gm_chat_n);
 CHECK(gm_chat_msgs[0].who==1&&weq(gm_chat_msgs[0].text,"play some jazz")&&gm_chat_msgs[1].who==2,"question then answer");
 CHECK(weq(played,"http://jazz.example/live")&&gm_page==30,"station started, chat stays on screen");
 CHECK(gm_ask_sync==1&&gm_chat_msgs[3].who==3,"sync asked, notes added");
 /* download finished */
 gm_chat_dl_status=1;wset(gm_chat_dl_name,"Artist - Song.mp3");gm_chat_dl_seq++;gm_chat_poll(tick);
 CHECK(gm_chat_n==6&&wstarts(gm_chat_msgs[5].text,"Saved to Music: Artist - Song.mp3"),"download note");
 /* error answer */
 gm_chat_tap(500,390);feed=20000;gm_chat_poll(tick);gm_chat_tap(500,390);gm_ask_chat=0;
 gm_chat_res_status=-1;wset(gm_chat_res_text,"ChatGPT has answered enough for today (limit reached).");gm_chat_res_url[0]=0;gm_chat_res_sync=0;gm_chat_res_downloads=0;gm_chat_res_seq++;gm_chat_poll(tick);
 CHECK(gm_chat_n==7&&gm_chat_msgs[6].who==3&&gm_chat_state==GM_CHAT_IDLE,"error becomes a note");
 /* 8 s limit sends by itself */
 gm_chat_tap(500,390);feed=GM_CV_MAX;tick+=8100;gm_chat_poll(tick);CHECK(gm_chat_state==GM_CHAT_WAIT&&gm_ask_chat_samples==GM_CV_MAX,"8 s limit sends");
 gm_ask_chat=0;gm_chat_res_status=1;gm_chat_res_heard[0]=0;wset(gm_chat_res_text,"ok");gm_chat_res_seq++;gm_chat_poll(tick);
 /* no answer in 125 s */
 gm_chat_tap(500,390);feed=20000;gm_chat_poll(tick);gm_chat_tap(500,390);tick+=126000;gm_chat_poll(tick);CHECK(gm_chat_state==GM_CHAT_IDLE,"time out");gm_ask_chat=0;
 /* sidebar: load an older conversation */
 gm_chat_list_n=2;strcpy(gm_chat_items[0].conv,"6a1b2c3d0001");wset(gm_chat_items[0].title,"weather");strcpy(gm_chat_items[1].conv,"6a000000abcd");wset(gm_chat_items[1].title,"jazz");
 gm_chat_tap(100,126+36+10);CHECK(gm_ask_chat_load&&!strcmp(gm_ask_load_conv,"6a000000abcd")&&!strcmp(gm_chat_conv,"6a000000abcd"),"load asked for the second chat");
 gm_chat_load_n=3;strcpy(gm_chat_load_conv,"6a000000abcd");{int i;for(i=0;i<3;i++){gm_chat_msgs[i].who=(U32)(i%2+1);wset(gm_chat_msgs[i].text,"x");}}gm_chat_load_seq++;gm_chat_poll(tick);
 CHECK(gm_chat_n==3,"loaded 3 messages");
 /* New chat */
 gm_chat_tap(100,80);CHECK(gm_chat_n==0&&strcmp(gm_chat_conv,"6a000000abcd"),"new chat");
 /* full history scrolls out the oldest */
 {int i;W t[8];for(i=0;i<45;i++){t[0]=(W)('A'+i%26);t[1]=0;gm_chat_add(2,t);}CHECK(gm_chat_n==GM_CHAT_MSGS&&gm_chat_msgs[GM_CHAT_MSGS-1].text[0]=='A'+44%26,"keeps the newest 40");}
 /* Older / Newer */
 gm_chat_tap(650,390);gm_chat_tap(650,390);CHECK(gm_chat_scroll==2,"older x2");gm_chat_tap(730,390);CHECK(gm_chat_scroll==1,"newer");
 /* Sync music button */
 gm_ask_sync=0;gm_chat_tap(100,400);CHECK(gm_ask_sync==1,"sync button");
 /* leaving while recording closes the microphone */
 gm_chat_tap(500,390);gm_chat_leave();CHECK(gm_chat_state==GM_CHAT_IDLE&&!gm_cv_chat_mode,"leave closes the mic");
 /* context line */
 gm_np_ok=1;wset(gm_np.title,"Song");wset(gm_np.artist,"Band");usb=0;{char c[160];gm_chat_context(c,sizeof c);CHECK(strstr(c,"now playing: Song by Band")&&strstr(c,"no USB stick"),"context: %s",c);}
 gm_chat_draw((H)1);CHECK(1,"draws");
 printf("%s\n",fails?"FAILED":"ALL PASS");return fails!=0;}
