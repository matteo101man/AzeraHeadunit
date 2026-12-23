/* Host-compiled unit test for ui/decades-radio.c (catalog parser, region/decade
 * filtering, continuous 1:1 live clock across seeks, multi-day golden-ratio
 * anti-repetition, RTC-reset fallback, and touch hit-testing). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

typedef unsigned int U32;
typedef unsigned short W;
typedef void *H;
#define L(s) ((const W*)u##s)
#define rgb(r,g,b) ((U32)(((r)&255)|(((g)&255)<<8)|(((b)&255)<<16)))
#define GM_KK_CREAM rgb(251,247,229)
#define GM_KK_INK rgb(41,36,34)
#define GM_KK_BROWN rgb(94,50,27)
#define GM_KK_TAN rgb(119,86,58)
#define GM_RL_X 12
#define GM_RL_W 424
#define GM_GLOBE_PX 444
#define GM_GLOBE_PW 332
#define GM_ICON_REFRESH 7
#define GM_ICON_PLAY 22
#define GM_SFX_TICK 1
#define GM_SFX_SELECT 2
#define GM_TOAST_TEXT 1
#define GM_USB_DECADES_MAX 64
#define GM_DEC_HOST_TEST 1

typedef struct {unsigned short year,month,weekday,day,hour,minute,second,millisecond;} GM_CLOCK_TIME;
static GM_CLOCK_TIME fake_time = {2026,11,1,23,7,30,0,0};
static U32 fake_tick = 10000;
static int gm_page = 32, bt_menu_open = 0;
static const W *gm_clock_format_key = L("Software\\GMarketStandalone\\v1");

/* Fake Registry store */
static struct { char name[32]; U32 val; int used; } fake_reg[16];
static void w2a(const W *w, char *a, size_t n){size_t i=0;while(w[i]&&i+1<n){a[i]=(char)w[i];i++;}a[i]=0;}
static U32 RegOpenKeyExW(H k,const W*s,U32 o,U32 a,H*out){(void)k;(void)s;(void)o;(void)a;*out=(H)1;return 0;}
static U32 RegCreateKeyExW(H k,const W*s,U32 r,W*c,U32 o,U32 a,void*sa,H*out,U32*d){(void)k;(void)s;(void)r;(void)c;(void)o;(void)a;(void)sa;if(d)*d=1;*out=(H)1;return 0;}
static U32 RegQueryValueExW(H k,const W*n,U32*r,U32*t,unsigned char*d,U32*sz){char a[32];int i;(void)k;(void)r;w2a(n,a,sizeof a);
 for(i=0;i<16;i++)if(fake_reg[i].used&&!strcmp(fake_reg[i].name,a)){if(t)*t=4;if(d&&sz&&*sz>=4){memcpy(d,&fake_reg[i].val,4);*sz=4;}return 0;}return 2;}
static U32 RegSetValueExW(H k,const W*n,U32 r,U32 t,const unsigned char*d,U32 sz){char a[32];int i,free_i=-1;(void)k;(void)r;(void)t;(void)sz;w2a(n,a,sizeof a);
 for(i=0;i<16;i++){if(fake_reg[i].used&&!strcmp(fake_reg[i].name,a)){memcpy(&fake_reg[i].val,d,4);return 0;}if(!fake_reg[i].used&&free_i<0)free_i=i;}
 if(free_i>=0){strcpy(fake_reg[free_i].name,a);memcpy(&fake_reg[free_i].val,d,4);fake_reg[free_i].used=1;}return 0;}
static U32 RegFlushKey(H k){(void)k;return 0;}
static U32 RegCloseKey(H k){(void)k;return 0;}

