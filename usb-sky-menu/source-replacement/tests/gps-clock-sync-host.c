/* Host verification of production ui/clock-keep.c GPS atomic UTC sync,
 * 1024-week WNRO correction (against real E:\GMarketLogs\gps-feed.bin timestamps),
 * US Eastern EST/EDT automatic DST transitions, and LibClock 0x34/0x41 dash sync. */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#define AZERA_STANDALONE 1
typedef uint32_t U32; typedef uint16_t W; typedef void* H;
#define L(s) ((const W*)u##s)

typedef struct {unsigned short year,month,weekday,day,hour,minute,second,millisecond;} GM_CLOCK_TIME;
typedef struct {unsigned short year,month,weekday,day,hour,minute,second,millisecond;} GM_ZONE_DATE;
typedef struct {int bias;W standard_name[32];GM_ZONE_DATE standard_date;int standard_bias;W daylight_name[32];GM_ZONE_DATE daylight_date;int daylight_bias;} GM_ZONE_INFO;

static GM_CLOCK_TIME fake_local = {2026,11,1,23,20,6,50,0};
static GM_ZONE_INFO fake_tz;
static U32 fake_tz_status = 0; /* 0 = unknown/factory UTC bias=0 */
static U32 fake_tick = 10000;
static int gm_clock_format24 = 0;
static int dash_sent, dash_h, dash_m, dash_s, dash_f24;
static int toast_count;

