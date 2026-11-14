/* USB-only output; source reads restricted to DiskA2\ASR_DB. No deletion. */
typedef unsigned int U32;typedef unsigned short W;typedef unsigned long long U64;typedef void*H;
#define L(s) ((const W*)L##s)
#define BAD ((H)0xffffffffu)
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int ReadFile(H,void*,U32,U32*,void*);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern int CreateDirectoryW(const W*,void*);
extern U32 GetFileAttributesW(const W*);
extern U32 GetLastError(void);
extern U32 GetModuleFileNameW(H,W*,U32);
extern int MessageBoxW(H,const W*,const W*,U32);
extern void ExitThread(U32);
typedef struct {U32 attr,time[6],high,low,oid;W name[260];} FIND;
extern H FindFirstFileW(const W*,FIND*);
extern int FindNextFileW(H,FIND*);
extern int FindClose(H);
typedef struct {U32 style;void*proc;int cls,win;H instance,icon,cursor,brush;const W*menu,*name;} WC;
typedef struct {H hwnd;U32 msg,wp,lp,time;int x,y;} MSG;
extern H GetModuleHandleW(const W*);
extern U32 RegisterClassW(const WC*);
extern H CreateWindowExW(U32,const W*,const W*,U32,int,int,int,int,H,H,H,void*);
extern int DefWindowProcW(H,U32,U32,U32);
extern int SetWindowTextW(H,const W*);
extern int ShowWindow(H,int);
extern int DestroyWindow(H);
extern int PeekMessageW(MSG*,H,U32,U32,U32);
extern int TranslateMessage(const MSG*);
extern int DispatchMessageW(const MSG*);
extern U32 GetTickCount(void);
extern H CreateThread(void*,U32,void*,void*,U32,U32*);
extern U32 WaitForSingleObject(H,U32);
extern void Sleep(U32);
extern void InitializeCriticalSection(void*);
extern void EnterCriticalSection(void*);
extern void LeaveCriticalSection(void*);
extern void DeleteCriticalSection(void*);
static const W*source=L("\\DiskA2\\ASR_DB");
static const W*required=L("\\DiskA2\\ASR_DB\\RealSpeakSolov4\\speech\\components\\ps_vf_samanthaslow_dri40s_vssq5_f22.dat");
static W run[260];static H report=BAD,window,status;
static U32 copied,failed,logbad,entries,required_copied;static volatile U32 stopped;static U64 copied_bytes,written_bytes;
static U32 lock[6],stage,stage_tick;static W display[260],worker_dest[260];
static unsigned char buffer[65536] __attribute__((aligned(8)));
static U32 length(const W*s){U32 n=0;while(n<260&&s[n])n++;return n;}
static int prefix(const W*s,const W*p){while(*p)if(*s++!=*p++)return 0;return 1;}
static int equal(const W*a,const W*b){W x,y;do{x=*a++;y=*b++;if(x>='A'&&x<='Z')x+=32;if(y>='A'&&y<='Z')y+=32;if(x!=y)return 0;}while(x);return 1;}
static int join(W*out,const W*a,const W*b){U32 na=length(a),nb=length(b),i;if(na+nb+2>260)return 0;for(i=0;i<na;i++)out[i]=a[i];out[na++]='\\';for(i=0;i<=nb;i++)out[na+i]=b[i];return 1;}
static int validname(const W*s){U32 i;if(!*s)return 0;for(i=0;i<260;i++){if(!s[i])return 1;if(s[i]=='\\'||s[i]=='/'||s[i]==':'||s[i]=='*'||s[i]=='?')return 0;}return 0;}
static int output(const W*p){U32 n=length(run);return n&&prefix(p,run)&&p[n]=='\\';}
static int input(const W*p){return prefix(p,source)&&p[length(source)]=='\\';}
static void writew(const W*s){U32 n=length(s)*2,w;if(report!=BAD&&(!WriteFile(report,s,n,&w,0)||w!=n)){logbad=1;stopped=1;}}
static void line(const W*s){writew(s);writew(L("\r\n"));}
static void checkpoint(void){if(report!=BAD&&!FlushFileBuffers(report)){logbad=1;stopped=1;}}
static void hex(U32 n){W text[11];const W*d=L("0123456789ABCDEF");U32 i;text[0]='0';text[1]='x';for(i=0;i<8;i++)text[i+2]=d[(n>>(28-i*4))&15];text[10]=0;writew(text);}
static void bytes(U64 n){hex((U32)(n>>32));writew(L(":"));hex((U32)n);}
static void error(const W*action,const W*path,U32 code){failed++;writew(action);writew(L(" "));writew(path);writew(L(" error="));hex(code);line(L(""));}
static int proc(H h,U32 msg,U32 wp,U32 lp){if(msg==0x10||(msg==0x111&&(wp&65535)==1)){stopped=1;return 0;}return DefWindowProcW(h,msg,wp,lp);}
/* Worker never touches a GUI API or consumes the UI thread's message queue. */
static void pump(const W*p){U32 i;if(!p)return;EnterCriticalSection(lock);for(i=0;i<259&&p[i];i++)display[i]=p[i];display[i]=0;LeaveCriticalSection(lock);}
static void phase(U32 p){EnterCriticalSection(lock);stage=p;stage_tick=GetTickCount();LeaveCriticalSection(lock);}
static void gui(void){MSG m;W text[400];U32 i,n,t,s,elapsed;const W*p;EnterCriticalSection(lock);for(n=0;n<259&&display[n];n++)text[n]=display[n];text[n]=0;s=stage;t=stage_tick;LeaveCriticalSection(lock);
 elapsed=(GetTickCount()-t)/1000;text[n++]='\r';text[n++]='\n';p=stopped?L("Stop requested; waiting for storage call. "):s==1?L("Reading source. "):s==2?L("Writing USB. "):s==3?L("Flushing USB. "):L("Preparing files. ");while(*p)text[n++]=*p++;
 /* Display bounded decimal seconds without 64-bit state shared between threads. */
 {W rev[11];U32 k=0;do{rev[k++]='0'+elapsed%10;elapsed/=10;}while(elapsed);for(i=0;i<k;i++)text[n++]=rev[k-i-1];}
 p=L("s in this operation");while(*p)text[n++]=*p++;text[n]=0;if(status)SetWindowTextW(status,text);
 while(PeekMessageW(&m,0,0,0,1)){if(m.msg==0x12)stopped=1;TranslateMessage(&m);DispatchMessageW(&m);}}