static void GetLocalTime(GM_CLOCK_TIME*t){*t=fake_time;}
static U32 GetTickCount(void){return fake_tick;}
static int gm_clock_leap(int y){return !(y%4)&&((y%100)||!(y%400));}
static int gm_clock_days(int y,int m){static const int days[]={31,28,31,30,31,30,31,31,30,31,30,31};return days[m-1]+(m==2&&gm_clock_leap(y));}
static int gm_clock_valid(const GM_CLOCK_TIME*t){return t->year>=2000&&t->year<=2099&&t->month>=1&&t->month<=12&&t->day>=1&&t->day<=gm_clock_days(t->year,t->month)&&t->hour<24&&t->minute<60&&t->second<60&&t->millisecond<1000;}
static U32 gm_clock_day_number(const GM_CLOCK_TIME*t){int m,y=t->year-1;U32 n=365u*y+y/4-y/100+y/400+t->day-1;for(m=1;m<t->month;m++)n+=gm_clock_days(t->year,m);return n;}

/* Minimal UI & OS stand-ins */
static int gn_lower(int c){return c>='A'&&c<='Z'?c+32:c;}
static W ks_lower(W c){return c>='A'&&c<='Z'?(W)(c+32):c;}
static W *ks_cat(W *d,const W *s){while(*s)*d++=*s++;*d=0;return d;}
static W *controller_copy(W *d,const W *s){while(*s)*d++=*s++;*d=0;return d;}
static W *controller_number(W *o,int v){char b[16];int n=snprintf(b,sizeof b,"%d",v),i;for(i=0;i<n;i++)*o++=(W)b[i];*o=0;return o;}
static void logline(const W *s){(void)s;}
static void gm_ui_sound(U32 id){(void)id;}
static int toast_count;
static void gm_toast_show(int k,const W*t,U32 d){(void)k;(void)t;(void)d;toast_count++;}
static void shape(H dc,int k,int x,int y,int w,int h,int r,U32 f,U32 e,int th){(void)dc;(void)k;(void)x;(void)y;(void)w;(void)h;(void)r;(void)f;(void)e;(void)th;}
static void label(H dc,const W*t,int x,int y,int w,int h,int sz,U32 c,int b){(void)dc;(void)t;(void)x;(void)y;(void)w;(void)h;(void)sz;(void)c;(void)b;}
static void gm_chat_text(H dc,const W*t,int x,int y,int w,int h,int sz,int wt,U32 c,U32 fl){(void)dc;(void)t;(void)x;(void)y;(void)w;(void)h;(void)sz;(void)wt;(void)c;(void)fl;}
static void gm_puffy_button(H dc,int x,int y,int w,int h,int en,int sel){(void)dc;(void)x;(void)y;(void)w;(void)h;(void)en;(void)sel;}
static void gm_symbol(H dc,int k,int x,int y,int sz,int en){(void)dc;(void)k;(void)x;(void)y;(void)sz;(void)en;}

/* Stubbed file/thread APIs (with in-memory decades-last.txt for persistence tests) */
static char fake_last_file[64]; static U32 fake_last_len;
static int gm_boot_sibling(W*out,const W*name){ks_cat(out,name);return 1;}
static U32 GetFileAttributesW(const W*p){(void)p;return 1;}
static H CreateFileW(const W*p,U32 a,U32 s,void*sa,U32 cd,U32 f,H t){char nm[64];(void)s;(void)sa;(void)cd;(void)f;(void)t;w2a(p,nm,sizeof nm);
 if(strstr(nm,"decades-last.txt")){if(a==0x40000000u){fake_last_len=0;return (H)77;}if(fake_last_len)return (H)78;}
 return (H)(uintptr_t)0xffffffffu;}
static int ReadFile(H f,void*b,U32 n,U32*g,void*o){(void)o;
 if(f==(H)78){U32 k=fake_last_len<n?fake_last_len:n;memcpy(b,fake_last_file,k);if(g)*g=k;return 1;}
 return 0;}
static int WriteFile(H f,const void*b,U32 n,U32*w,void*o){(void)o;
 if(f==(H)77){U32 k=n<sizeof fake_last_file?n:(U32)sizeof fake_last_file;memcpy(fake_last_file,b,k);fake_last_len=k;if(w)*w=k;return 1;}
 return 0;}
static int CloseHandle(H h){(void)h;return 1;}
static H CreateThread(void*sa,U32 ss,U32(*fn)(void*),void*a,U32 fl,U32*id){(void)sa;(void)ss;(void)fn;(void)a;(void)fl;(void)id;return 0;}
static U32 WaitForSingleObject(H h,U32 ms){(void)h;(void)ms;return 0;}

