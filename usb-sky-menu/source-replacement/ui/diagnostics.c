/* Information > "Save RAM report to USB": a memory and state report for
 * debugging, written to \DiskB\GMarketLogs\ram-report-<tick>.txt on its own
 * thread (the USB stick never stalls the screen). CE has no way to dump another
 * process's memory, so it lists what CE can tell: overall memory, every
 * process with its threads and loaded modules (sizes), and G Market's own live
 * state. Then it asks GMarketBoot for the usual log copy (collect-logs.txt). */
typedef struct{U32 size,usage,pid;void*heap;U32 module,threads,parent;int prio;U32 flags;W exe[260];U32 membase,key;} GM_DIAG_PE;
typedef struct{U32 size,module,pid,glbl,proc;unsigned char*base;U32 bytes;H handle;W name[256];W path[260];U32 flags;} GM_DIAG_ME;
static volatile U32 gm_diag_busy,gm_diag_done_at,gm_diag_result;static W gm_diag_file[80];
static char gm_diag_text[32768];
static char*gm_diag_s(char*o,const char*s){char*e=gm_diag_text+sizeof gm_diag_text-2;while(*s&&o<e)*o++=*s++;*o=0;return o;}
static char*gm_diag_w(char*o,const W*s){char*e=gm_diag_text+sizeof gm_diag_text-2;while(*s&&o<e){*o++=*s<128&&*s>=32?(char)*s:'?';s++;}*o=0;return o;}
static char*gm_diag_u(char*o,U32 v){char t[12];int k=0;do t[k++]=(char)('0'+v%10);while(v/=10);while(k)*o++=t[--k];*o=0;return o;}
static char*gm_diag_kv(char*o,const char*k,U32 v){o=gm_diag_s(o,k);o=gm_diag_u(o,v);return gm_diag_s(o,"\r\n");}
static U32 gm_diag_run(void*unused){char*o=gm_diag_text;GM_SYSTEM_MEMORY m;H lib,s,ms;GM_DIAG_PE p;GM_DIAG_ME me;int next,mnext;U32 i,procs=0;W path[120],*q;
 H(*snap)(U32,U32);int(*pfirst)(H,void*),(*pnext)(H,void*),(*mfirst)(H,void*),(*mnext2)(H,void*),(*done)(H);(void)unused;
 o=gm_diag_s(o,"G Market RAM / state report\r\n");o=gm_diag_kv(o,"tick ms: ",GetTickCount());
 if(gm_boot_version[0]){o=gm_diag_s(o,"version: ");o=gm_diag_w(o,gm_boot_version);o=gm_diag_s(o,"\r\n");}
 for(i=0;i<sizeof m;i++)((unsigned char*)&m)[i]=0;m.size=sizeof m;GlobalMemoryStatus(&m);
 o=gm_diag_s(o,"\r\n[memory]\r\n");o=gm_diag_kv(o,"load %: ",m.load);o=gm_diag_kv(o,"physical KiB: ",m.total_physical/1024);o=gm_diag_kv(o,"physical free KiB: ",m.available_physical/1024);
 o=gm_diag_kv(o,"virtual KiB: ",m.total_virtual/1024);o=gm_diag_kv(o,"virtual free KiB (G Market): ",m.available_virtual/1024);
 o=gm_diag_s(o,"\r\n[G Market state]\r\n");
 o=gm_diag_kv(o,"page: ",(U32)gm_page);o=gm_diag_kv(o,"media mode: ",(U32)gm_media_mode);o=gm_diag_kv(o,"native mim mode: ",(U32)gm_native_mim_mode);o=gm_diag_kv(o,"car link phase: ",gm_runtime_media_phase());
 o=gm_diag_kv(o,"transport: ",gm_transport_view);o=gm_diag_kv(o,"transport error: ",gm_transport_view_error);o=gm_diag_kv(o,"boot phase: ",gm_core.boot.phase);o=gm_diag_kv(o,"init phase: ",gm_status_init.phase);o=gm_diag_kv(o,"mim rx packets: ",gm_link.received);o=gm_diag_kv(o,"mim wdt pongs: ",gm_mim_wdt_count);
 o=gm_diag_kv(o,"UComH packets received: ",gm_um.received);o=gm_diag_kv(o,"UComH packets ignored: ",gm_um.ignored);
 o=gm_diag_kv(o,"snapshot valid bits: ",gm_ui_snapshot.valid);o=gm_diag_kv(o,"volume: ",(U32)gm_ui_snapshot.volume);
 o=gm_diag_kv(o,"UI sounds played: ",gm_sfx_played);o=gm_diag_kv(o,"UI sounds dropped: ",gm_sfx_dropped);o=gm_diag_kv(o,"audio route phase: ",gm_runtime_tone_phase());
 o=gm_diag_kv(o,"bluetooth bridge: ",(U32)bt_owner_available);o=gm_diag_kv(o,"bluetooth phones: ",(U32)bt_owner_count);o=gm_diag_kv(o,"bluetooth connected: ",(U32)(bt_owner_connection==1));
 o=gm_diag_kv(o,"bluetooth module pairing mode: ",bt_snap.pin_mode);
 o=gm_diag_kv(o,"camera state: ",gm_camc?gm_camc->state:99u);o=gm_diag_kv(o,"camera shows: ",gm_camc?gm_camc->shows:0u);
 o=gm_diag_kv(o,"music player alive: ",(U32)(gm_music&&gm_music_alive(GetTickCount())));
 if(gm_heartbeat){o=gm_diag_kv(o,"heartbeat beat: ",gm_heartbeat->beat);o=gm_diag_kv(o,"heartbeat step: ",gm_heartbeat->step);o=gm_diag_kv(o,"last window message: ",gm_heartbeat->msg);}
 o=gm_diag_s(o,"\r\n[processes and modules]\r\n");
 lib=LoadLibraryW(L("toolhelp.dll"));
 if(lib){snap=(void*)GetProcAddressW(lib,L("CreateToolhelp32Snapshot"));pfirst=(void*)GetProcAddressW(lib,L("Process32First"));pnext=(void*)GetProcAddressW(lib,L("Process32Next"));
  mfirst=(void*)GetProcAddressW(lib,L("Module32First"));mnext2=(void*)GetProcAddressW(lib,L("Module32Next"));done=(void*)GetProcAddressW(lib,L("CloseToolhelp32Snapshot"));
  if(snap&&pfirst&&pnext&&done&&(s=snap(2,0))&&s!=(H)0xffffffffu){
   for(i=0;i<sizeof p;i++)((unsigned char*)&p)[i]=0;p.size=sizeof p;next=pfirst(s,&p);
   while(next){U32 mods=0,bytes=0;procs++;o=gm_diag_s(o,"process ");o=gm_diag_w(o,p.exe);o=gm_diag_s(o,"  pid ");o=gm_diag_u(o,p.pid);o=gm_diag_s(o,"  threads ");o=gm_diag_u(o,p.threads);o=gm_diag_s(o,"\r\n");
    if(mfirst&&mnext2&&(ms=snap(8,p.pid))&&ms!=(H)0xffffffffu){for(i=0;i<sizeof me;i++)((unsigned char*)&me)[i]=0;me.size=sizeof me;mnext=mfirst(ms,&me);
     while(mnext&&o<gm_diag_text+sizeof gm_diag_text-400){mods++;bytes+=me.bytes;o=gm_diag_s(o,"   ");o=gm_diag_w(o,me.name);o=gm_diag_s(o,"  ");o=gm_diag_u(o,me.bytes/1024);o=gm_diag_s(o," KiB\r\n");
      for(i=0;i<sizeof me;i++)((unsigned char*)&me)[i]=0;me.size=sizeof me;mnext=mnext2(ms,&me);}
     done(ms);o=gm_diag_s(o,"   modules ");o=gm_diag_u(o,mods);o=gm_diag_s(o,", ");o=gm_diag_u(o,bytes/1024);o=gm_diag_s(o," KiB\r\n");}
    for(i=0;i<sizeof p;i++)((unsigned char*)&p)[i]=0;p.size=sizeof p;next=pnext(s,&p);}
   done(s);}
  FreeLibrary(lib);}
 o=gm_diag_kv(o,"\r\nprocesses: ",procs);
 /* write to the stick */
 q=controller_copy(path,L("\\DiskB\\GMarketLogs\\ram-report-"));q=controller_number(q,(int)(GetTickCount()/1000u));controller_copy(q,L(".txt"));
 CreateDirectoryW(L("\\DiskB\\GMarketLogs"),0);
 {H f=CreateFileW(path,0x40000000u,0,0,2,0x80,0);U32 n=0;gm_diag_result=f!=(H)0xffffffffu&&WriteFile(f,gm_diag_text,(U32)(o-gm_diag_text),&n,0)&&n==(U32)(o-gm_diag_text);if(f!=(H)0xffffffffu){FlushFileBuffers(f);CloseHandle(f);}}
 for(i=0;i<79&&path[i];i++)gm_diag_file[i]=path[i];gm_diag_file[i]=0;
 gm_autolog_user("RAM report saved from Information");   /* GMarketBoot copies the usual logs too */
 gm_diag_done_at=GetTickCount()|1u;gm_diag_busy=0;return 0;}
