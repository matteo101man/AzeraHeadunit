/* CE TIME_ZONE_INFORMATION: LONGs are 32-bit, names UTF-16, total 172 bytes. */
typedef struct{unsigned short year,month,weekday,day,hour,minute,second,millisecond;} GM_ZONE_DATE;
typedef struct{int bias;W standard_name[32];GM_ZONE_DATE standard_date;int standard_bias;W daylight_name[32];GM_ZONE_DATE daylight_date;int daylight_bias;} GM_ZONE_INFO;
extern U32 GetTimeZoneInformation(GM_ZONE_INFO*);
extern int SetTimeZoneInformation(const GM_ZONE_INFO*);
static GM_ZONE_INFO gm_time_zone_current,gm_time_zone_edit;
static int gm_time_zone_selected=-1,gm_time_zone_dst,gm_time_zone_dirty,gm_time_zone_result;
static U32 gm_time_zone_status=0xffffffffu,gm_time_zone_error;
static const W*gm_time_zone_names[]={L("Eastern"),L("Central"),L("Mountain"),L("Pacific"),L("Alaska"),L("Hawaii"),L("UTC")};
static const W*gm_time_zone_standard[]={L("Eastern Standard Time"),L("Central Standard Time"),L("Mountain Standard Time"),L("Pacific Standard Time"),L("Alaskan Standard Time"),L("Hawaiian Standard Time"),L("UTC")};
static const W*gm_time_zone_daylight[]={L("Eastern Daylight Time"),L("Central Daylight Time"),L("Mountain Daylight Time"),L("Pacific Daylight Time"),L("Alaskan Daylight Time"),L("Hawaiian Standard Time"),L("UTC")};
static const int gm_time_zone_bias[]={300,360,420,480,540,600,0};
static void gm_time_zone_zero(GM_ZONE_INFO*t){U32 i;unsigned char*p=(unsigned char*)t;for(i=0;i<sizeof *t;i++)p[i]=0;}
static void gm_time_zone_name(W*out,const W*name){U32 i;for(i=0;i<31&&name[i];i++)out[i]=name[i];out[i]=0;}
static int gm_time_zone_equal(const GM_ZONE_INFO*a,const GM_ZONE_INFO*b){U32 i;const unsigned char*x=(const unsigned char*)a,*y=(const unsigned char*)b;for(i=0;i<sizeof *a;i++)if(x[i]!=y[i])return 0;return 1;}
static void gm_time_zone_open(void){gm_time_zone_zero(&gm_time_zone_current);gm_time_zone_status=GetTimeZoneInformation(&gm_time_zone_current);gm_time_zone_edit=gm_time_zone_current;gm_time_zone_selected=-1;gm_time_zone_dst=0;gm_time_zone_dirty=gm_time_zone_result=0;gm_time_zone_error=gm_time_zone_status>2?GetLastError():0;}
static void gm_time_zone_prepare(void){int z=gm_time_zone_selected;
 if(z<0||z>6)return;
 gm_time_zone_zero(&gm_time_zone_edit);gm_time_zone_edit.bias=gm_time_zone_bias[z];
 gm_time_zone_name(gm_time_zone_edit.standard_name,gm_time_zone_standard[z]);gm_time_zone_name(gm_time_zone_edit.daylight_name,gm_time_zone_daylight[z]);
 if(z<5&&gm_time_zone_dst){
  gm_time_zone_edit.daylight_date.month=3;gm_time_zone_edit.daylight_date.day=2;gm_time_zone_edit.daylight_date.hour=2;
  gm_time_zone_edit.standard_date.month=11;gm_time_zone_edit.standard_date.day=1;gm_time_zone_edit.standard_date.hour=2;
  gm_time_zone_edit.daylight_bias=-60;
 }
 gm_time_zone_dirty=1;gm_time_zone_result=0;gm_time_zone_error=0;
}
#define GM_TIME_ZONE_INCLUDED 1
static int gm_time_zone_user_set;
static void gm_clock_tz_changed(void);
static void gm_time_zone_save_pref(int bias,int dst){W p[280];char b[24];int n=0;U32 w=0;H f;
 if(!gm_boot_sibling(p,L("timezone.txt")))return;
 if(bias<0){b[n++]='-';bias=-bias;}
 if(bias>=100)b[n++]=(char)('0'+bias/100%10);
 if(bias>=10)b[n++]=(char)('0'+bias/10%10);
 b[n++]=(char)('0'+bias%10);b[n++]=' ';b[n++]=(char)(dst?'1':'0');b[n++]='\r';b[n++]='\n';
 f=CreateFileW(p,0x40000000u,0,0,2,0x80,0);if(f==(H)0xffffffffu)return;WriteFile(f,b,(U32)n,&w,0);CloseHandle(f);}
