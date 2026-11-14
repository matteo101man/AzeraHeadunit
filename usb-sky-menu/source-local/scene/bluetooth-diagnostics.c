/* Read-only Bluetooth test session. Started by manually opening Homebrew;
 * invisible timer window survives Return without keeping mic/voice active. */
static H bt_diag_window,bt_diag_thread;static U32 bt_diag_started,bt_diag_heartbeat,bt_diag_mark;
static int bt_diag_registered,bt_diag_enabled,bt_diag_seen;
static H bt_diag_front;static int bt_diag_values[7];
static int(*bt_diag_threadcode)(H,U32*);
typedef struct{U32 bytes,error,crc,start,size;int status;} BTDIAGFILE;
static BTDIAGFILE bt_diag_files[3];static U32 bt_diag_job_tick,bt_diag_job_mark;
static const W*bt_diag_sources[3]={L("\\DiskA3\\Bluetooth\\bt_backup.dat"),L("\\DiskA3\\Bluetooth\\bt_logo_file.dat"),L("\\DocFolder\\application\\bt_logo_file.dat")};
static const W*bt_diag_labels[3]={L("paired.bin"),L("pcom.log"),L("btneo.log")};
static W*bt_diag_hex(W*out,U32 n){int i;for(i=7;i>=0;i--)*out++=L("0123456789ABCDEF")[(n>>(i*4))&15];*out=0;return out;}
static void bt_diag_path(W*path,int i){W*out=controller_copy(path,L("\\DiskB\\Azera-bt-"));out=bt_diag_hex(out,bt_diag_job_tick);*out++='-';out=bt_diag_hex(out,bt_diag_job_mark);*out++='-';controller_copy(out,bt_diag_labels[i]);}
static U32 bt_diag_copy(void*arg){
 H core=GetModuleHandleW(L("coredll.dll"));int(*readfn)(H,void*,U32,U32*,void*)=(void*)oemexport(core,L("ReadFile"));
 U32(*sizefn)(H,U32*)=(void*)oemexport(core,L("GetFileSize"));U32(*seekfn)(H,int,void*,U32)=(void*)oemexport(core,L("SetFilePointer"));
 unsigned char data[512] __attribute__((aligned(8)));W path[100];int i,k;U32 got,wrote,high,j,left;
 (void)arg;
 for(i=0;i<3;i++){BTDIAGFILE*r=&bt_diag_files[i];H in,out;U32 crc=0xffffffffu;
  r->bytes=r->error=r->start=r->size=r->crc=0;r->status=1;
  if(!readfn||!sizefn||!seekfn){r->status=2;continue;}
  in=CreateFileW(bt_diag_sources[i],0x80000000u,3,0,3,0x80,0);
  if(in==(H)0xffffffffu){r->error=GetLastError();r->status=3;continue;}
  high=0;r->size=sizefn(in,&high);
  if(high||r->size==0xffffffffu||(i==0&&r->size!=760)){r->error=GetLastError();r->status=4;CloseHandle(in);continue;}
  left=r->size;if(left>65536u){r->start=left-65536u;left=65536u;}
  if(seekfn(in,(int)r->start,0,0)!=r->start){r->error=GetLastError();r->status=5;CloseHandle(in);continue;}
  bt_diag_path(path,i);out=CreateFileW(path,0x40000000u,1,0,1,0x80,0);
  if(out==(H)0xffffffffu){r->error=GetLastError();r->status=6;CloseHandle(in);continue;}
  r->status=0;
  while(left){got=0;wrote=0;j=left>512?512:left;
   if(!readfn(in,data,j,&got,0)||got!=j){r->error=GetLastError();r->status=7;break;}
   if(!WriteFile(out,data,got,&wrote,0)||wrote!=got){r->error=GetLastError();r->status=8;break;}
   for(j=0;j<got;j++){crc^=data[j];for(k=0;k<8;k++)crc=(crc>>1)^((0u-(crc&1u))&0xedb88320u);}
   r->bytes+=got;left-=got;
  }
  r->crc=~crc;
  if(!FlushFileBuffers(out)){r->error=GetLastError();r->status=9;}
  if(!CloseHandle(out)){r->error=GetLastError();r->status=10;}
  if(!CloseHandle(in)){r->error=GetLastError();r->status=11;}
 }
 return 0;
}
static void bt_diag_collect_done(void){U32 code=259;int i;W text[240],*out;
 if(!bt_diag_thread||!bt_diag_threadcode||!bt_diag_threadcode(bt_diag_thread,&code)||code==259)return;
 CloseHandle(bt_diag_thread);bt_diag_thread=0;
 for(i=0;i<3;i++){BTDIAGFILE*r=&bt_diag_files[i];W path[100];bt_diag_path(path,i);
  out=controller_copy(text,L("BTDIAG snapshot "));out=controller_copy(out,path);out=controller_copy(out,L(" status="));out=controller_number(out,r->status);
  out=controller_copy(out,L(" error="));out=controller_number(out,r->error);out=controller_copy(out,L(" size="));out=controller_number(out,r->size);
  out=controller_copy(out,L(" start="));out=controller_number(out,r->start);out=controller_copy(out,L(" bytes="));out=controller_number(out,r->bytes);
  out=controller_copy(out,L(" crc="));bt_diag_hex(out,r->crc);logline(text);
 }
}
static void bt_diag_mark_report(void){H core=GetModuleHandleW(L("coredll.dll"));W text[100],*out;
 H(*create)(void*,U32,U32(*)(void*),void*,U32,U32*)=(void*)oemexport(core,L("CreateThread"));
 bt_diag_collect_done();out=controller_copy(text,L("BTDIAG user test mark="));controller_number(out,++bt_diag_mark);logline(text);
 if(bt_diag_thread){logline(L("BTDIAG snapshot still running; mark recorded, no duplicate worker."));return;}
 bt_diag_threadcode=(void*)oemexport(core,L("GetExitCodeThread"));
 if(!create||!bt_diag_threadcode){logline(L("BTDIAG snapshot worker API unavailable; timeline remains active."));return;}
 bt_diag_job_tick=GetTickCount();bt_diag_job_mark=bt_diag_mark;
 bt_diag_thread=create(0,0,bt_diag_copy,0,0,0);
 if(!bt_diag_thread)logline(L("BTDIAG snapshot worker launch failed; no synchronous copy attempted."));
}
static void bt_diag_poll(void){W text[220],*out;int values[7],i,changed=0;H front;U32 pid=0;
 if(!bt_diag_enabled)return;bt_diag_collect_done();bluetooth_poll_cache();
 values[0]=bt_module_status;values[1]=bt_music_status;values[2]=bt_sound_authority;values[3]=bt_sound_known;
 values[4]=bt_route_voice?bt_route_voice():-1;values[5]=bt_route_call?bt_route_call():-1;values[6]=getmute?getmute():0x7fffffff;
 for(i=0;i<7;i++)if(!bt_diag_seen||values[i]!=bt_diag_values[i])changed=1;
 if(changed||GetTickCount()-bt_diag_heartbeat>=15000u){
  static const W*keys[7]={L(" module="),L(" music="),L(" authority="),L(" basic="),L(" voice="),L(" call="),L(" mute=")};
  out=controller_copy(text,L("BTDIAG state"));for(i=0;i<7;i++){bt_diag_values[i]=values[i];out=controller_copy(out,keys[i]);out=controller_signed_number(out,values[i]);}
  logline(text);bt_diag_heartbeat=GetTickCount();bt_diag_seen=1;
 }
 front=GetForegroundWindow();if(front!=bt_diag_front){W cls[60]={0};int(*getclass)(H,W*,int)=(void*)oemexport(GetModuleHandleW(L("coredll.dll")),L("GetClassNameW"));
  bt_diag_front=front;GetWindowThreadProcessId(front,&pid);if(getclass)getclass(front,cls,60);cls[59]=0;
  out=controller_copy(text,L("BTDIAG foreground hwnd="));out=bt_diag_hex(out,(U32)front);out=controller_copy(out,L(" pid="));out=controller_number(out,pid);
  out=controller_copy(out,L(" class="));controller_copy(out,cls);logline(text);
 }
 if(GetTickCount()-bt_diag_started>=1800000u){bt_diag_enabled=0;KillTimer(bt_diag_window,91);logline(L("BTDIAG 30-minute session ended; reopen Homebrew to resume."));}
}
static int bt_diag_proc(H h,U32 m,U32 w,U32 l){if(m==0x113&&w==91){bt_diag_poll();return 0;}return DefWindowProcW(h,m,w,l);}
static void bt_diag_start(void){WC c={0};
 if(bt_diag_enabled){bt_diag_poll();return;}
 if(!bt_diag_registered){c.instance=instance;c.name=L("AzeraBluetoothDiagnostics");c.proc=(void*)bt_diag_proc;if(!RegisterClassW(&c)){logline(L("BTDIAG window registration failed."));return;}bt_diag_registered=1;}
 if(!bt_diag_window)bt_diag_window=CreateWindowExW(0,L("AzeraBluetoothDiagnostics"),L(""),0,0,0,0,0,0,0,instance,0);
 if(!bt_diag_window||!SetTimer(bt_diag_window,91,1000,0)){logline(L("BTDIAG passive timer unavailable; app-only logs remain."));return;}
 bt_diag_started=GetTickCount();bt_diag_seen=0;bt_diag_enabled=1;
 logline(L("Build bluetooth-responsive-status-20261007. BTDIAG passive read-only session starts; survives Return for 30 minutes."));
 logline(L("BTDIAG coverage: cached state/foreground/available files only. No COM4 capture, OEM logger enabling or replaced Media receiver. Queued observations are not all synchronous traffic."));
 bt_diag_poll();bt_diag_mark_report();
}