/* Home radio player & UComH readiness stand-ins */
enum {GM_UM_READY=3, GM_MODE_USB=4};
static int gm_media_mode = 1, selected = 1;
static U32 fake_media_phase = GM_UM_READY, fake_car_src = 0xad;
static U32 gm_runtime_media_phase(void){return fake_media_phase;}
static void gm_runtime_source(U32*s,U32*a,U32*w){*s=fake_car_src;*a=1;*w=1;}
static int gm_runtime_source_request(U32 m){if(m==GM_MODE_USB)fake_car_src=0xad;return 1;}
static int played_calls; static U32 played_idx;
static int gm_usb_is_decades(void){return played_calls>0;}
static W gm_usb_folder[200];
static int gm_usb_radio;
static U32 gm_usb_decades_n;
static W gm_usb_decades_path[GM_USB_DECADES_MAX][200];
static W gm_usb_decades_name[GM_USB_DECADES_MAX][48];
static char gm_usb_decades_id[GM_USB_DECADES_MAX][36];
static U32 gm_usb_decades_dur[GM_USB_DECADES_MAX];
static void gm_decades_save_last(const char*station_id);
static void gm_usb_decades_play(U32 k){played_calls++;played_idx=k;selected=4;gm_decades_save_last(gm_usb_decades_id[k]);}

#include "../ui/decades-radio.c"

static int fails;
static void check(int cond, const char *msg){
    if(cond) printf("ok   %s\n", msg);
    else { printf("FAIL %s\n", msg); fails++; }
}

