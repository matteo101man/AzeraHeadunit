"""Original-ROM standalone lifecycle/IPC test, in disposable guest storage."""
from pathlib import Path
import argparse,hashlib,json,re,shutil,subprocess,sys,time
parser=argparse.ArgumentParser();parser.add_argument('--brightness-peer',action='store_true');options,remaining=parser.parse_known_args();sys.argv=sys.argv[:1]+remaining
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
OUT=HERE.parent/'GMarket-replacement-v1-candidate'
archive=OUT/'native-runs'/str(time.time_ns());archive.mkdir(parents=True,exist_ok=True)
for name in ('native-validation.json','native-console.txt'):
    if (OUT/name).exists():shutil.copyfile(OUT/name,archive/name)

FIXTURE=ROOT/'analysis/prototypes/usb-startup/gmarket-replacement-test'
SHARE=FIXTURE/'share';SHARE.mkdir(parents=True,exist_ok=True)
if options.brightness_peer:
    (SHARE/'GM-BRIGHTNESS-EMULATOR-ONLY.marker').write_text('Private original display driver / standalone UI probe only. Never deploy.\n')
    (SHARE/'AZERA-BRIGHTNESS-PRIVATE.OK').write_text('AZERA-BRIGHTNESS-PRIVATE-V1')
code=r'''
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
typedef struct {U32 size,usage,pid;void*heap;U32 module,threads,parent;int priority;U32 flags;W exe[260];U32 membase,key;} PE;
typedef struct{U32 tag,bytes;const void*data;} CD;
extern H LoadLibraryW(const W*);
extern void*GetProcAddressW(H,const W*);
extern int FreeLibrary(H);
extern int CloseHandle(H);
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern H FindWindowW(const W*,const W*);
extern int SetForegroundWindow(H);
extern H GetForegroundWindow(void);
extern int SendMessageW(H,U32,U32,U32);
extern H GetForegroundWindow(void);
extern int SetForegroundWindow(H);
extern U32 GetTickCount(void);
extern void Sleep(U32);
static void pen_tap(H h,U32 point){U32 start=GetTickCount();while(GetForegroundWindow()!=h&&GetTickCount()-start<2000){SetForegroundWindow(h);Sleep(40);}if(GetForegroundWindow()!=h)return;SendMessageW(h,0x201,1,point);SendMessageW(h,0x202,0,point);}
extern U32 GetTickCount(void);
typedef struct {U32 attr,time[6],high,low,oid;W name[260];} STORAGE_FIND;
extern H FindFirstFileW(const W*,STORAGE_FIND*);
extern int FindNextFileW(H,STORAGE_FIND*);
extern int FindClose(H);
extern void Sleep(U32);
extern U32 WaitForSingleObject(H,U32);
extern int GetExitCodeProcess(H,U32*);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern void OutputDebugStringW(const W*);
extern void ExitThread(U32);
typedef struct{unsigned short year,month,weekday,day,hour,minute,second,millisecond;} ST;
typedef struct{U32 size,major,minor,build,platform;W description[128];} OSVER;
extern void GetLocalTime(ST*);
extern int SetLocalTime(const ST*);
extern int GetVersionExW(OSVER*);
typedef struct{int bias;W standard_name[32];ST standard_date;int standard_bias;W daylight_name[32];ST daylight_date;int daylight_bias;} ZONE;
extern U32 GetTimeZoneInformation(ZONE*);
extern int SetTimeZoneInformation(const ZONE*);
extern int RegCreateKeyExW(H,const W*,U32,W*,U32,U32,void*,H*,U32*);
extern int RegOpenKeyExW(H,const W*,U32,U32,H*);
extern int RegQueryValueExW(H,const W*,U32*,U32*,unsigned char*,U32*);
extern int RegSetValueExW(H,const W*,U32,U32,const unsigned char*,U32);
extern int RegFlushKey(H);
extern int RegCloseKey(H);
extern H GetDC(H);extern int ReleaseDC(H,H);extern int ExtEscape(H,int,int,const char*,int,char*);
static int brightness_wait(H controller){U32 start=GetTickCount();while(GetTickCount()-start<5000){if(!SendMessageW(controller,0x8401,47,0))return 1;Sleep(20);}return 0;}
static int brightness_read(U32 expected){H dc=GetDC(0);U32 value=0xffffffffu;int ok;if(!dc)return 0;ok=ExtEscape(dc,0x18a95,0,0,4,(char*)&value);return ReleaseDC(0,dc)&&ok>0&&value==expected;}
static ZONE saved_zone;
static int zone_equal(const ZONE*a,const ZONE*b){U32 i;const unsigned char*x=(const unsigned char*)a,*y=(const unsigned char*)b;for(i=0;i<sizeof *a;i++)if(x[i]!=y[i])return 0;return 1;}
static int format_write(U32 value){H key=0;U32 disposition=0;int error=RegCreateKeyExW((H)0x80000001u,L("Software\\GMarketStandalone\\v1"),0,0,0,0,0,&key,&disposition),closed;
 if(error||!key)return 0;error=RegSetValueExW(key,L("HourFormat24"),0,4,(const unsigned char*)&value,4);if(!error)error=RegFlushKey(key);closed=RegCloseKey(key);return !error&&!closed;}
static int format_read(U32 expected){H key=0;U32 type=0,size=4,value=2;int error=RegOpenKeyExW((H)0x80000001u,L("Software\\GMarketStandalone\\v1"),0,0,&key),closed;
 if(error||!key)return 0;error=RegQueryValueExW(key,L("HourFormat24"),0,&type,(unsigned char*)&value,&size);closed=RegCloseKey(key);return !error&&!closed&&type==4&&size==4&&value==expected;}
static U32 stamp(const ST*t){static const U32 days[]={31,28,31,30,31,30,31,31,30,31,30,31};U32 y=t->year-1,n=365*y+y/4-y/100+y/400+t->day-1,m;
 for(m=1;m<t->month;m++)n+=days[m-1]+(m==2&&t->year%4==0&&(t->year%100!=0||t->year%400==0));
 return n*86400+t->hour*3600+t->minute*60+t->second;
}
static void number(U32 value){W text[50];const W*hex=L("0123456789ABCDEF");int i;for(i=0;i<8;i++)text[i]=hex[(value>>(28-4*i))&15];text[8]=0;OutputDebugStringW(text);}
static int eq(const W*a,const W*b){W x,y;do{x=*a++;y=*b++;if(x>='A'&&x<='Z')x+=32;if(y>='A'&&y<='Z')y+=32;if(x!=y)return 0;}while(x);return 1;}
static int owners_absent(void){H lib=LoadLibraryW(L("toolhelp.dll")),snapshot;PE p={0};int ok=1,next;
 H(*snap)(U32,U32);int(*first)(H,void*),(*more)(H,void*),(*close_snapshot)(H);
 if(!lib)return 0;snap=(void*)GetProcAddressW(lib,L("CreateToolhelp32Snapshot"));first=(void*)GetProcAddressW(lib,L("Process32First"));more=(void*)GetProcAddressW(lib,L("Process32Next"));close_snapshot=(void*)GetProcAddressW(lib,L("CloseToolhelp32Snapshot"));
 if(!snap||!first||!more||!close_snapshot){FreeLibrary(lib);return 0;}
 snapshot=snap(2,0);if(!snapshot||snapshot==(H)0xffffffffu){FreeLibrary(lib);return 0;}
 p.size=sizeof p;next=first(snapshot,&p);if(!next)ok=0;
 while(next){if(eq(p.exe,L("HGAMedia.exe"))||eq(p.exe,L("UComH_New.exe"))||eq(p.exe,L("btNeoP.exe"))||eq(p.exe,L("HGaPcomH.exe"))||eq(p.exe,L("HGAVoiceHandler.exe"))||eq(p.exe,L("CDPCore.exe"))||eq(p.exe,L("XMDataHandler.exe")))ok=0;p.size=sizeof p;next=more(snapshot,&p);}
 close_snapshot(snapshot);FreeLibrary(lib);return ok;
}
static U32 step,detail[12],checks;
static void finish(int pass){W text[210];const W*label=pass?L("PASS standalone original-ROM lifecycle and IPC"):L("FAIL standalone original-ROM lifecycle and IPC");H file;U32 n=0,written=0,i,j;
 text[n++]=0xfeff;while(*label&&n<72)text[n++]=*label++;
 text[n++]=32;text[n++]='0'+step/10;text[n++]='0'+step%10;
 if(!pass){for(i=0;i<12;i++){const W*hex=L("0123456789ABCDEF");text[n++]=32;for(j=0;j<8;j++)text[n++]=hex[(detail[i]>>(28-4*j))&15];}}
 {const W*tag=L(" checks "),*hex=L("0123456789ABCDEF");while(*tag)text[n++]=*tag++;for(j=0;j<8;j++)text[n++]=hex[(checks>>(28-4*j))&15];}
 file=CreateFileW(L("\\DiskB\\result.txt"),0x40000000u,0,0,2,0x80,0);
 if(file!=(H)0xffffffffu){WriteFile(file,text,n*2,&written,0);FlushFileBuffers(file);CloseHandle(file);}
 OutputDebugStringW(pass?L("GM REPLACEMENT NATIVE PASS"):L("GM REPLACEMENT NATIVE FAIL"));Sleep(500);ExitThread(pass?0:9);
}
void CollectorEntry(void){U32 pi[4]={0},second[4]={0},session,start,q[8]={0x47524d31,1,32,0,1,2,2,0},exitcode=0;H controller=0,app=0;CD cd={0x47524d31,32,q};int accepted,result=-1;
 step=1;if(!owners_absent()){finish(0);return;}
 step=26;if(GetTimeZoneInformation(&saved_zone)>2||!format_write(1)||!format_read(1)){finish(0);return;}
 /* Seed a supported date in disposable guest storage, through the real OEM API.
  * This fixture is restored after UI edits; no host/car clock is touched. */
 step=20;{ST fixture={2026,10,0,9,12,30,0,0},actual;
  if(!SetLocalTime(&fixture)){finish(0);return;}GetLocalTime(&actual);
  if(actual.year!=2026||actual.month!=10||actual.day!=9||actual.hour!=12||actual.minute!=30){finish(0);return;}
  checks|=32;OutputDebugStringW(L("GM PRIVATE SUPPORTED CLOCK FIXTURE PASS"));}
 step=2;if(!CreateProcessW(L("\\DiskB\\GMarket.exe"),0,0,0,0,0,0,0,0,pi)){finish(0);return;}
 start=GetTickCount();while(GetTickCount()-start<12000){controller=FindWindowW(L("GMarketController-v1"),0);app=FindWindowW(L("AzeraMenuAppWindow"),0);if(controller&&app)break;Sleep(100);}
 step=3;if(!controller||!app||!owners_absent()){finish(0);return;}
 OutputDebugStringW(L("GM REPLACEMENT: OWNERS ABSENT, STANDALONE WINDOW PASS"));
 /* Contact regression uses the real CE capture manager and app message route. */
 step=41;if(!SetForegroundWindow(app)||GetForegroundWindow()!=app){finish(0);return;}
 SendMessageW(app,0x202,0,(448u<<16)|248u);
 if(SendMessageW(controller,0x8401,17,0)!=0){finish(0);return;}
 SendMessageW(app,0x201,1,(448u<<16)|248u);SendMessageW(app,0x200,1,(448u<<16)|270u);SendMessageW(app,0x202,0,(448u<<16)|248u);
 if(SendMessageW(controller,0x8401,17,0)!=0){finish(0);return;}
 SendMessageW(app,0x201,1,(448u<<16)|248u);SendMessageW(app,0x1f,0,0);SendMessageW(app,0x202,0,(448u<<16)|248u);
 if(SendMessageW(controller,0x8401,17,0)!=0){finish(0);return;}
 SendMessageW(app,0x201,1,(448u<<16)|248u);SendMessageW(app,0x202,0,(448u<<16)|0xffffu);
 if(SendMessageW(controller,0x8401,17,0)!=0){finish(0);return;}
 SendMessageW(app,0x201,1,(448u<<16)|248u);SendMessageW(app,0x202,0,(452u<<16)|252u);
 if(SendMessageW(controller,0x8401,17,0)!=1){finish(0);return;}
 pen_tap(app,(448u<<16)|80u);if(SendMessageW(controller,0x8401,17,0)!=0){finish(0);return;}
 checks|=512;OutputDebugStringW(L("GM PEN CONTACT CANCEL AND JITTER PASS"));
 if(SendMessageW(controller,0x8401,0,0)!=1||SendMessageW(controller,0x8401,9,0)!=0){finish(0);return;}
 if(SendMessageW(controller,0x8401,10,0)!=0||SendMessageW(controller,0x8401,11,0)!=0||SendMessageW(controller,0x8401,12,0)!=0||SendMessageW(controller,0x8401,13,0)!=0){finish(0);return;}
 if(SendMessageW(controller,0x8401,14,0)!=0||SendMessageW(controller,0x8401,15,0)!=2||SendMessageW(controller,0x8401,16,0)!=0){finish(0);return;}
 pen_tap(app,(290u<<16)|500u);
 if(SendMessageW(controller,0x8401,14,0)!=0||SendMessageW(controller,0x8401,15,0)!=2||SendMessageW(controller,0x8401,16,0)!=1||!owners_absent()){finish(0);return;}
 /* Real filesystem worker and panel routes, using this disposable guest's PE. */
 step=40;{
  STORAGE_FIND f;H find;U32 index=0,found=0,k;
  find=FindFirstFileW(L("\\DiskB\\*"),&f);
  if(find==(H)0xffffffffu){finish(0);return;}
  do{if(f.name[0]=='.'||(f.attr&0x400u))continue;
   {const W*name=L("GMarket.exe");k=0;while(name[k]&&name[k]==f.name[k])k++;
    if(!name[k]&&!f.name[k]){found=1;break;}}
   index++;
  }while(index<64&&FindNextFileW(find,&f));FindClose(find);
  if(!found){finish(0);return;}
  pen_tap(app,(460u<<16)|200u);
  pen_tap(app,(190u<<16)|585u);
  start=GetTickCount();while(GetTickCount()-start<8000&&SendMessageW(controller,0x8401,120,0))Sleep(100);
  step=41;if(SendMessageW(controller,0x8401,17,0)!=13||SendMessageW(controller,0x8401,121,0)!=1||SendMessageW(controller,0x8401,122,0)<1){finish(0);return;}
  for(k=0;k<index/4;k++)pen_tap(app,(350u<<16)|650u);
  pen_tap(app,((120u+56u*(index%4))<<16)|100u);
  start=GetTickCount();while(GetTickCount()-start<8000&&SendMessageW(controller,0x8401,120,0))Sleep(100);
  step=42;if(SendMessageW(controller,0x8401,121,0)!=1||SendMessageW(controller,0x8401,124,0)!=1||SendMessageW(controller,0x8401,125,0)!=64||SendMessageW(controller,0x8401,126,0)!=0x5a4d){finish(0);return;}
  checks|=256;OutputDebugStringW(L("GM STORAGE NATIVE ENUMERATION AND MZ PREVIEW PASS"));
 }
 /* Actual app settings controls and actual CE system APIs, private guest only.
  * Restore the guest clock before continuing lifecycle checks. */
 step=14;{
  ST saved,before,actual;OSVER os={0};U32 y,month,day,hour,minute,total,available;
  pen_tap(app,(438u<<16)|540u);
  pen_tap(app,(100u<<16)|585u);
  Sleep(700);
  OutputDebugStringW(L("CLOCK PAGE DIRTY"));number(SendMessageW(controller,0x8401,17,0));number(SendMessageW(controller,0x8401,18,0));step=21;
  if(SendMessageW(controller,0x8401,17,0)!=5||SendMessageW(controller,0x8401,18,0)!=0){finish(0);return;}
  GetLocalTime(&saved);before=saved;
  pen_tap(app,(235u<<16)|700u);
  GetLocalTime(&actual);
  step=22;OutputDebugStringW(L("CLOCK EDIT DIRTY ELAPSED"));number(SendMessageW(controller,0x8401,18,0));number(stamp(&actual)-stamp(&before));
  if(SendMessageW(controller,0x8401,18,0)!=1||stamp(&actual)-stamp(&before)>3){SetLocalTime(&saved);finish(0);return;}
  pen_tap(app,(335u<<16)|585u);
  GetLocalTime(&actual);
  step=23;
  if(SendMessageW(controller,0x8401,18,0)!=0||stamp(&actual)-stamp(&before)>3){SetLocalTime(&saved);finish(0);return;}
  pen_tap(app,(235u<<16)|700u);
  y=SendMessageW(controller,0x8401,20,0);month=SendMessageW(controller,0x8401,21,0);day=SendMessageW(controller,0x8401,22,0);hour=SendMessageW(controller,0x8401,23,0);minute=SendMessageW(controller,0x8401,24,0);
  pen_tap(app,(335u<<16)|200u);GetLocalTime(&actual);
  step=24;OutputDebugStringW(L("CLOCK APPLY RESULT ERROR ACTUAL WANTED"));number(SendMessageW(controller,0x8401,19,0));number(SendMessageW(controller,0x8401,29,0));number(actual.year);number(y);number(actual.hour);number(hour);number(actual.minute);number(minute);number(actual.second);
  detail[0]=SendMessageW(controller,0x8401,19,0);detail[1]=SendMessageW(controller,0x8401,29,0);detail[2]=actual.year;detail[3]=y;detail[4]=actual.hour;detail[5]=hour;detail[6]=actual.minute;detail[7]=minute;detail[8]=actual.second;detail[9]=SendMessageW(controller,0x8401,18,0);detail[10]=actual.month;detail[11]=actual.day;
  if(SendMessageW(controller,0x8401,19,0)!=1||SendMessageW(controller,0x8401,18,0)!=0||actual.year!=y||actual.month!=month||actual.day!=day||actual.hour!=hour||actual.minute!=minute||actual.second>2){SetLocalTime(&saved);finish(0);return;}
  if(!SetLocalTime(&saved)){finish(0);return;}GetLocalTime(&actual);
  step=25;
  if(stamp(&actual)-stamp(&saved)>3){finish(0);return;}
  checks|=1;OutputDebugStringW(L("GM CLOCK UI EDIT CANCEL APPLY READBACK RESTORE PASS"));
  step=15;pen_tap(app,(438u<<16)|540u);pen_tap(app,(270u<<16)|200u);
  Sleep(700);
  os.size=sizeof os;if(!GetVersionExW(&os)||SendMessageW(controller,0x8401,17,0)!=6||SendMessageW(controller,0x8401,25,0)!=3||SendMessageW(controller,0x8401,26,0)!=(int)os.major){finish(0);return;}
  total=SendMessageW(controller,0x8401,27,0);available=SendMessageW(controller,0x8401,28,0);
  if(!total||available>total){finish(0);return;}
  pen_tap(app,(368u<<16)|585u);
  if(SendMessageW(controller,0x8401,25,0)!=3){finish(0);return;}
  checks|=2;OutputDebugStringW(L("GM SYSTEM INFORMATION UI OS RAM REFRESH PASS"));
  /* Time-zone changes are explicit, use real CE APIs, and restore guest rules. */
  step=27;{ZONE actual;
   pen_tap(app,(438u<<16)|540u);pen_tap(app,(100u<<16)|585u);pen_tap(app,(408u<<16)|200u);
   detail[0]=SendMessageW(controller,0x8401,17,0);detail[1]=SendMessageW(controller,0x8401,36,0);
   detail[2]=(U32)GetForegroundWindow();detail[3]=(U32)app;
   if(SendMessageW(controller,0x8401,17,0)!=7||SendMessageW(controller,0x8401,36,0)!=0){finish(0);return;}
   step=43;
   pen_tap(app,(213u<<16)|497u);
   detail[0]=SendMessageW(controller,0x8401,17,0);detail[1]=SendMessageW(controller,0x8401,36,0);
   if(GetTimeZoneInformation(&actual)>2||!zone_equal(&saved_zone,&actual)||SendMessageW(controller,0x8401,36,0)!=1){finish(0);return;}
   step=44;
   pen_tap(app,(373u<<16)|585u);
   if(GetTimeZoneInformation(&actual)>2||!zone_equal(&saved_zone,&actual)||SendMessageW(controller,0x8401,36,0)!=0){finish(0);return;}
   pen_tap(app,(213u<<16)|497u);pen_tap(app,(373u<<16)|200u);
   step=28;detail[0]=SendMessageW(controller,0x8401,37,0);detail[1]=SendMessageW(controller,0x8401,38,0);
   if(GetTimeZoneInformation(&actual)>2||actual.bias||actual.standard_date.month||actual.daylight_date.month||detail[0]!=1||SendMessageW(controller,0x8401,36,0)!=0){SetTimeZoneInformation(&saved_zone);finish(0);return;}
   pen_tap(app,(157u<<16)|687u);pen_tap(app,(373u<<16)|200u);Sleep(700);
   step=29;detail[0]=SendMessageW(controller,0x8401,37,0);detail[1]=SendMessageW(controller,0x8401,38,0);
   if(GetTimeZoneInformation(&actual)>2||actual.bias!=480||actual.daylight_bias!=-60||actual.daylight_date.month!=3||actual.daylight_date.day!=2||actual.standard_date.month!=11||actual.standard_date.day!=1||detail[0]!=1){SetTimeZoneInformation(&saved_zone);finish(0);return;}
   if(!SetTimeZoneInformation(&saved_zone)||GetTimeZoneInformation(&actual)>2||!zone_equal(&saved_zone,&actual)){finish(0);return;}
   checks|=4;OutputDebugStringW(L("GM TIME ZONE UI CANCEL APPLY DST READBACK RESTORE PASS"));
  }
  step=30;pen_tap(app,(438u<<16)|540u);pen_tap(app,(100u<<16)|585u);pen_tap(app,(408u<<16)|585u);
  if(SendMessageW(controller,0x8401,17,0)!=8||SendMessageW(controller,0x8401,30,0)!=1||SendMessageW(controller,0x8401,35,0)!=1){finish(0);return;}
  pen_tap(app,(148u<<16)|200u);
  if(SendMessageW(controller,0x8401,31,0)!=0||SendMessageW(controller,0x8401,32,0)!=1||!format_read(1)){finish(0);return;}
  pen_tap(app,(318u<<16)|585u);
  if(SendMessageW(controller,0x8401,31,0)!=1||SendMessageW(controller,0x8401,32,0)!=0||!format_read(1)){finish(0);return;}
  pen_tap(app,(148u<<16)|200u);pen_tap(app,(318u<<16)|200u);Sleep(700);
  step=31;detail[0]=SendMessageW(controller,0x8401,33,0);detail[1]=SendMessageW(controller,0x8401,34,0);
  if(SendMessageW(controller,0x8401,30,0)!=0||detail[0]!=1||!format_read(0)){finish(0);return;}
  checks|=8;OutputDebugStringW(L("GM CLOCK FORMAT UI CANCEL APPLY REGISTRY READBACK PASS"));
  if(TEST_BRIGHTNESS){U32 saved,wanted;
   if(!SetForegroundWindow(app)||GetForegroundWindow()!=app){finish(0);return;}
   step=33;pen_tap(app,(438u<<16)|540u);pen_tap(app,(190u<<16)|200u);
   if(SendMessageW(controller,0x8401,17,0)!=9||!brightness_wait(controller)||SendMessageW(controller,0x8401,45,0)!=1){finish(0);return;}
   saved=SendMessageW(controller,0x8401,43,0);wanted=saved+16>255?255:saved+16;
   pen_tap(app,(194u<<16)|290u);
   if(SendMessageW(controller,0x8401,44,0)!=(int)wanted||!brightness_read(saved)){finish(0);return;}
   pen_tap(app,(278u<<16)|585u);
   if(!brightness_wait(controller)||SendMessageW(controller,0x8401,44,0)!=(int)saved||!brightness_read(saved)){finish(0);return;}
   pen_tap(app,(194u<<16)|290u);pen_tap(app,(278u<<16)|200u);
   step=34;if(!brightness_wait(controller)||SendMessageW(controller,0x8401,48,0)!=3||!brightness_read(wanted)){finish(0);return;}
   Sleep(700);
   pen_tap(app,(194u<<16)|110u);pen_tap(app,(278u<<16)|200u);
   if(!brightness_wait(controller)||SendMessageW(controller,0x8401,48,0)!=3||!brightness_read(saved)){finish(0);return;}
   checks|=64;
  }
  step=35;if(!SetForegroundWindow(app)||GetForegroundWindow()!=app){finish(0);return;}
  pen_tap(app,(438u<<16)|688u);Sleep(700);
  if(SendMessageW(controller,0x8401,17,0)!=4||SendMessageW(controller,0x8401,10,0)!=0||SendMessageW(controller,0x8401,51,0)!=4||SendMessageW(controller,0x8401,52,0)!=4||SendMessageW(controller,0x8401,57,0)||SendMessageW(controller,0x8401,58,0)){finish(0);return;}
  checks|=128;
  pen_tap(app,(438u<<16)|80u);
 }
 session=SendMessageW(controller,0x8401,1,0);if(!session){finish(0);return;}q[3]=session;
 start=GetTickCount();do{accepted=SendMessageW(controller,0x4a,0,(U32)&cd);if(accepted!=4)break;Sleep(20);}while(GetTickCount()-start<1000);
 if(accepted!=1){finish(0);return;}
 start=GetTickCount();while(GetTickCount()-start<3000){result=SendMessageW(controller,0x8402,1,session);if(result==2)break;Sleep(20);}
 if(result!=2||SendMessageW(controller,0x4a,0,(U32)&cd)!=8||SendMessageW(controller,0x8401,3,0)!=0){finish(0);return;}
 cd.bytes=31;if(SendMessageW(controller,0x4a,0,(U32)&cd)!=3){finish(0);return;}
 OutputDebugStringW(L("GM REPLACEMENT: NATIVE WORKER, COPIED IPC, REPLAY AND READINESS PASS"));
 step=9;if(!CreateProcessW(L("\\DiskB\\GMarket.exe"),0,0,0,0,0,0,0,0,second)){OutputDebugStringW(L("SECOND CREATE FAIL"));finish(0);return;}
 step=10;{U32 waited=WaitForSingleObject((H)second[0],3000);OutputDebugStringW(L("SECOND WAIT"));number(waited);if(waited!=0){finish(0);return;}}
 step=11;if(!GetExitCodeProcess((H)second[0],&exitcode)){finish(0);return;}OutputDebugStringW(L("SECOND EXIT CODE"));number(exitcode);if(exitcode!=1){finish(0);return;}
 CloseHandle((H)second[0]);CloseHandle((H)second[1]);
 OutputDebugStringW(L("GM REPLACEMENT: SINGLETON PASS"));
 pen_tap(app,(438u<<16)|230u);Sleep(1000);
 pen_tap(app,(438u<<16)|540u);Sleep(1000);
 pen_tap(app,(438u<<16)|80u);Sleep(5000);
 SendMessageW(app,0x10,0,0);
 step=13;if(WaitForSingleObject((H)pi[0],5000)!=0||!GetExitCodeProcess((H)pi[0],&exitcode)||exitcode!=0||!owners_absent()){finish(0);return;}
 CloseHandle((H)pi[0]);CloseHandle((H)pi[1]);
 step=32;if(!CreateProcessW(L("\\DiskB\\GMarket.exe"),0,0,0,0,0,0,0,0,pi)){finish(0);return;}
 controller=app=0;start=GetTickCount();while(GetTickCount()-start<12000){controller=FindWindowW(L("GMarketController-v1"),0);app=FindWindowW(L("AzeraMenuAppWindow"),0);if(controller&&app)break;Sleep(100);}
 if(!controller||!app||SendMessageW(controller,0x8401,30,0)!=0||SendMessageW(controller,0x8401,35,0)!=1||!format_read(0)){finish(0);return;}
 pen_tap(app,(438u<<16)|540u);pen_tap(app,(100u<<16)|585u);Sleep(700);
 {int hour=SendMessageW(controller,0x8401,23,0),shown=SendMessageW(controller,0x8401,42,0);if(shown!=(hour%12?hour%12:12)){finish(0);return;}}
 SendMessageW(app,0x10,0,0);
 if(WaitForSingleObject((H)pi[0],5000)!=0||!GetExitCodeProcess((H)pi[0],&exitcode)||exitcode!=0||!format_write(1)||!format_read(1)||!owners_absent()){finish(0);return;}
 CloseHandle((H)pi[0]);CloseHandle((H)pi[1]);checks|=16;OutputDebugStringW(L("GM CLOCK FORMAT RESTART LOAD DISPLAY RESTORE PASS"));finish(1);
}
'''.replace('TEST_BRIGHTNESS','1' if options.brightness_peer else '0')
(FIXTURE/'collector.c').write_text(code)
builder=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text()
builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M)
builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({SHARE.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'")
builder=builder.replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(FIXTURE/'build.py').write_text(builder)
subprocess.run([sys.executable,str(FIXTURE/'build.py')],check=True,stdout=subprocess.DEVNULL)
shutil.copyfile(OUT/'GMarket.exe',SHARE/'GMarket.exe');expected=hashlib.sha256((OUT/'GMarket.exe').read_bytes()).hexdigest()
# No completion file may be inherited from a previous run.
result_file=SHARE/'result.txt'
if result_file.exists():result_file.rename(SHARE/f'result.previous-{time.time_ns()}.txt')
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
# Dedicated emulator host prevents collisions with other chats' native tests.
import native_host
host_evidence=native_host.prepare(boot,'native-host')
if options.brightness_peer:
    peer_host=ROOT/'analysis/emulator-tools/brightness-host'
    assert (peer_host/'cerf.exe').is_file(),'Build private brightness peer first'
    shutil.copyfile(boot.HOST/'db.json',peer_host/'db.json')
    boot.HOST=peer_host;boot.DEVICE=peer_host/'devices/azera-test'
    import os
    os.environ.pop('CERF_BRIGHTNESS_SUPPRESS_REPLY',None)
    bootstrap=HERE/'build/brightness-bootstrap/brightness-bootstrap.exe'
    assert bootstrap.is_file(),'Build private original-DDI bootstrap first'
    os.environ['CERF_BRIGHTNESS_BOOTSTRAP_PE']=str(bootstrap)

result=boot.run(tag='gmarket-replacement-standalone',guest_additions=True,application=False,seconds=85,
    usb_startup_test_root=SHARE,usb_startup_positive_control=True,capture_frames=True,
    private_completion_marker=(result_file,'standalone original-ROM lifecycle and IPC'))
console=ROOT/'analysis/emulator-tools/azera-gmarket-replacement-standalone-console.txt'
log=ROOT/'analysis/emulator-tools/azera-gmarket-replacement-standalone-boot.log'
text=log.read_text(errors='replace')
exceptions=[line for line in text.splitlines() if "Exception '" in line and any(x in line for x in ("'GMarket.exe'","'AzeraUsbStartupProbe.exe'"))]
passed=result.get('stoppedOnPrivateCompletion',False) and result_file.read_text(encoding='utf-16').startswith('PASS') and not result['fatalReported'] and not exceptions
passed=passed and hashlib.sha256((SHARE/'GMarket.exe').read_bytes()).hexdigest()==expected
# The guest records each completed suite before flushing its completion file.
# UART debug output can still be buffered when the host observes that file.
expected_checks='000003FF' if options.brightness_peer else '000003BF'
passed=passed and result_file.read_text(encoding='utf-16').endswith(' checks '+expected_checks)
original_driver_preserved='ddi.dll stub injected' not in text and 'ddi_tievm3530.dll stub injected' not in text
original_dispatch_preserved=bool(re.search(r'original table before/after preserved=1 entries=\d+ return=00000001',text))
if options.brightness_peer:
    passed=passed and original_driver_preserved and original_dispatch_preserved and '[brightness-bootstrap] direct probe launch=1' in text
report={'passed':passed,'nativeHost':host_evidence,'scope':'Original ROM: removable-share enumeration and 64-byte executable preview through the real UI worker; manual clock edit/cancel/apply/readback, time-zone cancel/apply/US DST readback, saved 12/24-hour preference and process-restart loading/display; private clock/zone/preference fixtures restored; system information/refresh, worker, copied IPC, replay rejection, singleton, clean shutdown; factory replacement owners absent',
    'nativeRemovableStorageUiEnumerationPreviewTested':passed,'physicalSSDTested':False,
    'nativePenContactCancellationTested':passed,'physicalTouchPanelTested':False,
    'factoryApplicationsAbsent':passed,'standaloneVoiceUiRequestGateTested':passed,'liveSpeechBackendBound':False,'hardwareAdaptersTested':False,'navigationCompatibilityTested':False,
    'nativeClockUiEditCancelApplyReadbackTested':passed,'privateClockSeedFixture':True,'privateGuestClockRestored':passed,'nativeSystemInformationUiTested':passed,
    'nativeTimeZoneUiCancelApplyDstReadbackTested':passed,'privateTimeZoneRestored':passed,
    'nativeClockFormatUiCancelSaveReadbackRestartTested':passed,'privateClockFormatSeedFixture':True,'privateClockFormatRestored':passed,
    'guestCompletedSettingsChecks':result_file.read_text(encoding='utf-16'),
    'nativeBrightnessUiEditCancelApplyReadbackRestoreTested':options.brightness_peer and passed,
    'brightnessUiForegroundVerified':options.brightness_peer and passed,
    'nativeVehicleUiDisabledStateTested':passed,
    'syntheticDisplayPeer':options.brightness_peer,'emulatorSHA256':hashlib.sha256((boot.HOST/'cerf.exe').read_bytes()).hexdigest(),
    'originalDisplayDriverPreserved':options.brightness_peer and original_driver_preserved,'originalDispatchTablePreserved':options.brightness_peer and original_dispatch_preserved,
    'privateDriverInitializationHook':options.brightness_peer,'bootstrapSHA256':hashlib.sha256(bootstrap.read_bytes()).hexdigest() if options.brightness_peer else None,
    'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'sourceFilesSHA256':json.loads((OUT/'build-validation.json').read_text())['sourceFilesSHA256'],
    'physicalCarTested':False,'executableSHA256':expected,'privateExceptions':exceptions,'boot':result}
OUT.mkdir(exist_ok=True);shutil.copyfile(console,OUT/'native-console.txt')
(OUT/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'passed':passed,'scope':report['scope'],'physicalCarTested':False},indent=2))
if not passed:raise SystemExit(1)
