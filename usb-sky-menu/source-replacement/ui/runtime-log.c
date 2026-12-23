
/* Runtime logging defaults ON with the known CE USB mount, OFF without it.
 * A manual disable marker overrides USB presence. No writes during probing. */
extern U32 GetLastError(void);
extern int CreateDirectoryW(const W*,void*);
static int gm_logging;
static U32(*gm_usb_attr)(const W*);
__attribute__((used,noinline)) static int gm_usb_present(void){U32 a;if(!gm_usb_attr)return 0;a=gm_usb_attr(L("\\DiskB"));return a!=0xffffffffu&&(a&16)!=0;}
static void gm_config(void){
 H c=GetModuleHandleW(L("coredll.dll"));U32 a;gm_logging=0;gm_usb_attr=0;
 if(!c)return;gm_usb_attr=(void*)GetProcAddressW(c,L("GetFileAttributesW"));
 if(!gm_usb_present())return;a=gm_usb_attr(L("\\DiskA3\\GMarket-v2\\Logging.disabled"));if(a==0xffffffffu){U32 e=GetLastError();gm_logging=e==2||e==3;}
}

/* Include after CE typedefs/imports. All filesystem calls belong to runtime_writer.
 * Scene must remain loaded for the host process lifetime; never FreeLibrary it
 * while this worker can run. Process detach requests stop, never waits or closes.
 */