static void gm_diag_start(void){H t;
 if(gm_diag_busy)return;
 if(GetFileAttributesW(L("\\DiskB"))==0xffffffffu){controller_status=L("No USB stick: plug one in to save the RAM report.");gm_diag_result=0;gm_diag_done_at=GetTickCount()|1u;return;}
 gm_diag_busy=1;t=CreateThread(0,0,gm_diag_run,0,0,0);if(t)CloseHandle(t);else gm_diag_busy=0;}

/* Information > "Audio path test": runs audio_probe.exe (install/audio_probe.c,
 * read-only register reads) and summarises: is McBSP2's data-in pin muxed as an
 * input, is McBSP2's receiver out of reset, is McBSP3 set up. A muxed input pin
 * would mean the car's audio DSP could reach the CPU (K.K. could hear radio /
 * Bluetooth without the microphone); see the full dump on the USB stick. */
static volatile U32 gm_aprobe_busy,gm_aprobe_done_at;static W gm_aprobe_text[200];
static char gm_aprobe_file[12288];
static int gm_aprobe_hex(const char*t,const char*key,U32*v){const char*p=t;U32 n=0,k;
 for(;*p;p++){for(k=0;key[k]&&p[k]==key[k];k++);if(!key[k]){p+=k;for(k=0;k<8;k++){char c=p[k];int d=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;if(d<0)break;n=n*16+(U32)d;}*v=n;return k>0;}}
 return 0;}
