
/* Runtime logging defaults ON with the known CE USB mount, OFF without it.
 * A manual disable marker overrides USB presence. No writes during probing. */
extern U32 GetLastError(void);
static int gm_logging;
static U32(*gm_usb_attr)(const W*);
__attribute__((used,noinline)) static int gm_usb_present(void){U32 a;if(!gm_usb_attr)return 0;a=gm_usb_attr(L("\\DiskB"));return a!=0xffffffffu&&(a&16)!=0;}
static void gm_config(void){
 H c=GetModuleHandleW(L("coredll.dll"));U32 a;gm_logging=0;gm_usb_attr=0;
 if(!c)return;gm_usb_attr=(void*)GetProcAddressW(c,L("GetFileAttributesW"));
 if(!gm_usb_present())return;a=gm_usb_attr(L("\\DiskA3\\GMarket-v2\\Logging.disabled"));if(a==0xffffffffu){U32 e=GetLastError();gm_logging=e==2||e==3;}
}

/* USB startup splash is a separate process. All USB I/O/CreateProcess occurs
 * on a single worker, never on Media's callback/UI thread. No waiting/retries. */
static H splash_worker;static int splash_attempted;
static int(*splash_threadcode)(H,U32*);
static U32 splash_launch_worker(void*unused){
 H core=GetModuleHandleW(L("coredll.dll"));U32 pi[4]={0};int result=0;U32 error=0;
 int(*create)(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*)=(void*)GetProcAddressW(core,L("CreateProcessW"));
 U32(*tick)(void)=(void*)GetProcAddressW(core,L("GetTickCount"));
 W name[80],text[110] __attribute__((aligned(8)));const W*stem=L("\\DiskA3\\GMarket-v2\\Logs\\Azera-splash-launch-");const W*line;U32 n=0,i,j,now=tick?tick():0,wrote;H log;
 (void)unused;
 if(GetFileAttributesW(L("\\DiskA3\\GMarket-v2\\DisableHeronSplash.txt"))!=0xffffffffu)line=L("Heron startup disabled by USB opt-out file; OEM unchanged.\r\n");
 else if(!create||GetFileAttributesW(L("\\DiskA3\\GMarket-v2\\AzeraHeronSplash.exe"))==0xffffffffu)line=L("Heron helper missing/unavailable; OEM unchanged.\r\n");
 else{result=create(L("\\DiskA3\\GMarket-v2\\AzeraHeronSplash.exe"),0,0,0,0,0,0,0,0,pi);error=GetLastError();
  if(result){if(pi[1])CloseHandle((H)pi[1]);if(pi[0])CloseHandle((H)pi[0]);}
  line=result?L("Heron helper launch submitted; visibility/Agree outcome is in helper log.\r\n"):L("Heron helper launch failed; OEM unchanged.\r\n");}
 gm_config();if(!gm_logging)return 0;
 while(stem[n]){name[n]=stem[n];n++;}for(i=0;i<8;i++)name[n+i]=L("0123456789ABCDEF")[(now>>(28-i*4))&15];n+=8;for(i=0;i<5;i++)name[n+i]=L(".txt")[i];
 if(!gm_usb_present())return 0;log=CreateFileW(name,0x40000000u,1,0,1,0x80,0);if(log!=(H)0xffffffffu){W bom[1] __attribute__((aligned(8)))={0xfeff};WriteFile(log,bom,2,&wrote,0);for(j=0;line[j]&&j<100;j++)text[j]=line[j];WriteFile(log,text,j*2,&wrote,0);if(!result){const W*prefix=L("Win32 error=0x");j=0;while(prefix[j]){text[j]=prefix[j];j++;}for(i=0;i<8;i++)text[j+i]=L("0123456789ABCDEF")[(error>>(28-i*4))&15];j+=8;text[j++]=13;text[j++]=10;WriteFile(log,text,j*2,&wrote,0);}FlushFileBuffers(log);CloseHandle(log);}return 0;
}
static void splash_launch_poll(void){H core;U32 code=259;H(*create)(void*,U32,U32(*)(void*),void*,U32,U32*);
 if(splash_worker&&splash_threadcode&&splash_threadcode(splash_worker,&code)&&code!=259){CloseHandle(splash_worker);splash_worker=0;}
 if(splash_attempted)return;splash_attempted=1;core=GetModuleHandleW(L("coredll.dll"));if(!core)return;
 create=(void*)GetProcAddressW(core,L("CreateThread"));splash_threadcode=(void*)GetProcAddressW(core,L("GetExitCodeThread"));
 if(create&&splash_threadcode)splash_worker=create(0,0,splash_launch_worker,0,0,0);
}