#define RUNTIME_SLOTS 56u
#define RUNTIME_CHARS 512u
static W runtime_queue[RUNTIME_SLOTS][RUNTIME_CHARS] __attribute__((aligned(8)));
static U32 runtime_lengths[RUNTIME_SLOTS],runtime_head,runtime_tail,runtime_count;
static volatile U32 runtime_lock,runtime_drops,runtime_stop,runtime_published;
static U32 runtime_started;static volatile U32 runtime_failed;
static H runtime_thread;
static U32(*runtime_exchange)(volatile U32*,U32);
static U32(*runtime_increment)(volatile U32*);
static void(*runtime_sleep)(U32);
static H(*runtime_create)(void*,U32,U32(*)(void*),void*,U32,U32*);
static U32 runtime_number(W*out,U32 value){W digits[10];U32 n=0,i=0;do{digits[n++]=(W)('0'+value%10);value/=10;}while(value);while(n)out[i++]=digits[--n];return i;}
static U32 runtime_format(W*out,const W*s,U32 tick){U32 p=0,n=0;out[p++]='[';out[p++]='t';out[p++]='=';p+=runtime_number(out+p,tick);out[p++]='m';out[p++]='s';out[p++]=']';out[p++]=' ';while(s[n]&&p<RUNTIME_CHARS-2)out[p++]=s[n++];out[p++]=13;out[p++]=10;return p;}
static void logline(const W*s){U32 n;if(!gm_logging||!s||!runtime_started||runtime_failed||runtime_stop||!runtime_exchange)return;
 if(runtime_exchange(&runtime_lock,1)){runtime_increment(&runtime_drops);return;}
 if(runtime_count==RUNTIME_SLOTS){runtime_increment(&runtime_drops);runtime_exchange(&runtime_lock,0);return;}
 n=runtime_format(runtime_queue[runtime_tail],s,GetTickCount());runtime_lengths[runtime_tail]=n;runtime_tail=(runtime_tail+1)%RUNTIME_SLOTS;runtime_count++;runtime_exchange(&runtime_lock,0);
}
static int runtime_write(H h,const void*data,U32 bytes){if(!gm_usb_present())return 0;U32 done=0,n;while(done<bytes){n=0;if(!WriteFile(h,(const unsigned char*)data+done,bytes-done,&n,0)||!n||n>bytes-done)return 0;done+=n;}return 1;}
static U32 runtime_writer(void*unused){W path[80],batch[2048] __attribute__((aligned(8)));const W*stem=L("\\DiskB\\GMarketLogs\\Runtime\\Azera-menu-runtime-");const W*hex=L("0123456789ABCDEF");unsigned char bom[2] __attribute__((aligned(8)))={255,254};H file=(H)0xffffffffu;U32 n=0,i,j,used,drops,lastflush,pending=0,empty=0; (void)unused;
 while(!runtime_published)runtime_sleep(1);if(!gm_usb_present())goto ended;
 /* Written live to the USB stick (it survives a freeze or a crash); nothing on the head unit drives. */
 CreateDirectoryW(L("\\DiskB\\GMarketLogs"),0);CreateDirectoryW(L("\\DiskB\\GMarketLogs\\Runtime"),0);
 while(stem[n]){path[n]=stem[n];n++;}
 for(i=1;i<1000&&!runtime_stop;i++){for(j=0;j<8;j++)path[n+j]=hex[(i>>(28-j*4))&15];for(j=0;j<5;j++)path[n+8+j]=L(".txt")[j];if(GetFileAttributesW(path)!=0xffffffffu)continue;file=CreateFileW(path,0x40000000u,1,0,1,0x80,0);if(file!=(H)0xffffffffu)break;if(GetLastError()!=80&&GetLastError()!=183)break;}
 if(file==(H)0xffffffffu)goto ended;
 if(!runtime_write(file,bom,2))goto closed;
 lastflush=GetTickCount();
 for(;;){if(!gm_usb_present()){gm_logging=0;break;}used=0;empty=0;
  if(!runtime_exchange(&runtime_lock,1)){
   while(runtime_count&&used+runtime_lengths[runtime_head]<=2048){U32 length=runtime_lengths[runtime_head];for(j=0;j<length;j++)batch[used+j]=runtime_queue[runtime_head][j];used+=length;runtime_head=(runtime_head+1)%RUNTIME_SLOTS;runtime_count--;}
   empty=runtime_count==0;runtime_exchange(&runtime_lock,0);
  }
  /* Atomic reset outside queue lock; lock is never held across any I/O. */
  drops=runtime_exchange(&runtime_drops,0);
  if(drops){W text[96];U32 p=0;const W*s=L("Runtime log dropped lines: ");while(*s)text[p++]=*s++;p+=runtime_number(text+p,drops);text[p]=0;
   if(used+96>2048){if(!runtime_write(file,batch,used*2))goto closed;used=0;pending=1;}
   used+=runtime_format(batch+used,text,GetTickCount());
  }
  if(used){if(!runtime_write(file,batch,used*2))goto closed;pending=1;}
  if(pending&&(runtime_stop||GetTickCount()-lastflush>=1000)){if(!FlushFileBuffers(file))goto closed;lastflush=GetTickCount();pending=0;}
  if(runtime_stop&&empty)break;
  runtime_sleep(100);
 }
closed:
 /* A failed write/flush is terminal; never block UI attempting a reopen. */
 CloseHandle(file);
ended:
 runtime_failed=1;if(runtime_thread)CloseHandle(runtime_thread);return 0;
}
static void startlog(void){H core;gm_config();if(!gm_logging||runtime_started)return;runtime_started=1;core=GetModuleHandleW(L("coredll.dll"));
 runtime_exchange=(void*)GetProcAddressW(core,L("InterlockedExchange"));runtime_increment=(void*)GetProcAddressW(core,L("InterlockedIncrement"));runtime_sleep=(void*)GetProcAddressW(core,L("Sleep"));runtime_create=(void*)GetProcAddressW(core,L("CreateThread"));
 if(!runtime_exchange||!runtime_increment||!runtime_sleep||!runtime_create){runtime_failed=1;return;}
 runtime_thread=runtime_create(0,0,runtime_writer,0,0,0);runtime_published=1;if(!runtime_thread){runtime_failed=1;return;}logline(L("MatM_WndProc invoked by OEM menu loop. Asynchronous USB runtime log."));
}
static void runtime_log_detach(void){if(runtime_exchange)runtime_exchange(&runtime_stop,1);}