int main(void){
    const char *sample =
        "\xef\xbb\xbf# Azera Decades Radio Catalog v1\r\n"
        "80s|US|United States|us-80s-z100|Z100 100.3 FM NYC|1988 Pop / Top 40|7200000|80s\\US\\us-80s-z100.mp3\r\n"
        "SEG|us-80s-z100|0|3600000|Z100 100.3 FM|New York, NY|Aug 11, 1988\r\n"
        "SEG|us-80s-z100|3601200|7200000|Z100 (WHTZ) 100.3 FM|New York, NY|Dec 4, 1987\r\n"
        "80s|US|United States|us-80s-kfog|KFOG San Francisco|1982 Album Rock|10800000|80s\\US\\us-80s-kfog.mp3\r\n"
        "80s|JP|Japan|jp-80s-jwave|J-WAVE 81.3 FM Tokyo|1989 Tokyo Today!|3810000|80s\\JP\\jp-80s-jwave.mp3\r\n"
        "80s|IT|Italy|it-80s-stereonotte|RAI Stereonotte|1982 Italian Rock/Pop|7200000|80s\\IT\\it-80s-stereonotte.mp3\r\n"
        "70s|US|United States|us-70s-wnew|WNEW 102.7 FM NYC|1976 Classic Rock|5400000|70s\\US\\us-70s-wnew.mp3\r\n"
        "80s|US|Bad|bad-traversal|Evil|Bad|1000|..\\..\\evil.mp3\r\n";

    /* 1. Catalog parsing & traversal rejection */
    ks_cat(gm_dec_root, L("\\DiskB\\Decades"));
    gm_dec_total = gm_dec_parse_buf(sample, (U32)strlen(sample));
    gm_dec_scan_state = 2;
    gm_dec_view_ver++;
    check(gm_dec_total == 5, "parsed 5 valid stations and rejected .. traversal");

    /* 2. Continuous 1:1 real-time progression across station seeks */
    U32 dur = 7200000u; /* 2 hours */
    U32 p0 = gm_decades_live_ms("us-80s-z100", dur, fake_tick);
    U32 p_other = gm_decades_live_ms("jp-80s-jwave", 3810000u, fake_tick + 60000u);
    fake_tick += 240000u; /* 4 minutes pass while listening to other stations */
    U32 p1 = gm_decades_live_ms("us-80s-z100", dur, fake_tick);
    check(p1 == (p0 + 240000u) % dur, "seeking back after 4 min advances station by exactly 4 min");
    check(p_other != p0, "different stations start at distinct dial positions");

    /* 3. Multi-day golden-ratio anti-repetition at identical 7:30 AM commute time */
    U32 day_pos[7];
    int distinct_days = 1;
    for(int d = 0; d < 7; d++){
        gm_dec_clock_ready = 0;
        fake_time.day = (unsigned short)(20 + d);
        fake_time.hour = 7; fake_time.minute = 30; fake_time.second = 0;
        day_pos[d] = gm_decades_live_ms("us-80s-z100", dur, 10000u);
        for(int prev = 0; prev < d; prev++){
            U32 diff = day_pos[d] > day_pos[prev] ? day_pos[d] - day_pos[prev] : day_pos[prev] - day_pos[d];
            if(diff > dur / 2) diff = dur - diff;
            if(diff < 600000u) distinct_days = 0; /* must be >10 min apart on a 2h tape across 7 days */
        }
    }
    check(distinct_days, "7 consecutive days at 7:30 AM stay >10 min apart on a 2h broadcast");

    /* 4. RTC-reset fallback (dead battery resets to same date/earlier time -> still shifts dial) */
    gm_dec_clock_ready = 0;
    fake_time.day = 20; fake_time.hour = 0; fake_time.minute = 0;
    U32 r0 = gm_decades_live_ms("us-80s-z100", dur, 10000u);
    gm_dec_clock_ready = 0; /* simulate reboot with RTC reset backwards */
    U32 r1 = gm_decades_live_ms("us-80s-z100", dur, 10000u);
    check(r0 != r1, "RTC reset increments epoch so reboot does not repeat opening");

    /* 5. UI filtering, region selection, New hour shift, and tuning */
    gm_decades_draw(0);
    check(gm_dec_region_n == 4, "All decade shows All regions + Italy + Japan + United States");
    check(gm_dec_shown_n == 5, "All regions shows all 5 stations");
    /* Tap '80s' pill (index 2: x = 12 + 2*78 + 10 = 178, y = 390) */
    gm_decades_tap(178, 390);
    gm_decades_draw(0);
    check(gm_dec_decade == 2 && gm_dec_shown_n == 4, "tapping 80s pill filters to 4 stations");
    /* Tap Japan (alphabetical: 0=All regions, 1=Italy, 2=Japan, 3=United States -> row 2 y=70+2*48+10=176) */
    gm_decades_tap(100, 176);
    check(gm_dec_shown_n == 1 && !strcmp(gm_dec_all[gm_dec_shown[0]].id, "jp-80s-jwave"), "tapping Japan shows J-WAVE");
    /* Tap 'All regions' (row 0 y=80) then tap 2nd station on right panel (y=98+44+10=152) */
    gm_decades_tap(100, 80);
    gm_decades_tap(520, 152);
    check(played_calls == 1 && gm_usb_decades_n == 4 && played_idx == 1 && gm_page == 0,
          "tapping station hands 4-station 80s dial to Home player and switches to Home");

    /* 6. Per-station random jump moves noticeably away, keeps other stations untouched, and advances 1:1 after */
    U32 before_z = gm_decades_live_ms("us-80s-z100", dur, fake_tick);
    U32 before_jp = gm_decades_live_ms("jp-80s-jwave", 3810000u, fake_tick);
    U32 jumped_z = gm_decades_random_jump("us-80s-z100", dur, fake_tick);
    U32 dist_z = jumped_z > before_z ? jumped_z - before_z : before_z - jumped_z;
    if(dist_z > dur / 2) dist_z = dur - dist_z;
    check(dist_z >= dur / 7u, "random jump moves noticeably far from current point in station");
    check(gm_decades_live_ms("jp-80s-jwave", 3810000u, fake_tick) == before_jp,
          "random jump on one station leaves other stations untouched");
    fake_tick += 180000u; /* 3 minutes later */
    check(gm_decades_live_ms("us-80s-z100", dur, fake_tick) == (jumped_z + 180000u) % dur,
          "station continues advancing 1:1 in real time from the new random point");

    /* 7. Segment toast formatting: station+freq+location on line 1, exact airdate on line 2 */
    {
        W wt[160]; char at[160];
        gm_decades_toast_text("us-80s-z100", L("fallback"), 100000u, 0, wt, 160);
        w2a(wt, at, sizeof at);
        check(!strcmp(at, "Z100 100.3 FM  -  New York, NY\nAug 11, 1988"),
              "segment 1 toast shows station, freq, location, and Aug 11, 1988");
        gm_decades_toast_text("us-80s-z100", L("fallback"), 4000000u, 1, wt, 160);
        w2a(wt, at, sizeof at);
        check(strstr(at, "Z100 (WHTZ) 100.3 FM  -  New York, NY\nDec 4, 1987  @ ") == at,
              "segment 2 random-jump toast shows Dec 4, 1987 and timestamp");
        gm_decades_toast_text("jp-80s-jwave", L("fallback"), 50000u, 0, wt, 160);
        w2a(wt, at, sizeof at);
        check(strstr(at, "J-WAVE 81.3 FM Tokyo  -  Japan\n1989 Tokyo Today!") == at,
              "station without SEG rows falls back cleanly to catalog name/region/subtitle");
        /* Home frequency extraction above K.K. Slider */
        gm_decades_home_freq("us-80s-z100", L("fallback"), 100000u, wt, 64);
        w2a(wt, at, sizeof at);
        check(!strcmp(at, "100.3 FM"), "home freq extracts 100.3 FM from active segment");
        gm_decades_home_freq("jp-80s-jwave", L("fallback"), 50000u, wt, 64);
        w2a(wt, at, sizeof at);
        check(!strcmp(at, "81.3 FM"), "home freq falls back to catalog name frequency 81.3 FM");
    }
    /* Tap 'New hour' button (x=360, y=390) */
    U32 before_shift = gm_dec_dial_shift;
    gm_decades_tap(360, 390);
    check(gm_dec_dial_shift == before_shift + 1 && toast_count == 1, "New hour button advances dial shift");

    /* 8. Startup auto-resume: remembers previously tuned/seeked station across cold boots */
    check(fake_last_len > 0 && strstr(fake_last_file, "us-80s-kfog|2|") == fake_last_file,
          "tuning KFOG on 80s dial persisted us-80s-kfog|2| to decades-last.txt");
    /* Simulate cold reboot: clear RAM state, wait for UComH READY settle, verify KFOG auto-resumes */
    gm_dec_autostart_done = 0; gm_dec_boot_set = 0; gm_dec_ready_set = 0;
    gm_dec_decade = 0; gm_dec_region_sel = 0; played_calls = 0; played_idx = 99;
    check(gm_decades_autostart_poll(50000u) == 0, "autostart waits 450 ms after UComH READY before firing");
    check(gm_decades_autostart_poll(50500u) == 1 && played_calls == 1 &&
          !strcmp(gm_usb_decades_id[played_idx], "us-80s-kfog") && gm_dec_decade == 2,
          "cold boot auto-resumes saved KFOG station and 80s dial");
    /* Simulate SEEK to J-WAVE (index 2 on 80s dial) -> next cold boot resumes J-WAVE */
    gm_usb_decades_play(2);
    gm_dec_autostart_done = 0; gm_dec_boot_set = 0; gm_dec_ready_set = 0; played_calls = 0;
    gm_decades_autostart_poll(60000u);
    check(gm_decades_autostart_poll(60500u) == 1 && !strcmp(gm_usb_decades_id[played_idx], "jp-80s-jwave"),
          "SEEK station change persists J-WAVE for next startup");
    /* Manual source selection before READY cancels startup auto-resume */
    gm_dec_autostart_done = 0; gm_dec_boot_set = 0; gm_dec_ready_set = 0; played_calls = 0;
    gm_decades_cancel_autostart();
    check(gm_decades_autostart_poll(70000u) == 0 && gm_decades_autostart_poll(71000u) == 0 && played_calls == 0,
          "manual source tap cancels startup auto-resume");

    return fails ? 1 : 0;
}
