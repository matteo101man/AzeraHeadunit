/* Keeps the head unit's clock and dash multigauge clock synced automatically.
 *  - Configures Eastern Time (EST/EDT with automatic US DST) if CE comes up on
 *    factory UTC/KST or blank timezone rules.
 *  - On start, moves the clock forward to the newest of build time and clock.txt
 *    so the clock is sensible immediately before GPS lock.
 *  - As soon as DrFish reports a live GPS fix (fix>=1, sats>=3), automatically
 *    syncs BOTH WinCE local time (SetLocalTime) and the car's physical dash
 *    clock (LibClock multigauge 0x34/0x41) to GPS atomic UTC converted to
 *    Eastern Time (or configured US zone) with automatic US DST and automatic
 *    1024-week GPS Week Number Rollover (WNRO) correction for the 2011 GPS chip.
 *  - Also preserves iPhone USB time sync as a secondary fallback before GPS lock. */
#define GM_TIME_MAGIC 0x454d4954u   /* "TIME" */
#define GM_EPOCH_1970_DAY 719162u   /* gm_clock_day_number(1970-01-01) */
typedef struct {U32 magic,size,sequence,utc_low,utc_high;int tz_seconds;U32 tick,source;} GM_PHONE_TIME;   /* iphone-usb/ce/phone-time.h */
static U32 gm_clock_saved_at,gm_clock_phone_seq,gm_clock_phone_last;static int gm_clock_kept;
static int gm_clock_gps_synced,gm_clock_gps_dst;
static U32 gm_clock_gps_at,gm_clock_dash_at;
static GM_PHONE_TIME*gm_clock_phone;
static const W*gm_clock_note;   /* last start/sync result, for the log */
static int gm_clock_two(const char*s){return (s[0]==' '?0:s[0]-'0')*10+s[1]-'0';}
/* __DATE__ "Nov 23 2026", __TIME__ "22:15:45": the build machine's local time. */
static void gm_clock_built(GM_CLOCK_TIME*t){static const char months[]="JanFebMarAprMayJunJulAugSepOctNovDec";const char*d=__DATE__,*c=__TIME__;int m;
 for(m=0;m<12;m++)if(d[0]==months[m*3]&&d[1]==months[m*3+1]&&d[2]==months[m*3+2])break;
 t->year=(unsigned short)((d[7]-'0')*1000+(d[8]-'0')*100+(d[9]-'0')*10+(d[10]-'0'));t->month=(unsigned short)(m+1);t->day=(unsigned short)gm_clock_two(d+4);
 t->hour=(unsigned short)gm_clock_two(c);t->minute=(unsigned short)gm_clock_two(c+3);t->second=(unsigned short)gm_clock_two(c+6);t->millisecond=0;t->weekday=0;}
static int gm_clock_before(const GM_CLOCK_TIME*a,const GM_CLOCK_TIME*b){U32 x=gm_clock_day_number(a),y=gm_clock_day_number(b);
 if(x!=y)return x<y;return (a->hour*3600+a->minute*60+a->second)<(b->hour*3600+b->minute*60+b->second);}
static int gm_clock_file(W*p){return gm_boot_sibling(p,L("clock.txt"));}
/* clock.txt: "YYYY-MM-DD HH:MM:SS" */
static int gm_clock_read_saved(GM_CLOCK_TIME*t){W p[280];char b[32];U32 got=0;H f;int i;
 if(!gm_clock_file(p))return 0;f=CreateFileW(p,0x80000000u,1,0,3,0x80,0);if(f==(H)0xffffffffu)return 0;
 for(i=0;i<32;i++)b[i]=0;ReadFile(f,b,19,&got,0);CloseHandle(f);if(got<19)return 0;
 for(i=0;i<19;i++){char c=b[i];if(i==4||i==7){if(c!='-')return 0;}else if(i==10){if(c!=' ')return 0;}else if(i==13||i==16){if(c!=':')return 0;}else if(c<'0'||c>'9')return 0;}
 t->year=(unsigned short)((b[0]-'0')*1000+(b[1]-'0')*100+gm_clock_two(b+2));t->month=(unsigned short)gm_clock_two(b+5);t->day=(unsigned short)gm_clock_two(b+8);
 t->hour=(unsigned short)gm_clock_two(b+11);t->minute=(unsigned short)gm_clock_two(b+14);t->second=(unsigned short)gm_clock_two(b+17);t->millisecond=0;t->weekday=0;
 return gm_clock_valid(t);}
