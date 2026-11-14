/* Deterministic OS/USB boundaries around production owner ARM code. */
#include "ce-owner.c"
static CP_CE_OWNER subject;static CP_CE_IO first,second,third,fourth;static CP_CE_FUNCS api;static OWNER_COOKIE cookie_store;
static uint32_t fault,mutex_live,event_live,thread_live,cookie_live,pin_refs,depth,joins,closes,quiesces,done_calls,run_calls,registers,violation,join_retry;
static void clear(void*p,uint32_t n){uint8_t*b=p;while(n--)*b++=0;}
static void channel(CP_CE_IO*c,uint32_t epoch){clear(c,sizeof *c);c->magic=0x4f494341;c->device=(void*)11;c->epoch=epoch;c->opened=1;c->in_pipe=(void*)901;c->out_pipe=(void*)902;c->api=api;}
static int reg(void*dev,void*callback,void*context){if(dev!=(void*)11||!callback||!context)violation=1;registers++;return fault!=7&&fault!=19;}
static void reset(void){clear(&subject,sizeof subject);clear(&api,sizeof api);api.bytes=172;api.fn[2]=(void*)reg;
 fault=mutex_live=event_live=thread_live=cookie_live=pin_refs=depth=joins=closes=quiesces=done_calls=run_calls=registers=violation=join_retry=0;channel(&first,1);channel(&second,1);channel(&third,1);channel(&fourth,1);}
int cp_ce_usbd_early(const CP_CE_FUNCS*a){return fault!=15&&a&&a->bytes==172;}
void cp_ceio_cancel(CP_CE_IO*c){if(!c->cancelled)c->cancelled=1;}
void cp_ceio_quiesce(CP_CE_IO*c){c->cancelled=2;quiesces++;}
uint32_t cp_ceio_close(CP_CE_IO*c){closes++;if(fault==9||fault==19){c->retained=1;return CPIO_RETAINED;}c->device=c->in_pipe=c->out_pipe=c->pending=0;c->retained=c->opened=0;return CPIO_OK;}
uint32_t cp_ce_usbd_detach(CP_CE_IO*c){uint32_t i;
 if(!subject.joined||!subject.worker_done||c->cancelled!=2)violation=1;
 for(i=0;i<subject.count;i++)if(subject.io[i]->cancelled!=2)violation=1;
 if(fault==10){c->retained=1;return CPIO_RETAINED;}return cp_ceio_close(c);}