static void GetLocalTime(GM_CLOCK_TIME*t){*t=fake_local;}
static int SetLocalTime(const GM_CLOCK_TIME*t){fake_local=*t;return 1;}
static U32 GetTimeZoneInformation(GM_ZONE_INFO*z){*z=fake_tz;return fake_tz_status;}
static int SetTimeZoneInformation(const GM_ZONE_INFO*z){fake_tz=*z;fake_tz_status=1;return 1;}
static U32 GetTickCount(void){return fake_tick;}
static int gm_boot_sibling(W*p,const W*n){(void)p;(void)n;return 0;}
static H CreateFileW(const W*a,U32 b,U32 c,void*d,U32 e,U32 f,H g){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;return (H)(intptr_t)-1;}
static int ReadFile(H a,void*b,U32 c,U32*d,void*e){(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
static int WriteFile(H a,const void*b,U32 c,U32*d,void*e){(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
static int CloseHandle(H a){(void)a;return 1;}
static H CreateFileMappingW(H a,void*b,U32 c,U32 d,U32 e,const W*f){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;return 0;}
static void* MapViewOfFile(H a,U32 b,U32 c,U32 d,U32 e){(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
static W* controller_copy(W*o,const W*s){while(*s)*o++=*s++;*o=0;return o;}
static W* controller_number(W*o,int v){char b[16];int i,n=sprintf(b,"%d",v);for(i=0;i<n;i++)*o++=(W)b[i];*o=0;return o;}
static void logline(const W*s){(void)s;}
enum{GM_TOAST_TEXT=1};
static void gm_toast_show(int k,const W*m,int p){(void)k;(void)m;(void)p;toast_count++;}

static void gm_time_zone_zero(GM_ZONE_INFO*t){memset(t,0,sizeof *t);}
static void gm_time_zone_name(W*out,const W*name){int i;for(i=0;i<31&&name[i];i++)out[i]=name[i];out[i]=0;}
static int gm_clock_leap(int y){return !(y%4)&&((y%100)||!(y%400));}
static int gm_clock_days(int y,int m){static const int days[]={31,28,31,30,31,30,31,31,30,31,30,31};return days[m-1]+(m==2&&gm_clock_leap(y));}
static int gm_clock_valid(const GM_CLOCK_TIME*t){return t->year>=2000&&t->year<=2099&&t->month>=1&&t->month<=12&&t->day>=1&&t->day<=gm_clock_days(t->year,t->month)&&t->hour<24&&t->minute<60&&t->second<60&&t->millisecond<1000;}
static U32 gm_clock_day_number(const GM_CLOCK_TIME*t){int m,y=t->year-1;U32 n=365u*y+y/4-y/100+y/400+t->day-1;for(m=1;m<t->month;m++)n+=gm_clock_days(t->year,m);return n;}

/* GPS stand-ins matching ui/gps-feed.c */
enum {GM_GPS_NO_TOOLHELP=1,GM_GPS_NO_DRFISH,GM_GPS_OPEN_FAILED,GM_GPS_WRONG_BUILD,GM_GPS_READ_FAILED,GM_GPS_WAITING,GM_GPS_LIVE};
static U32 gm_gps_state=GM_GPS_LIVE,gm_gps_time_tick=10000;
static int gm_gps_fix,gm_gps_sats,gm_gps_utc_yr,gm_gps_utc_mo,gm_gps_utc_dy,gm_gps_utc_hr,gm_gps_utc_mn,gm_gps_utc_sc,gm_gps_time_ok;

static int gm_runtime_clock_send(int h,int m,int s,int f24){dash_sent++;dash_h=h;dash_m=m;dash_s=s;dash_f24=f24;return 1;}

#include "../ui/clock-keep.c"

static void check_conv(const char*tag,int yr,int mo,int dy,int hr,int mn,int sc,
                       int ey,int emo,int edy,int ehr,int emn,int esc,int edst){
 GM_CLOCK_TIME out;int dst=-1;
 if(!gm_clock_gps_to_local(yr,mo,dy,hr,mn,sc,0,&out,&dst)){printf("FAIL %s: conv returned 0\n",tag);exit(1);}
 printf("  %-26s -> %04u-%02u-%02u %02u:%02u:%02u %s\n",tag,out.year,out.month,out.day,out.hour,out.minute,out.second,dst?"EDT":"EST");
 if(out.year!=ey||out.month!=emo||out.day!=edy||out.hour!=ehr||out.minute!=emn||out.second!=esc||dst!=edst){
  printf("FAIL %s: expected %04d-%02d-%02d %02d:%02d:%02d %s\n",tag,ey,emo,edy,ehr,emn,esc,edst?"EDT":"EST");exit(2);
 }
}

int main(void){
 /* 1. Factory KST (-540), UTC (0), AND WinCE ROM Redmond Pacific default (480) auto-configure to US Eastern (300 + US DST) */
 fake_tz.bias = 480; fake_tz_status = 1; gm_clock_tz_ready = 0; gm_time_zone_user_set = 0;
 gm_clock_ensure_est();
 if(fake_tz.bias!=300||fake_tz.daylight_bias!=-60||fake_tz.daylight_date.month!=3||fake_tz.standard_date.month!=11){
  puts("FAIL: ensure_est did not override WinCE ROM PST (480) to US Eastern (300)");return 3;
 }
 fake_tz.bias = -540; fake_tz_status = 1; gm_clock_tz_ready = 0; gm_time_zone_user_set = 0;
 gm_clock_ensure_est();
 if(fake_tz.bias!=300||fake_tz.daylight_bias!=-60||fake_tz.daylight_date.month!=3||fake_tz.standard_date.month!=11){
  puts("FAIL: ensure_est did not configure US Eastern");return 3;
 }
 puts("ok: factory ROM PST (480) and KST (-540) auto-configured to US Eastern (bias=300, US DST on)");

 /* 2. Real car gps-feed.bin timestamps (with 1024-week WNRO!) + Georgia drive 2026-11-26 + DST boundaries */
 check_conv("Real car drive 1 (WNRO)", 2007, 4, 9,  1,18, 5,  2026,11,22, 20,18, 5, 0);
 check_conv("Real car drive 2 (WNRO)", 2007, 4,10,  1,22,36,  2026,11,23, 20,22,36, 0);
 check_conv("Georgia drive (WNRO EST)",2007, 4,12, 18, 0,52,  2026,11,26, 13, 0,52, 0);
 check_conv("Summer EDT (unrolled)",   2026, 7, 4, 18,30, 0,  2026, 7, 4, 14,30, 0, 1);
 check_conv("Summer EDT (WNRO)",       2006,11,18, 18,30, 0,  2026, 7, 4, 14,30, 0, 1);
 check_conv("DST spring -1s (EST)",    2026, 3, 8,  6,59,59,  2026, 3, 8,  1,59,59, 0);
 check_conv("DST spring  0s (EDT)",    2026, 3, 8,  7, 0, 0,  2026, 3, 8,  3, 0, 0, 1);
 check_conv("DST fall   -1s (EDT)",    2026,11, 1,  5,59,59,  2026,11, 1,  1,59,59, 1);
 check_conv("DST fall    0s (EST)",    2026,11, 1,  6, 0, 0,  2026,11, 1,  1, 0, 0, 0);

 /* 3. Pre-fix 1980 sentinel must be rejected */
 gm_gps_fix=0;gm_gps_sats=0;gm_gps_time_ok=0;
 if(gm_clock_gps_take()){puts("FAIL: accepted pre-fix");return 4;}

 /* 4. First live GPS atomic fix sets WinCE clock + dash clock (0x34/0x41) + 1 toast */
 gm_gps_fix=2;gm_gps_sats=9;gm_gps_time_ok=1;gm_gps_time_tick=fake_tick;
 gm_gps_utc_yr=2007;gm_gps_utc_mo=4;gm_gps_utc_dy=10;gm_gps_utc_hr=1;gm_gps_utc_mn=22;gm_gps_utc_sc=36;
 if(!gm_clock_gps_take()){puts("FAIL: first GPS lock did not trigger initial sync");return 5;}
 if(fake_local.year!=2026||fake_local.month!=11||fake_local.day!=23||fake_local.hour!=20||fake_local.minute!=22||fake_local.second!=36){
  puts("FAIL: SetLocalTime received wrong time");return 6;
 }
 if(dash_sent!=1||dash_h!=20||dash_m!=22||dash_s!=36||dash_f24!=0){
  printf("FAIL: dash clock send mismatch sent=%d %02d:%02d:%02d f24=%d\n",dash_sent,dash_h,dash_m,dash_s,dash_f24);return 7;
 }
 puts("ok: WinCE SetLocalTime + dash multigauge 0x34/0x41 synced to 2026-11-23 20:22:36 EST");

 /* 5. Quiet maintenance: 10s later -> no redundant SetLocalTime/toast */
 fake_tick += 10000; gm_gps_time_tick = fake_tick;
 if(gm_clock_gps_take()){puts("FAIL: unexpected re-toast within 60s");return 8;}
 if(dash_sent!=1){puts("FAIL: unexpected redundant dash send");return 9;}

 puts("ALL PASS: GPS atomic UTC sync, 1024-week WNRO unwrap, Eastern EST/EDT auto-DST, and dash clock sync!");
 return 0;
}