static void gm_clock_put2(char*o,int v){o[0]=(char)('0'+v/10%10);o[1]=(char)('0'+v%10);}
static void gm_clock_save(void){GM_CLOCK_TIME t;W p[280];char b[24];U32 wrote=0;H f;
 GetLocalTime(&t);if(!gm_clock_valid(&t)||!gm_clock_file(p))return;
 gm_clock_put2(b,t.year/100);gm_clock_put2(b+2,t.year%100);b[4]='-';gm_clock_put2(b+5,t.month);b[7]='-';gm_clock_put2(b+8,t.day);b[10]=' ';
 gm_clock_put2(b+11,t.hour);b[13]=':';gm_clock_put2(b+14,t.minute);b[16]=':';gm_clock_put2(b+17,t.second);b[19]='\r';b[20]='\n';
 f=CreateFileW(p,0x40000000u,0,0,2,0x80,0);if(f==(H)0xffffffffu)return;WriteFile(f,b,21,&wrote,0);CloseHandle(f);gm_clock_saved_at=GetTickCount();}
static void gm_clock_log(const W*what,const GM_CLOCK_TIME*t){W line[120],*o=controller_copy(line,what);
 if(t){o=controller_copy(o,L(" "));o=controller_number(o,t->year);o=controller_copy(o,L("-"));if(t->month<10)o=controller_copy(o,L("0"));o=controller_number(o,t->month);
  o=controller_copy(o,L("-"));if(t->day<10)o=controller_copy(o,L("0"));o=controller_number(o,t->day);o=controller_copy(o,L(" "));if(t->hour<10)o=controller_copy(o,L("0"));o=controller_number(o,t->hour);
  o=controller_copy(o,L(":"));if(t->minute<10)o=controller_copy(o,L("0"));controller_number(o,t->minute);}
 logline(line);}
#ifndef GM_TIME_ZONE_INCLUDED
static int gm_time_zone_user_set;
#endif
static int gm_clock_tz_ready,gm_clock_gps_bias=300;
static void gm_clock_tz_changed(void){gm_clock_tz_ready=1;gm_clock_gps_synced=0;gm_clock_gps_at=0;}
/* Read optional persisted user timezone ("bias dst", e.g. "300 1") from \DiskA3\GMarket\timezone.txt. */
static int gm_clock_read_tz_pref(int*out_bias,int*out_dst){W p[280];char b[24];U32 got=0,i=0;H f;int neg=0,v=0,any=0,dst=1;
 if(!gm_boot_sibling(p,L("timezone.txt")))return 0;
 f=CreateFileW(p,0x80000000u,1,0,3,0x80,0);if(f==(H)0xffffffffu)return 0;
 for(i=0;i<sizeof b;i++)b[i]=0;ReadFile(f,b,20,&got,0);CloseHandle(f);if(!got)return 0;
 i=0;while(i<got&&(b[i]==' '||b[i]=='\t'))i++;
 if(i<got&&b[i]=='-'){neg=1;i++;}
 while(i<got&&b[i]>='0'&&b[i]<='9'){v=v*10+(b[i]-'0');any=1;i++;if(v>900)return 0;}
 if(!any)return 0;if(neg)v=-v;
 if(!(v==0||v==300||v==360||v==420||v==480||v==540||v==600))return 0;
 while(i<got&&(b[i]==' '||b[i]=='\t'))i++;
 if(i<got&&(b[i]=='0'||b[i]=='1'))dst=b[i]-'0';
 if(v==0||v==600)dst=0;
 *out_bias=v;*out_dst=dst;return 1;}
/* Ensure CE timezone defaults to US Eastern (EST UTC-5 / auto EDT UTC-4).
 * WinCE 6.0 cold-boots out of ROM with Redmond Pacific Time (bias=480, UTC-8), which
 * previously made GPS sync 3-4 hours behind Georgia Eastern Time unless overridden! */