void*CreateMutexW(void*a,int b,const uint16_t*c){(void)a;(void)b;(void)c;if(fault==1)return 0;mutex_live++;return (void*)10;}
void*CreateEventW(void*a,int manual,int set,const uint16_t*c){(void)a;(void)c;if(manual!=1||set)violation=1;if(fault==4)return 0;event_live++;return (void*)20;}
int EventModify(void*event,uint32_t flags){if(event!=(void*)20||flags!=3)violation=1;return fault!=8;}
void*CreateThread(void*a,uint32_t size,uint32_t(*entry)(void*),void*context,uint32_t flags,uint32_t*id){(void)a;(void)size;(void)id;if(entry!=owner_worker||context!=&subject||flags)violation=1;if(fault==6)return 0;thread_live++;return (void*)30;}
uint32_t WaitForSingleObject(void*handle,uint32_t timeout){uint32_t i;(void)timeout;
 if(handle==(void*)10){if(fault==16)return 258;if(fault==18&&join_retry++==0)return 0xffffffffu;depth++;return 0;}
 if(handle==(void*)20)return 0;
 if(handle==(void*)30){joins++;if(!subject.stop)violation=1;
  if(subject.state==CP_OWNER_REMOVING)for(i=0;i<subject.count;i++)if(subject.io[i]->cancelled!=2)violation=1;
  if(fault==17&&join_retry++==0)return 0xffffffffu;subject.worker_done=1;return 0;
 }
 violation=1;return 0xffffffffu;
}
int ReleaseMutex(void*mutex){if(mutex!=(void*)10||!depth)violation=1;else depth--;return 1;}
int CloseHandle(void*handle){
 if(handle==(void*)10){if(!mutex_live)violation=1;mutex_live--;return 1;}
 if(handle==(void*)20){if(fault==12)return 0;if(!event_live)violation=1;event_live--;return 1;}
 if(handle==(void*)30){if(fault==11)return 0;if(!thread_live||!subject.joined)violation=1;thread_live--;return 1;}
 violation=1;return 0;
}
uint32_t GetModuleFileNameW(void*module,uint16_t*out,uint32_t max){if(module!=(void*)44||max!=260)violation=1;if(fault==2)return 0;out[0]='a';out[1]=0;return 1;}
void*LoadLibraryW(const uint16_t*path){if(path[0]!='a')violation=1;if(fault==3)return 0;pin_refs++;return (void*)77;}
int FreeLibrary(void*pin){if(pin!=(void*)77||!pin_refs)violation=1;if(fault==14)return 0;pin_refs--;return 1;}
void*LocalAlloc(uint32_t flags,uint32_t size){if(flags||size!=sizeof(OWNER_COOKIE)||cookie_live)violation=1;if(fault==5)return 0;cookie_live++;return &cookie_store;}
void*LocalFree(void*cookie){if(cookie!=&cookie_store||!cookie_live)violation=1;if(fault==13)return cookie;cookie_live--;return 0;}
int32_t InterlockedCompareExchange(volatile int32_t*p,int32_t value,int32_t expected){int32_t old=*p;if(old==expected)*p=value;return old;}
int32_t InterlockedExchange(volatile int32_t*p,int32_t value){int32_t old=*p;*p=value;return old;}
void Sleep(uint32_t n){(void)n;}
static uint32_t work(CP_CE_OWNER*c,void*user){if(c!=&subject||user!=(void*)88)violation=1;run_calls++;return 42;}
static void finished(CP_CE_OWNER*c,void*user){if(c!=&subject||user!=(void*)88||!subject.joined||!subject.pin||!subject.worker_done)violation=1;if(subject.state==CP_OWNER_CLOSED&&(subject.worker||subject.gate))violation=1;done_calls++;}
static uint32_t start(uint32_t epoch,uint32_t count){CP_CE_IO*channels[]={&first,&second,&third,&fourth};return cp_ce_owner_start(&subject,(void*)11,&api,(void*)44,epoch,channels,count,work,finished,(void*)88);}
static int clean(void){return !violation&&!event_live&&!thread_live&&!cookie_live&&!pin_refs&&!depth;}
#define CHECK(x) do{if(!(x))return 0x80000000u|__LINE__;}while(0)
#define PASS(n) result|=1u<<(n)
uint32_t Run(void){uint32_t result=0,i;CP_CE_IO*channels[2];
 reset();fault=15;CHECK(start(1,1)==CP_OWNER_INVALID&&subject.magic==0&&first.device==(void*)11);PASS(0);
 reset();CHECK(start(1,4)==0&&subject.state==CP_OWNER_ACTIVE&&pin_refs==1&&registers==1&&thread_live==1);CHECK(owner_remove(&subject,1)==1&&subject.state==CP_OWNER_CLOSED&&done_calls==1&&quiesces==4&&closes==4&&clean());CHECK(cp_ce_owner_dispose(&subject)==0&&mutex_live==0);PASS(1);
 reset();CHECK(start(1,1)==0);CHECK(owner_worker(&subject)==0&&run_calls==1&&subject.worker_done&&subject.worker_result==42);CHECK(owner_remove(&subject,1)==1&&clean());PASS(2);
 reset();CHECK(start(1,1)==0);CHECK(cp_ce_owner_request_stop(&subject,2)==CP_OWNER_INVALID&&!subject.stop);fault=16;CHECK(cp_ce_owner_request_stop(&subject,1)==CP_OWNER_BUSY&&!subject.stop);fault=0;CHECK(cp_ce_owner_request_stop(&subject,1)==0&&subject.stop&&first.cancelled==1);CHECK(owner_remove(&subject,1)==1&&first.cancelled==2&&clean());PASS(3);
 reset();CHECK(start(1,1)==0&&owner_remove(&subject,1)==1);channel(&first,2);CHECK(start(2,1)==0);CHECK(owner_remove(&subject,1)==0&&subject.state==CP_OWNER_ACTIVE&&!subject.stop&&pin_refs==1);CHECK(cp_ce_owner_request_stop(&subject,1)==CP_OWNER_INVALID);CHECK(owner_remove(&subject,2)==1&&clean());channel(&first,1);CHECK(start(1,1)==CP_OWNER_BUSY&&first.device==(void*)11&&subject.state==CP_OWNER_CLOSED);PASS(4);
 reset();fault=1;CHECK(start(1,1)==CP_OWNER_IO&&subject.epoch==0&&first.device==(void*)11&&!mutex_live&&!pin_refs);PASS(5);
 for(i=2;i<=7;i++){reset();fault=i;CHECK(start(1,1)==CP_OWNER_IO&&subject.state==CP_OWNER_CLOSED&&subject.epoch==1&&first.device==0&&clean());CHECK(cp_ce_owner_dispose(&subject)==0&&!mutex_live);}PASS(6);
 reset();fault=8;CHECK(start(1,1)==0&&subject.state==CP_OWNER_ACTIVE&&subject.stop&&subject.error==CP_OWNER_IO);fault=0;CHECK(owner_remove(&subject,1)==1&&clean());PASS(7);
 reset();fault=19;CHECK(start(1,1)==CP_OWNER_RETAINED&&subject.state==CP_OWNER_HELD&&pin_refs==1&&first.retained&&!event_live&&!thread_live&&!cookie_live);
 reset();CHECK(start(1,1)==0);fault=10;CHECK(owner_remove(&subject,1)==1&&subject.state==CP_OWNER_HELD&&pin_refs==1&&first.retained);CHECK(cp_ce_owner_dispose(&subject)==CP_OWNER_BUSY);channel(&first,2);CHECK(start(2,1)==CP_OWNER_BUSY);PASS(8);
 for(i=11;i<=14;i++){reset();CHECK(start(1,1)==0);fault=i;CHECK(owner_remove(&subject,1)==1&&subject.state==CP_OWNER_HELD&&subject.error==CP_OWNER_RETAINED&&pin_refs==1&&!violation);CHECK(cp_ce_owner_dispose(&subject)==CP_OWNER_BUSY);}PASS(9);
 reset();CHECK(start(1,1)==0);fault=17;CHECK(owner_remove(&subject,1)==1&&joins==2&&clean()&&subject.error==CP_OWNER_IO);PASS(10);
 reset();CHECK(start(1,1)==0);fault=18;join_retry=0;CHECK(owner_remove(&subject,1)==1&&join_retry>=2&&clean());PASS(11);
 reset();CHECK(start(1,1)==0);CHECK(cp_ce_owner_dispose(&subject)==CP_OWNER_BUSY);CHECK(owner_notify(subject.cookie,7,0,0,0,0)==0&&subject.notifications==0);CHECK(owner_remove(&subject,1)==1);CHECK(owner_remove(&subject,1)==0&&subject.notifications==1&&clean());PASS(12);
 reset();channels[0]=&first;channels[1]=&first;CHECK(cp_ce_owner_start(&subject,(void*)11,&api,(void*)44,1,channels,2,work,finished,(void*)88)==CP_OWNER_INVALID);channels[0]=(CP_CE_IO*)&subject;CHECK(cp_ce_owner_start(&subject,(void*)11,&api,(void*)44,1,channels,1,work,finished,(void*)88)==CP_OWNER_INVALID);CHECK(start(1,5)==CP_OWNER_INVALID);first.pending=(void*)123;CHECK(start(1,1)==CP_OWNER_INVALID&&!subject.magic);first.pending=0;first.epoch=2;CHECK(start(1,1)==CP_OWNER_INVALID&&!subject.magic);PASS(13);
 return result;
}
