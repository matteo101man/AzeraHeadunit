/* Private native exerciser for the production owner. No physical passthrough. */
#include "ce-io.c"
#include "ce-usbd-detach.c"
#include "ce-owner.c"
#include "ce-cache.c"
typedef uint32_t U32;typedef uint16_t W;typedef void*H;
#define L(s) ((const W*)L##s)
typedef struct{U32 bytes,vid,pid,release,dc,ds,dp,ic,is,ip;} SETTINGS;
extern U32 GetFileAttributesW(const W*);extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);extern int WriteFile(H,const void*,U32,U32*,void*);extern int FlushFileBuffers(H);
extern void EnterCriticalSection(void*);extern void LeaveCriticalSection(void*);
static CP_CE_OWNER owner;static CP_CE_IO io;static CP_CE_FUNCS api;static H module,keepalive;static U32 epoch,prior_clean,last_pool,ready[32],removed[32];static uint8_t output[32768];
static void save(const W*path,const U32*values){H f;U32 n;f=CreateFileW(path,0x40000000u,0,0,2,0x80,0);if(f==(H)0xffffffffu)return;WriteFile(f,values,128,&n,0);FlushFileBuffers(f);CloseHandle(f);}
static void path(W*out,const W*prefix,U32 number){while(*prefix)*out++=*prefix++;*out++=(W)('0'+number);*out++='.';*out++='b';*out++='i';*out++='n';*out=0;}
static U32 word(const void*p){const uint8_t*b=p;return b[0]|(U32)b[1]<<8|(U32)b[2]<<16|(U32)b[3]<<24;}
static void pipe_snapshot(U32*out,U32 pipe){U32 i,parent=word((void*)(pipe+12));out[0]=0x50505a41;out[1]=1;out[2]=epoch;out[3]=pipe;out[4]=word((void*)(word((void*)parent)+0x68));for(i=0;i<27;i++)out[5+i]=word((void*)(pipe+i*4));}
static void power_snapshot(U32*out,U32 pipe){U32 parent=word((void*)(pipe+12)),hardware=word((void*)(parent+0xa4)),regs=hardware?word((void*)(hardware+0x20)):0;out[0]=0x57505a41;out[1]=1;out[2]=epoch;out[3]=parent;out[4]=hardware;out[5]=regs;out[6]=regs?*(volatile uint8_t*)(regs+0x60):0;}
static void pool_snapshot_at(U32*out,U32 pool){U32 head,node,i,kind,size;out[0]=0x4d505a41;out[1]=1;out[2]=epoch;out[3]=pool;
 EnterCriticalSection((void*)(pool+0x10));
 for(kind=0;kind<2;kind++){head=word((void*)(pool+(kind?0x60:0x5c)));node=word((void*)(head+12));out[10+kind]=head;
  for(i=0;node!=head&&i<64;i++){size=word((void*)(node+8));if(!kind){out[4]+=size;if(size>out[5])out[5]=size;out[6]++;}else{out[7]+=size;out[8]++;}node=word((void*)(node+12));}
  if(node!=head)out[9]=1;
 }
 LeaveCriticalSection((void*)(pool+0x10));
}
static void pool_snapshot(U32*out,U32 pipe){U32 parent=word((void*)(pipe+12));last_pool=word((void*)(parent+0x288));pool_snapshot_at(out,last_pool);}
static H bulk(H pipe,void*callback,void*context,U32 flags,U32 length,void*buffer,U32 physical){H transfer;W name[80];U32 before[32],after[32],power[32]={0},pool[32]={0},usbd[32]={0},i,object;
 /* Read-only original-version native object diagnostics while this owner
  * holds attachment lifetime. Never inspect these pointers after removal. */
 {U32 device=word((uint8_t*)pipe+12),root=word((void*)(device+4)),hcd=word((void*)root),hub=word((void*)(hcd+0xa0));
  ready[11]=(U32)pipe;ready[12]=word(pipe);ready[13]=word((uint8_t*)pipe+0x34);ready[14]=device;ready[15]=word((void*)(device+0x9c));ready[16]=root;ready[17]=hcd;ready[18]=hub;ready[19]=hub?word((void*)hub):0;ready[20]=hub?word((void*)(ready[19]+16)):0;ready[21]=(U32)buffer;ready[22]=length;ready[23]=word((void*)(word((void*)(root+4))+0x24));
  if(hub){U32 children=word((void*)(hub+0xb0)),child=children?word((void*)children):0;ready[24]=child;
   if(child){U32 pipes=word((void*)(child+0x5c)),native_pipe=pipes?word((void*)(pipes+ready[13]*4)):0;ready[25]=word((void*)child);ready[26]=*(uint8_t*)(child+0x20);ready[27]=word((void*)(child+0x58));ready[28]=*(uint8_t*)(child+0x54);ready[29]=native_pipe;ready[30]=native_pipe?word((void*)native_pipe):0;ready[31]=native_pipe?word((void*)(ready[30]+12)):0;}
  }
 }
 pipe_snapshot(before,ready[29]);power_snapshot(power,ready[29]);pool_snapshot(pool,ready[29]);SetLastError(0);transfer=((H(*)(H,void*,void*,U32,U32,void*,U32))api.fn[28])(pipe,callback,context,flags,length,buffer,physical);ready[10]=GetLastError();pipe_snapshot(after,ready[29]);
 object=transfer?(U32)transfer:word((uint8_t*)pipe+0x14);usbd[0]=0x54555a41;usbd[1]=1;usbd[2]=epoch;usbd[3]=object;if(object)for(i=0;i<25;i++)usbd[4+i]=word((void*)(object+4*i));
 path(name,L("\\DiskB\\owner-usbd-transfer-"),epoch);save(name,usbd);path(name,L("\\DiskB\\owner-pool-before-"),epoch);save(name,pool);
 path(name,L("\\DiskB\\owner-power-before-"),epoch);save(name,power);
 path(name,L("\\DiskB\\owner-pipe-before-"),epoch);save(name,before);path(name,L("\\DiskB\\owner-pipe-after-"),epoch);save(name,after);
 ready[0]=0x524f5a41;ready[1]=1;ready[2]=epoch;ready[3]=transfer!=0;ready[4]=transfer&&!((int(*)(H))api.fn[31])(transfer);ready[5]=prior_clean;ready[6]=owner.state==CP_OWNER_ACTIVE;ready[7]=owner.worker!=0;ready[8]=owner.pin!=0;
 path(name,L("\\DiskB\\owner-ready-"),epoch);save(name,ready);return transfer;
}
static U32 run(CP_CE_OWNER*c,void*user){U32 got=0,i,result;(void)user;Sleep(100);for(i=0;i<sizeof output;i++)output[i]=0xa5;
 ready[9]=cp_ce_owner_request_stop(c,epoch+1)==CP_OWNER_INVALID&&!cp_ce_owner_stopped(c);
 result=cp_ceio_read(&io,output,sizeof output,30000,&got);removed[3]=result;removed[4]=got;return result;
}
static void done(CP_CE_OWNER*c,void*user){U32 i;W name[80];(void)user;removed[0]=0x444f5a41;removed[1]=1;removed[2]=epoch;
 removed[5]=c->state==CP_OWNER_CLOSED;removed[6]=c->joined;removed[7]=c->worker_done;removed[8]=c->worker==0;removed[9]=c->gate==0;removed[10]=c->cookie==0;removed[11]=c->device==0;removed[12]=!io.pending&&!io.in_pipe&&!io.out_pipe&&!io.device&&!io.retained&&!io.opened;removed[13]=c->notifications==1;removed[14]=c->pin!=0;removed[15]=1;
 for(i=0;i<sizeof output;i++)if(output[i]!=0xa5)removed[15]=0;removed[16]=c->error;removed[17]=c->worker_result;path(name,L("\\DiskB\\owner-removed-"),epoch);save(name,removed);
 /* Test-only broker reference in the USB host process, not the helper's
  * separate DLL data instance. Owner and USBD still hold refs during done. */
 if(epoch==3&&keepalive){FreeLibrary(keepalive);keepalive=0;}
}
int DllEntry(H instance,U32 reason,void*reserved){U32 final[32]={0x464f5a41,1},pool[32]={0};(void)reserved;
 if(reason==1)module=instance;
 if(reason==0){final[2]=epoch;final[3]=owner.state==CP_OWNER_CLOSED;final[4]=!owner.worker&&!owner.gate&&!owner.cookie&&!owner.pin&&!owner.device&&!keepalive;final[5]=cp_ce_owner_dispose(&owner)==0;final[6]=owner.mutex==0;if(last_pool){pool_snapshot_at(pool,last_pool);final[7]=pool[4];final[8]=pool[5];final[9]=pool[7];final[10]=pool[8];}save(L("\\DiskB\\owner-final.bin"),final);}return 1;
}
int USBDeviceAttach(H device,const CP_CE_FUNCS*functions,const void*iface,const W*id,int*accept,const SETTINGS*settings,U32 reserved){CP_CE_MATCH match={0x05ac,0x12af,0x7ffe,6,1,0,255,254,2,0x85,4};CP_CE_BULK_PAIR pair;CP_CE_FUNCS work;CP_CE_IO*channels[]={&io};U32 i,result;(void)id;(void)reserved;
 if(!accept)return 0;*accept=0;
 if(GetFileAttributesW(L("\\DiskB\\OWNER-LAB.marker"))==0xffffffffu||iface||!settings||settings->bytes<40||settings->vid!=0x05ac||settings->pid!=0x12af||settings->release!=0x7ffe||!functions||functions->bytes<172||!cp_ce_usbd_early(functions))return 0;
 prior_clean=!owner.pin&&!owner.gate&&!owner.worker&&!owner.cookie&&!owner.device&&(owner.state==CP_OWNER_IDLE||owner.state==CP_OWNER_CLOSED);if(!prior_clean||epoch>=3)return 0;
 if(!epoch){W path[260];U32 n=GetModuleFileNameW(module,path,260);if(!n||n>=260)return 0;keepalive=LoadLibraryW(path);if(!keepalive)return 0;}epoch++;
 for(i=0;i<sizeof api;i++)((uint8_t*)&api)[i]=((const uint8_t*)functions)[i];
 if(cp_ce_cache_bulk(((const void*(*)(H))api.fn[12])(device),&match,&pair))return 0;
 work=api;work.fn[28]=(void*)bulk;if(cp_ceio_bind(&io,device,&work,epoch)||cp_ceio_open(&io,pair.in,pair.out))return 0;
 result=cp_ce_owner_start(&owner,device,&api,module,epoch,channels,1,run,done,0);
 if(result){if(owner.epoch!=epoch)cp_ceio_close(&io);return 0;}*accept=1;return 1;
}