static U32 decimal(W*out,U64 n){W rev[21];U32 i=0,j;do{rev[i++]='0'+n%10;n/=10;}while(n);for(j=0;j<i;j++)out[j]=rev[i-j-1];out[i]=0;return i;}
static void progress(const W*s,U64 amount,U64 expected){W text[260];U32 n,i;const W*name=s,*p=s;while(*p){if(*p=='\\')name=p+1;p++;}n=length(name);if(n>150)n=150;for(i=0;i<n;i++)text[i]=name[i];text[n++]='\r';text[n++]='\n';n+=decimal(text+n,amount);text[n++]=' ';text[n++]='/';text[n++]=' ';n+=decimal(text+n,expected);p=L(" bytes copied");while(*p)text[n++]=*p++;text[n]=0;pump(text);}
static void ui(void){WC c={0};c.proc=(void*)proc;c.instance=GetModuleHandleW(0);c.brush=(H)6;c.name=L("AzeraASRBackup");if(!RegisterClassW(&c))return;
 window=CreateWindowExW(0,c.name,L("ASR resource backup"),0x10c00000,50,70,680,300,0,0,c.instance,0);if(!window)return;
 status=CreateWindowExW(0,L("STATIC"),L("Copying ASR resources to USB..."),0x50000000,12,25,640,130,window,0,c.instance,0);
 CreateWindowExW(0,L("BUTTON"),L("Stop backup"),0x50000000,180,190,260,45,window,(H)1,c.instance,0);ShowWindow(window,5);}