static void gm_time_zone_apply(void){GM_ZONE_INFO actual;U32 status;
 if(!gm_time_zone_dirty||gm_time_zone_selected<0)return;
 if(!SetTimeZoneInformation(&gm_time_zone_edit)){gm_time_zone_result=2;gm_time_zone_error=GetLastError();return;}
 gm_time_zone_zero(&actual);status=GetTimeZoneInformation(&actual);
 if(status>2||!gm_time_zone_equal(&actual,&gm_time_zone_edit)){gm_time_zone_result=2;gm_time_zone_error=status>2?GetLastError():13;return;}
 gm_time_zone_current=actual;gm_time_zone_status=status;gm_time_zone_dirty=0;gm_time_zone_result=1;gm_time_zone_error=0;
 gm_time_zone_user_set=1;gm_time_zone_save_pref(actual.bias,actual.daylight_bias==-60);gm_clock_tz_changed();
}
static W*gm_time_zone_signed(W*out,int value){U32 v=(U32)value,n=0;W tmp[10];if(value<0){*out++='-';v=0u-v;}do{tmp[n++]=(W)('0'+v%10);v/=10;}while(v);while(n)*out++=tmp[--n];*out=0;return out;}
static void gm_time_zone_button(H dc,const W*text,int x,int y,int width,int selected){gm_puffy_button(dc,x,y,width,46,1,selected);if(!gm_action_caption(dc,text,x,y,width,46,1))label(dc,text,x,y,width,46,20,rgb(29,61,99),0);}
static void gm_time_zone_draw(H dc){int i;W text[120],*out;
 if(gm_time_zone_status<=2){out=controller_copy(text,L("Configured base UTC bias: "));out=gm_time_zone_signed(out,gm_time_zone_current.bias);controller_copy(out,L(" min; seasonal bias may also apply."));}
 else controller_copy(text,L("Current time-zone information unavailable."));
 label(dc,text,30,74,730,26,17,rgb(29,61,99),0);
 label(dc,gm_time_zone_status>2?L("Select a zone to create a draft."):(!gm_time_zone_current.standard_date.month&&!gm_time_zone_current.daylight_date.month)?L("Current rules: fixed offset; no DST transitions."):gm_time_zone_status==2?L("Current rules: configured transitions; daylight mode active."):gm_time_zone_status==1?L("Current rules: configured transitions; standard mode active."):L("Current rules: configured transitions; current mode unknown."),30,102,730,25,17,rgb(29,61,99),0);
 for(i=0;i<7;i++)gm_time_zone_button(dc,gm_time_zone_names[i],30+(i%4)*190,134+(i/4)*56,175,gm_time_zone_selected==i);
 gm_time_zone_button(dc,gm_time_zone_selected<0?L("Select a zone before changing DST"):gm_time_zone_selected>=5?L("Fixed offset: DST is off"):gm_time_zone_dst?L("Automatic US DST: on"):L("Automatic US DST: off"),30,246,730,0);
 label(dc,L("US DST: second Sunday in March to first Sunday in November, 2 AM."),30,296,730,24,16,rgb(29,61,99),0);
 label(dc,L("Apply changes local-time translation. No date/time is set by this page."),30,320,730,24,16,rgb(29,61,99),0);
 gm_time_zone_button(dc,L("Apply"),30,350,350,0);gm_time_zone_button(dc,L("Cancel / reload"),410,350,350,0);
 if(gm_time_zone_result==2){out=controller_copy(text,L("Time-zone update failed or unverified. Error "));gm_time_zone_signed(out,(int)gm_time_zone_error);}
 else controller_copy(text,gm_time_zone_result==1?L("Time zone applied and read back."):gm_time_zone_dirty?L("Draft selected; Apply to replace current rules."):L("Current rules retained. Select a zone to make a change."));
 gm_status_label(dc,text,30,398,730,24,16,rgb(29,61,99),0);
}
static int gm_time_zone_tap(int x,int y){int col,row,z;
 if(x>=30&&x<775&&y>=134&&y<236){col=(x-30)/190;row=(y-134)/56;z=row*4+col;if((x-30)%190<175&&(y-134)%56<46&&z<7){gm_time_zone_selected=z;gm_time_zone_dst=z<5;gm_time_zone_prepare();return 1;}}
 if(x>=30&&x<760&&y>=246&&y<292){if(gm_time_zone_selected>=0&&gm_time_zone_selected<5){gm_time_zone_dst=!gm_time_zone_dst;gm_time_zone_prepare();}return 1;}
 if(y>=350&&y<396){if(x>=30&&x<380){gm_time_zone_apply();return 1;}if(x>=410&&x<760){gm_time_zone_open();return 1;}}
 return 0;
}
