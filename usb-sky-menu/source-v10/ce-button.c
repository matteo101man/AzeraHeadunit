/* Optional separately installed CE desktop launcher. OEM MatMessage has one
 * callback slot, so this button coexists inside our homebrew bridge; the
 * launcher and its installer remain independent in DiskA3/CeAccess. */
static int buttonproc(H,U32,U32,U32);
static const W *ce_path=L("\\DiskA3\\CeAccess\\AzeraDesktop.exe");
static H ce_process;
static U32 ce_checked;
typedef U32 (*CEWAIT)(H,U32);
static W *ce_number(W *out,U32 value){W tmp[10];U32 n=0;
 do{tmp[n++]=(W)('0'+value%10);value/=10;}while(value);
 while(n)*out++=tmp[--n];*out=0;return out;}
static void ce_close_process(void){if(ce_process){CloseHandle(ce_process);ce_process=0;}}
static void ce_launch(void){
 U32 pid=0,pi[4]={0,0,0,0};W args[32],*out;CEWAIT wait;
 if(!parent||!IsWindow(parent)||!GetWindowThreadProcessId(parent,&pid)||!pid){
  logline(L("CE Desktop: invalid OEM owner; not launched."));return;
 }
 wait=(CEWAIT)oemexport(GetModuleHandleW(L("coredll.dll")),L("WaitForSingleObject"));
 if(ce_process){
  if(!wait||wait(ce_process,0)!=0){logline(L("CE Desktop: launcher already running; use its Return to Hyundai button."));return;}
  ce_close_process();
 }
 if(GetFileAttributesW(ce_path)==0xffffffffu){logline(L("CE Desktop: separate launcher is not installed."));return;}
 out=controller_copy(args,L("--owner "));out=ce_number(out,(U32)parent);*out++=' ';
 ce_number(out,pid);
 if(!CreateProcessW(ce_path,args,0,0,0,0,0,0,0,pi)){
  logline(L("CE Desktop: CreateProcess failed; OEM window unchanged by this button."));return;
 }
 ce_process=(H)pi[0];if(pi[1])CloseHandle((H)pi[1]);
 logline(L("CE Desktop: launcher submitted with validated OEM owner HWND/PID; desktop visibility not yet confirmed."));
}
static void ce_sync(int width){
 U32 now=GetTickCount();int installed;
 if(ce_checked&&(U32)(now-ce_checked)<2000)return;ce_checked=now;
 installed=GetFileAttributesW(ce_path)!=0xffffffffu;
 if(!installed){if(ce_button&&IsWindow(ce_button))DestroyWindow(ce_button);ce_button=0;return;}
 if(ce_button&&IsWindow(ce_button))return;
 ce_button=CreateWindowExW(0,L("AzeraMenuAppButton"),L("CE Desktop"),0x50810000,
  width-388,12,128,48,parent,0,instance,0);
 logline(ce_button?L("CE Desktop: optional header button created."):L("CE Desktop: header button creation failed."));
}