static void copyfile(const W*s,const W*d,U64 expected){H a,b;U32 nr,nw,code=0,last;U64 amount=0;int ok=1;
 if(!input(s)||!output(d)){error(L("REFUSED path"),s,87);return;}
 if(!expected&&equal(s,required)){error(L("REQUIRED VOICE FONT EMPTY"),s,23);checkpoint();return;}
 writew(L("COPY START "));writew(s);writew(L(" expected_bytes(high:low)="));bytes(expected);line(L(""));checkpoint();if(stopped)return;
 progress(s,0,expected);
 a=CreateFileW(s,0x80000000u,3,0,3,0x80,0);if(a==BAD){error(L("SOURCE OPEN FAILED"),s,GetLastError());return;}
 b=CreateFileW(d,0x40000000u,1,0,1,0x80,0);if(b==BAD){code=GetLastError();CloseHandle(a);error(L("DESTINATION CREATE FAILED"),d,code);stopped=1;return;}
 line(L("FIRST READ pending"));checkpoint();last=GetTickCount();
 while(!stopped){if(stopped)break;phase(1);if(!ReadFile(a,buffer,sizeof buffer,&nr,0)){ok=0;code=GetLastError();break;}if(!nr)break;
  phase(2);nw=0;if(!WriteFile(b,buffer,nr,&nw,0)||nw!=nr){ok=0;code=GetLastError();stopped=1;}written_bytes+=nw;amount+=nw;if(!ok)break;
  if((U32)(GetTickCount()-last)>=1000){progress(s,amount,expected);writew(L("PROGRESS bytes(high:low)="));bytes(amount);line(L("; next read pending"));phase(3);checkpoint();last=GetTickCount();}}
 if(stopped)ok=0;phase(3);if(!FlushFileBuffers(b)){ok=0;code=GetLastError();stopped=1;}if(!CloseHandle(b))ok=0;if(!CloseHandle(a))ok=0;
 if(amount!=expected){ok=0;if(!code)code=23;}
 if(ok){copied++;copied_bytes+=amount;writew(L("COPIED "));writew(s);writew(L(" bytes(high:low)="));bytes(amount);line(L(""));if(equal(s,required))required_copied=1;}
 else error(L("INCOMPLETE - retained on USB"),d,code);
 checkpoint();progress(s,amount,expected);
 phase(0);
}
static void tree(const W*s,const W*d,U32 depth){FIND f;W pattern[260],ss[260],dd[260];H h;U32 code;
 if(stopped)return;if(depth>20){error(L("DEPTH LIMIT"),s,87);return;}
 if(!output(d)||!CreateDirectoryW(d,0)){error(L("DESTINATION DIRECTORY FAILED"),d,GetLastError());stopped=1;return;}
 if(!join(pattern,s,L("*"))){error(L("PATH LIMIT"),s,206);return;}
 h=FindFirstFileW(pattern,&f);if(h==BAD){code=GetLastError();if(code==18||code==2)line(L("EMPTY SOURCE DIRECTORY"));else error(L("ENUMERATION FAILED"),s,code);return;}
 do{pump(0);if(stopped)break;
  if(f.name[0]=='.'&&(!f.name[1]||(f.name[1]=='.'&&!f.name[2])))continue;
  if(++entries>100000){error(L("ENTRY LIMIT"),s,87);stopped=1;break;}
  if(!validname(f.name)||!join(ss,s,f.name)||!join(dd,d,f.name)){error(L("INVALID NAME OR PATH LIMIT"),s,206);continue;}
  if(f.attr&0x400){error(L("SPECIAL/REPARSE ENTRY SKIPPED"),ss,87);continue;}
  if(f.attr&0x10)tree(ss,dd,depth+1);else copyfile(ss,dd,((U64)f.high<<32)|f.low);
 }while(!stopped&&FindNextFileW(h,&f));code=GetLastError();if(!FindClose(h))error(L("ENUMERATION CLOSE FAILED"),s,GetLastError());if(!stopped&&code!=18&&code!=0)error(L("ENUMERATION INTERRUPTED"),s,code);
}
static void failsetup(const W*s){MessageBoxW(0,s,L("ASR backup unavailable"),0);ExitThread(1);}
static U32 worker(void*unused){if(worker_dest[0])tree(source,worker_dest,0);return 0;}
__attribute__((used)) void CollectorEntry(void){W exe[260]={0},container[260],name[12],p[260];U32 n,i,j,attr,required_attr,wrote,created=0;unsigned char bom[2]={255,254};
 n=GetModuleFileNameW(0,exe,260);if(!n||n>=260||!prefix(exe,L("\\DiskB\\"))){failsetup(L("Run AzeraASRBackup.exe from USB DiskB. Nothing copied."));return;}
 while(n&&exe[n-1]!='\\')n--;if(n<7){failsetup(L("Could not identify USB application folder."));return;}exe[n-1]=0;
 if(!join(container,exe,L("Azera-ASR-backup"))){failsetup(L("USB path is too long."));return;}
 attr=GetFileAttributesW(container);if(attr==0xffffffffu){if(!CreateDirectoryW(container,0)){failsetup(L("Could not create USB backup folder. Check free space/write access."));return;}}else if(!(attr&0x10)||(attr&0x400)){failsetup(L("Backup-folder name is occupied by a file or special directory. Nothing overwritten."));return;}
 for(i=1;i<10000;i++){name[0]='R';name[1]='u';name[2]='n';name[11]=0;n=i;for(j=0;j<8;j++){name[10-j]='0'+n%10;n/=10;}if(!join(run,container,name))break;if(GetFileAttributesW(run)!=0xffffffffu)continue;if(CreateDirectoryW(run,0)){created=1;break;}if(GetFileAttributesW(run)==0xffffffffu)break;}
 if(!created){failsetup(L("Could not create a fresh USB run folder. Existing backups left unchanged."));return;}
 if(!join(p,run,L("report.txt"))){failsetup(L("Report path too long."));return;}report=CreateFileW(p,0x40000000u,1,0,1,0x80,0);
 if(report==BAD){failsetup(L("Could not create a fresh Unicode report. No source files copied."));return;}
 if(!WriteFile(report,bom,2,&wrote,0)||wrote!=2||!FlushFileBuffers(report)){CloseHandle(report);report=BAD;failsetup(L("USB report setup failed. No source files copied."));return;}
 line(L("Azera ASR backup v3. Worker copy thread; source reads only; fresh USB output. Numbers hexadecimal, bytes high:low."));writew(L("OUTPUT "));line(run);
 attr=GetFileAttributesW(source);writew(L("SOURCE "));writew(source);writew(L(" attributes="));hex(attr);line(L(""));
 required_attr=GetFileAttributesW(required);writew(L("REQUIRED "));writew(required);writew(L(" attributes="));hex(required_attr);line(L(""));
 checkpoint();
 if(required_attr==0xffffffffu||(required_attr&0x10))error(L("REQUIRED VOICE FONT MISSING OR NOT A FILE"),required,2);
 if(attr==0xffffffffu||!(attr&0x10))error(L("SOURCE MISSING OR NOT A DIRECTORY"),source,GetLastError());
 else if(attr&0x400)error(L("SOURCE SPECIAL/REPARSE DIRECTORY REFUSED"),source,87);
 else if(!logbad&&!join(worker_dest,run,L("ASR_DB")))error(L("DESTINATION PATH LIMIT"),run,206);
 if(!logbad){H thread;U32 tid=0,wait;InitializeCriticalSection(lock);stage_tick=GetTickCount();ui();line(L("WORKER starting; GUI remains on main thread"));checkpoint();thread=logbad?0:CreateThread(0,0,(void*)worker,0,0,&tid);
  if(!thread){error(L("WORKER THREAD FAILED"),run,GetLastError());stopped=1;}
  else{for(;;){wait=WaitForSingleObject(thread,0);if(wait==0)break;if(wait!=258){stopped=1;}gui();Sleep(50);}CloseHandle(thread);line(L("WORKER joined; storage handles closed before report summary"));}DeleteCriticalSection(lock);}
 writew(L("SUMMARY files_copied="));hex(copied);writew(L(" failed="));hex(failed);writew(L(" stopped="));hex(stopped);writew(L(" copied_bytes(high:low)="));bytes(copied_bytes);writew(L(" written_bytes(high:low)="));bytes(written_bytes);line(L(""));
 line(required_copied?L("REQUIRED VOICE FONT COPIED"):L("REQUIRED VOICE FONT NOT COPIED - see source status/errors above"));
 if(!FlushFileBuffers(report))logbad=1;if(!CloseHandle(report))logbad=1;report=BAD;if(window)DestroyWindow(window);
 MessageBoxW(0,logbad?L("Backup report failed. Keep partial USB output; check free space."):stopped?L("Backup stopped. Keep report.txt and partial files in the new USB run folder."):failed?L("Backup ended with missing files/errors. Keep the new USB run folder and report.txt."):L("ASR backup finished. Keep the new USB run folder and report.txt."),L("ASR resource backup"),0);ExitThread((failed||stopped||logbad)?1:0);
}