static U32 gm_aprobe_run(void*unused){W exe[280],*o;U32 pi[4]={0,0,0,0},n=0,v,spcr1,pad,pcr3;H f;(void)unused;
 DeleteFileW(L("\\DiskB\\GMarketLogs\\audio-hw-probe.txt"));
 if(!gm_boot_sibling(exe,L("audio_probe.exe"))||!CreateProcessW(exe,0,0,0,0,0,0,0,0,pi)){controller_copy(gm_aprobe_text,L("Audio path test: audio_probe.exe missing (run Setup > Repair)."));goto out;}
 WaitForSingleObject((H)pi[0],15000);CloseHandle((H)pi[0]);CloseHandle((H)pi[1]);
 f=CreateFileW(L("\\DiskB\\GMarketLogs\\audio-hw-probe.txt"),0x80000000u,1,0,3,0x80,0);
 if(f==(H)0xffffffffu){controller_copy(gm_aprobe_text,L("Audio path test: no result (the probe crashed or no USB stick)."));goto out;}
 ReadFile(f,gm_aprobe_file,sizeof gm_aprobe_file-1,&n,0);CloseHandle(f);gm_aprobe_file[n]=0;
 if(!gm_aprobe_hex(gm_aprobe_file,"pad 0x48002140 lo 0x",&pad)){controller_copy(gm_aprobe_text,L("Audio path test: CE refused the hardware read (see audio-hw-probe.txt)."));goto out;}
 o=controller_copy(gm_aprobe_text,L("McBSP2 data-in pin: "));o=controller_copy(o,(pad&7)==0&&(pad&0x100)?L("audio INPUT"):(pad&7)==0?L("audio, input off"):L("other use (mode "));
 if((pad&7)!=0){o=controller_number(o,(int)(pad&7));o=controller_copy(o,L(")"));}
 spcr1=gm_aprobe_hex(gm_aprobe_file,"McBSP2 SPCR1 = 0x",&v)?v:0xffffffffu;
 {const char*k="McBSP2: clock off";const char*p=gm_aprobe_file;int off=0;U32 i;for(;*p&&!off;p++){for(i=0;k[i]&&p[i]==k[i];i++);if(!k[i])off=1;}
  o=controller_copy(o,off?L(", port powered off"):spcr1==0xffffffffu?L(", receiver ?"):(spcr1&1)?L(", receiver ON"):L(", receiver off"));}
 pcr3=gm_aprobe_hex(gm_aprobe_file,"McBSP3 PCR = 0x",&v)?v:0xffffffffu;
 o=controller_copy(o,pcr3==0xffffffffu?L("; McBSP3 ?"):pcr3?L("; McBSP3 set up"):L("; McBSP3 unused"));
 controller_copy(o,L(". Full dump: GMarketLogs\\audio-hw-probe.txt"));
 logline(gm_aprobe_text);
out:
 gm_aprobe_done_at=GetTickCount()|1u;gm_aprobe_busy=0;return 0;}
static void gm_aprobe_start(void){H t;
 if(gm_aprobe_busy)return;
 if(GetFileAttributesW(L("\\DiskB"))==0xffffffffu){controller_copy(gm_aprobe_text,L("Audio path test: plug in the USB stick first (results are saved there)."));gm_aprobe_done_at=GetTickCount()|1u;return;}
 gm_aprobe_busy=1;gm_aprobe_text[0]=0;t=CreateThread(0,0,gm_aprobe_run,0,0,0);if(t)CloseHandle(t);else gm_aprobe_busy=0;}