static void gm_clock_ensure_est(void){GM_ZONE_INFO tz;int bias=300,dst=1;const W*sn=L("Eastern Standard Time"),*dn=L("Eastern Daylight Time");
 if(gm_time_zone_user_set){gm_clock_tz_ready=1;return;}
 if(gm_clock_read_tz_pref(&bias,&dst)){gm_time_zone_user_set=1;
  if(bias==360){sn=L("Central Standard Time");dn=L("Central Daylight Time");}
  else if(bias==420){sn=L("Mountain Standard Time");dn=L("Mountain Daylight Time");}
  else if(bias==480){sn=L("Pacific Standard Time");dn=L("Pacific Daylight Time");}
  else if(bias==540){sn=L("Alaskan Standard Time");dn=L("Alaskan Daylight Time");}
  else if(bias==600){sn=L("Hawaiian Standard Time");dn=sn;dst=0;}
  else if(bias==0){sn=L("UTC");dn=sn;dst=0;}}
 gm_time_zone_zero(&tz);tz.bias=bias;
 gm_time_zone_name(tz.standard_name,sn);
 gm_time_zone_name(tz.daylight_name,dn);
 if(dst){
  tz.daylight_date.month=3;tz.daylight_date.day=2;tz.daylight_date.hour=2;
  tz.standard_date.month=11;tz.standard_date.day=1;tz.standard_date.hour=2;
  tz.daylight_bias=-60;}
 SetTimeZoneInformation(&tz);
 gm_clock_tz_ready=1;
}
/* Once, at G Market start. */
static void gm_clock_keep_start(void){GM_CLOCK_TIME now,floor,saved;
 if(gm_clock_kept)return;gm_clock_kept=1;
 gm_clock_ensure_est();
 gm_clock_built(&floor);if(gm_clock_read_saved(&saved)&&gm_clock_before(&floor,&saved))floor=saved;
 GetLocalTime(&now);
 if(gm_clock_valid(&now)&&!gm_clock_before(&now,&floor)){gm_clock_log(L("Clock: kept"),&now);return;}
 if(SetLocalTime(&floor)){gm_clock_log(L("Clock: was behind; set to the saved/built time"),&floor);gm_clock_save();}
 else gm_clock_log(L("Clock: was behind but could not be set"),&now);}
/* 1970-01-01 + seconds -> calendar (UTC + offset already applied). */
static void gm_clock_from_epoch(U32 s,GM_CLOCK_TIME*t){U32 days=s/86400u,rem=s%86400u;int y=1970,m=1;
 while(days>=(U32)(gm_clock_leap(y)?366:365)){days-=(U32)(gm_clock_leap(y)?366:365);y++;}
 while(days>=(U32)gm_clock_days(y,m)){days-=(U32)gm_clock_days(y,m);m++;}
 t->year=(unsigned short)y;t->month=(unsigned short)m;t->day=(unsigned short)(days+1);t->hour=(unsigned short)(rem/3600u);t->minute=(unsigned short)(rem/60u%60u);t->second=(unsigned short)(rem%60u);t->millisecond=0;t->weekday=0;}
static U32 gm_clock_to_epoch(const GM_CLOCK_TIME*t){U32 d=gm_clock_day_number(t);
 if(d<GM_EPOCH_1970_DAY)return 0;
 return (d-GM_EPOCH_1970_DAY)*86400u+(U32)t->hour*3600u+(U32)t->minute*60u+(U32)t->second;}
