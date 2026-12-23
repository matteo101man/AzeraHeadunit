/* UI-thread local-time editor. No system writes occur until explicit Apply. */
typedef struct {unsigned short year,month,weekday,day,hour,minute,second,millisecond;} GM_CLOCK_TIME;
extern void GetLocalTime(GM_CLOCK_TIME*);
extern int SetLocalTime(const GM_CLOCK_TIME*);
static GM_CLOCK_TIME gm_clock_edit;
static void gm_clock_save(void);   /* clock-keep.c */
static int gm_clock_dirty,gm_clock_result,gm_clock_unavailable;
static U32 gm_clock_error;
static int gm_clock_leap(int y){return !(y%4)&&((y%100)||!(y%400));}
static int gm_clock_days(int y,int m){static const int days[]={31,28,31,30,31,30,31,31,30,31,30,31};return days[m-1]+(m==2&&gm_clock_leap(y));}
static int gm_clock_valid(const GM_CLOCK_TIME*t){return t->year>=2000&&t->year<=2099&&t->month>=1&&t->month<=12&&t->day>=1&&t->day<=gm_clock_days(t->year,t->month)&&t->hour<24&&t->minute<60&&t->second<60&&t->millisecond<1000;}
static U32 gm_clock_day_number(const GM_CLOCK_TIME*t){int m,y=t->year-1;U32 n=365u*y+y/4-y/100+y/400+t->day-1;for(m=1;m<t->month;m++)n+=gm_clock_days(t->year,m);return n;}
static int gm_clock_matches(const GM_CLOCK_TIME*a,const GM_CLOCK_TIME*b){int d,delta;if(!gm_clock_valid(a)||!gm_clock_valid(b))return 0;d=(int)gm_clock_day_number(b)-(int)gm_clock_day_number(a);if(d<0||d>1)return 0;delta=d*86400+((int)b->hour-(int)a->hour)*3600+((int)b->minute-(int)a->minute)*60+(int)b->second-(int)a->second;return delta>=0&&delta<=2;}
static void gm_clock_load(void){GM_CLOCK_TIME actual;GetLocalTime(&actual);
 if(gm_clock_valid(&actual)){gm_clock_edit=actual;gm_clock_dirty=0;gm_clock_unavailable=0;}
 else{GM_CLOCK_TIME draft={2000,1,0,1,0,0,0,0};gm_clock_edit=draft;gm_clock_dirty=1;gm_clock_unavailable=1;gm_clock_result=0;gm_clock_error=0;}
}
static void gm_clock_open(void){gm_clock_result=0;gm_clock_error=0;gm_clock_load();}
static void gm_clock_change(int field,int step){
 if(!gm_clock_valid(&gm_clock_edit)){gm_clock_result=2;gm_clock_error=87;return;}
 if(field==0){int v=gm_clock_edit.year+step;if(v<2000||v>2099)return;gm_clock_edit.year=(unsigned short)v;}
 if(field==1)gm_clock_edit.month=(unsigned short)((gm_clock_edit.month-1+step+12)%12+1);
 if(field<=1&&gm_clock_edit.day>gm_clock_days(gm_clock_edit.year,gm_clock_edit.month))gm_clock_edit.day=(unsigned short)gm_clock_days(gm_clock_edit.year,gm_clock_edit.month);
 if(field==2){int max=gm_clock_days(gm_clock_edit.year,gm_clock_edit.month);gm_clock_edit.day=(unsigned short)((gm_clock_edit.day-1+step+max)%max+1);}
 if(field==3)gm_clock_edit.hour=(unsigned short)((gm_clock_edit.hour+step+24)%24);
 if(field==4)gm_clock_edit.minute=(unsigned short)((gm_clock_edit.minute+step+60)%60);
 gm_clock_dirty=1;gm_clock_result=0;gm_clock_error=0;
}
static void gm_clock_apply(void){GM_CLOCK_TIME wanted,actual;
 if(!gm_clock_dirty)return;
 wanted=gm_clock_edit;wanted.second=0;wanted.millisecond=0;
 if(!gm_clock_valid(&wanted)){gm_clock_result=2;gm_clock_error=87;return;}
 if(!SetLocalTime(&wanted)){gm_clock_result=2;gm_clock_error=GetLastError();return;}
 GetLocalTime(&actual);
 if(!gm_clock_matches(&wanted,&actual)){gm_clock_result=2;gm_clock_error=13;return;}
 gm_clock_edit=actual;gm_clock_dirty=0;gm_clock_unavailable=0;gm_clock_result=1;gm_clock_error=0;gm_clock_save();
}
static void gm_clock_button(H dc,const W*text,int x,int y,int width){gm_puffy_button(dc,x,y,width,48,1,0);gm_action_caption(dc,text,x,y,width,48,1);}
static void gm_clock_draw(H dc){static const W*names[]={L("Year"),L("Month"),L("Day"),L("Hour"),L("Minute")};int i,v;W number[16],status[100],hour_name[16],*out;
 if(!gm_clock_dirty)gm_clock_load();
 out=controller_copy(hour_name,L("Hour "));controller_copy(out,gm_clock_period(gm_clock_edit.hour));
 for(i=0;i<5;i++){int x=30+i*150;label(dc,i==3?hour_name:names[i],x,74,140,30,20,rgb(29,61,99),0);
  v=i==0?gm_clock_edit.year:i==1?gm_clock_edit.month:i==2?gm_clock_edit.day:i==3?gm_clock_display_hour(gm_clock_edit.hour):gm_clock_edit.minute;
  controller_number(number,v);label(dc,number,x,108,140,34,26,rgb(29,61,99),0);
  gm_clock_button(dc,L("-"),x,150,140);gm_clock_button(dc,L("+"),x,212,140);
 }
 label(dc,gm_clock_format24?L("24-hour local time. Apply sets seconds to zero."):L("12-hour local time. Hour +/- crosses AM/PM. Apply resets seconds."),30,274,730,30,18,rgb(29,61,99),0);
 gm_clock_button(dc,L("Apply"),30,312,350);gm_clock_button(dc,L("Cancel / reload"),410,312,350);
 if(gm_clock_result==2){out=controller_copy(status,L("Clock update failed or could not be verified. Error "));controller_number(out,gm_clock_error);}
 else controller_copy(status,gm_clock_unavailable?L("Clock unavailable. Choose date/time and Apply."):gm_clock_result==1?L("Local time updated and read back."):gm_clock_dirty?L("Unsaved changes. Apply to set local time."):L("Current local time. Time zone is unchanged."));
 gm_status_label(dc,status,30,365,730,26,16,rgb(29,61,99),0);
}
static int gm_clock_tap(int x,int y){int field=(x-30)/150;
 if(x>=30&&x<770&&field<5&&(x-30)%150<140){if(y>=150&&y<198){gm_clock_change(field,-1);return 1;}if(y>=212&&y<260){gm_clock_change(field,1);return 1;}}
 if(y>=312&&y<360){if(x>=30&&x<380){gm_clock_apply();return 1;}if(x>=410&&x<760){gm_clock_open();return 1;}}
 return 0;
}