/* Sakamoto day-of-week: 0=Sun..6=Sat */
static int gm_clock_dow(int y,int m,int d){static const int o[12]={0,3,2,5,0,3,5,1,4,6,2,4};if(m<3)y--;return (y+y/4-y/100+y/400+o[m-1]+d)%7;}
/* Convert GPS atomic UTC (with automatic 1024-week WNRO correction) to Eastern / US local time. */
static int gm_clock_gps_to_local(int yr,int mo,int dy,int hr,int mn,int sc,U32 age_ms,GM_CLOCK_TIME*out,int*out_dst){
 GM_CLOCK_TIME raw,built,utc,st,en;U32 d,floor_d,utc_ep,st_ep,en_ep;int bias_min=300,use_dst=1,dst=0;
 raw.year=(unsigned short)yr;raw.month=(unsigned short)mo;raw.day=(unsigned short)dy;
 raw.hour=(unsigned short)hr;raw.minute=(unsigned short)mn;raw.second=(unsigned short)sc;raw.millisecond=0;raw.weekday=0;
 if(!gm_clock_valid(&raw))return 0;
 gm_clock_built(&built);
 floor_d=gm_clock_day_number(&built);
 if(floor_d>3584u)floor_d-=3584u; /* half of a 1024-week epoch (~9.8 yr): unwraps WNRO cleanly */
 d=gm_clock_day_number(&raw);
 /* Unwrap 10-bit GPS Week Number Rollover (1024 weeks = 7168 days): e.g. 2007-04-10 -> 2026-11-24. */
 while(d<floor_d)d+=7168u;
 if(d<GM_EPOCH_1970_DAY)return 0;
 utc_ep=(d-GM_EPOCH_1970_DAY)*86400u+(U32)hr*3600u+(U32)mn*60u+(U32)sc+(age_ms/1000u);
 gm_clock_from_epoch(utc_ep,&utc);
 /* Ensure our default US Eastern (or explicit user-saved) timezone is active before reading bias. */
 if(!gm_clock_tz_ready)gm_clock_ensure_est();
 if(gm_time_zone_user_set){GM_ZONE_INFO tz;U32 zst;gm_time_zone_zero(&tz);zst=GetTimeZoneInformation(&tz);
  if(zst<=2&&(tz.bias==0||(tz.bias>=240&&tz.bias<=600))){bias_min=tz.bias;use_dst=(tz.bias==0||tz.bias==600)?0:(tz.daylight_bias==-60);}}
 gm_clock_gps_bias=bias_min;
 if(use_dst){
  int y=utc.year,mar1=gm_clock_dow(y,3,1),nov1=gm_clock_dow(y,11,1);
  int start_day=8+(7-mar1)%7,end_day=1+(7-nov1)%7;
  st.year=(unsigned short)y;st.month=3;st.day=(unsigned short)start_day;st.hour=2;st.minute=0;st.second=0;st.millisecond=0;st.weekday=0;
  en.year=(unsigned short)y;en.month=11;en.day=(unsigned short)end_day;en.hour=2;en.minute=0;en.second=0;en.millisecond=0;en.weekday=0;
  st_ep=gm_clock_to_epoch(&st)+(U32)bias_min*60u;           /* 2:00 AM Standard -> UTC */
  en_ep=gm_clock_to_epoch(&en)+(U32)(bias_min-60)*60u;      /* 2:00 AM Daylight -> UTC */
  if(utc_ep>=st_ep&&utc_ep<en_ep)dst=1;
 }
 {int eff_bias_sec=(bias_min-(dst?60:0))*60;
  if(utc_ep<=(U32)eff_bias_sec)return 0;
  gm_clock_from_epoch(utc_ep-(U32)eff_bias_sec,out);
  out->weekday=(unsigned short)gm_clock_dow(out->year,out->month,out->day);
 }
 if(out_dst)*out_dst=dst;
 return gm_clock_valid(out);
}
static void gm_clock_push_dash(const GM_CLOCK_TIME*t){
#ifdef AZERA_STANDALONE
 if(gm_runtime_clock_send(t->hour,t->minute,t->second,gm_clock_format24))gm_clock_dash_at=GetTickCount()|1u;
#else
 (void)t;
#endif
}
static const W*gm_clock_zone_log_msg(int bias,int dst){
 if(bias==360)return dst?L("Clock: synced from GPS atomic UTC (CDT)"):L("Clock: synced from GPS atomic UTC (CST)");
 if(bias==420)return dst?L("Clock: synced from GPS atomic UTC (MDT)"):L("Clock: synced from GPS atomic UTC (MST)");
 if(bias==480)return dst?L("Clock: synced from GPS atomic UTC (PDT)"):L("Clock: synced from GPS atomic UTC (PST)");
 if(bias==540)return dst?L("Clock: synced from GPS atomic UTC (AKDT)"):L("Clock: synced from GPS atomic UTC (AKST)");
 if(bias==600)return L("Clock: synced from GPS atomic UTC (HST)");
 if(bias==0)return L("Clock: synced from GPS atomic UTC (UTC)");
 return dst?L("Clock: synced from GPS atomic UTC (EDT)"):L("Clock: synced from GPS atomic UTC (EST)");}
static const W*gm_clock_zone_toast_msg(int bias,int dst){
 if(bias==360)return dst?L("Clock synced from GPS (CDT)."):L("Clock synced from GPS (CST).");
 if(bias==420)return dst?L("Clock synced from GPS (MDT)."):L("Clock synced from GPS (MST).");
 if(bias==480)return dst?L("Clock synced from GPS (PDT)."):L("Clock synced from GPS (PST).");
 if(bias==540)return dst?L("Clock synced from GPS (AKDT)."):L("Clock synced from GPS (AKST).");
 if(bias==600)return L("Clock synced from GPS (HST).");
 if(bias==0)return L("Clock synced from GPS (UTC).");
 return dst?L("Clock synced from GPS (EDT)."):L("Clock synced from GPS (EST).");}
static int gm_clock_gps_take(void){
 GM_CLOCK_TIME local,cur;U32 now=GetTickCount(),age,lep,cep,diff;int dst=0,first;
 if(!gm_gps_time_ok||gm_gps_state!=GM_GPS_LIVE||gm_gps_fix<1||gm_gps_sats<3)return 0;
 age=(U32)(now-gm_gps_time_tick);
 if(age>5000u)return 0;
 if(gm_clock_gps_synced&&gm_clock_gps_at&&(U32)(now-gm_clock_gps_at)<60000u)return 0;
 if(!gm_clock_gps_to_local(gm_gps_utc_yr,gm_gps_utc_mo,gm_gps_utc_dy,gm_gps_utc_hr,gm_gps_utc_mn,gm_gps_utc_sc,age,&local,&dst))return 0;
 GetLocalTime(&cur);
 lep=gm_clock_to_epoch(&local);cep=gm_clock_valid(&cur)?gm_clock_to_epoch(&cur):0u;
 diff=lep>=cep?lep-cep:cep-lep;
 first=!gm_clock_gps_synced;
 gm_clock_gps_at=now|1u;gm_clock_gps_dst=dst;
 if(first||diff>=3u){
  if(!SetLocalTime(&local)){gm_clock_log(L("Clock: GPS atomic time could not be set"),&local);return 0;}
  gm_clock_gps_synced=1;
  gm_clock_log(gm_clock_zone_log_msg(gm_clock_gps_bias,dst),&local);
  gm_clock_save();
  gm_clock_push_dash(&local);
  return first?1:0; /* toast once on initial atomic lock; stay silent on quiet maintenance ticks */
 }
 if(!gm_clock_dash_at||(U32)(now-gm_clock_dash_at)>=300000u)gm_clock_push_dash(&local);
 return 0;
}
static int gm_clock_phone_take(void){GM_PHONE_TIME p;GM_CLOCK_TIME t;U32 local,age;
 if(!gm_clock_phone){static U32 tried;H m;if(tried&&GetTickCount()-tried<5000u)return 0;tried=GetTickCount()|1u;
  m=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(GM_PHONE_TIME),L("AzeraIPhone.Time"));if(m)gm_clock_phone=(GM_PHONE_TIME*)MapViewOfFile(m,2,0,0,sizeof(GM_PHONE_TIME));if(!gm_clock_phone)return 0;}
 p=*gm_clock_phone;
 if(p.magic!=GM_TIME_MAGIC||p.size!=sizeof p||!p.sequence||p.sequence==gm_clock_phone_seq)return 0;
 gm_clock_phone_seq=p.sequence;age=GetTickCount()-p.tick;
 if(p.utc_high||p.utc_low<1700000000u||p.tz_seconds<-14*3600||p.tz_seconds>14*3600||age>600000u)return 0;
 local=p.utc_low+(U32)p.tz_seconds+age/1000u;gm_clock_from_epoch(local,&t);
 if(!gm_clock_valid(&t)||!SetLocalTime(&t)){gm_clock_log(L("Clock: phone time could not be set"),&t);return 0;}
 gm_clock_log(L("Clock: set from the iPhone"),&t);gm_clock_save();gm_clock_push_dash(&t);gm_clock_phone_last=GetTickCount();return 1;}
/* UI timer (20 ms); polls every 500 ms until initial GPS atomic lock, then every 2 s. */
static void gm_clock_keep_poll(void){static U32 next;U32 now=GetTickCount();
 if((int)(now-next)<0)return;next=now+(gm_clock_gps_synced?2000u:500u);
 if(gm_clock_gps_take()){gm_toast_show(GM_TOAST_TEXT,gm_clock_zone_toast_msg(gm_clock_gps_bias,gm_clock_gps_dst),0);}
 else if(!gm_clock_gps_synced&&gm_clock_phone_take()){gm_toast_show(GM_TOAST_TEXT,L("Clock set from your iPhone."),0);}
 if(!gm_clock_saved_at||now-gm_clock_saved_at>=300000u)gm_clock_save();}
