/* Emulator-only: disposable RAM namespace, native CE IO and service callbacks. */
#include "runtime/speech-store-ce.c"
#include "runtime/speech-services.c"
#include "runtime/owners.c"
#define SW(s) ((const unsigned short*)L##s)
extern void*CreateMutexW(void*,int,const unsigned short*);
extern GM_U32 SetFilePointer(void*,int,int*,GM_U32);
extern void ExitThread(GM_U32);
static GM_SPEECH_SERVICES services;
static GM_SPEECH_ASSETS assets;
static GM_SPEECH_STORE reader;
static GM_U8 input[5000],original[2]={9,8};
static GM_U32 checks,stage;
static int equal(const void*a,const void*b,GM_U32 n){GM_U32 i;for(i=0;i<n;i++)if(((const GM_U8*)a)[i]!=((const GM_U8*)b)[i])return 0;return 1;}
static void number(unsigned short*t,GM_U32*n,GM_U32 v){unsigned short d[12];GM_U32 k=0;do{d[k++]='0'+v%10;v/=10;}while(v);while(k)t[(*n)++]=d[--k];}
static void finish(int ok){unsigned short t[160];const unsigned short*p=ok?SW("PASS speech store native"):SW("FAIL speech store native");GM_U32 n=0,w=0;void*f;
 t[n++]=0xfeff;while(*p)t[n++]=*p++;t[n++]=' ';t[n++]='T';number(t,&n,checks);t[n++]=' ';t[n++]='S';number(t,&n,stage);t[n++]=' ';t[n++]='E';number(t,&n,gm_store_ce_context.last_error);t[n++]=' ';t[n++]='K';number(t,&n,gm_store_ce_owner.error);
 f=CreateFileW(SW("\\DiskB\\store-result.txt"),0x40000000u,0,0,2,0x80,0);if(f!=(void*)0xffffffffu){WriteFile(f,t,n*2,&w,0);FlushFileBuffers(f);CloseHandle(f);}
}
#define CHECK(s,condition) do{stage=(s);if(!(condition))goto failed;checks++;}while(0)
void CollectorEntry(void){GM_U32 i,n=0,got=0,h=0,table[7],last=0,any=0;void*p=0,*voice;char base[18],name[48];unsigned short path[260];
 if(GetFileAttributesW(SW("\\DiskB\\GM-STORE-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(8);return;}
 CHECK(1,GetFileAttributesW(SW("\\DiskA3"))==0xffffffffu&&GetFileAttributesW(SW("\\DiskA"))==0xffffffffu);
 voice=CreateMutexW(0,0,SW("Voice_Handler"));CHECK(2,voice&&GetLastError()!=183&&gm_factory_owners_absent());
 CHECK(3,CreateDirectoryW(SW("\\DiskA3"),0)&&CreateDirectoryW(SW("\\DiskA3\\GMarket-replacement-v1"),0));
 CHECK(4,gm_speech_store_ce_begin()==GM_OK);CHECK(5,gm_speech_store_ce_begin()==GM_BUSY);
 for(i=0;i<sizeof input;i++)input[i]=(i*17+9)&255;
 CHECK(6,gm_speech_store_ce_load_profile(0,&p,&n)==GM_UNAVAILABLE&&!p&&!n);
 gm_speech_services_init(&services);assets.phase=GM_ASSETS_READY;assets.items[4].data=original;assets.items[4].bytes=2;assets.items[5].data=original;assets.items[5].bytes=2;
 CHECK(7,gm_speech_services_begin(&services,&assets,&gm_speech_services_ce_api)==GM_OK);
 CHECK(8,gm_speech_services_table(&services,table)==GM_OK&&table[0]==28&&table[1]==(GM_U32)&services);
 CHECK(9,gm_service_profile(&services,55,0,input,4)==0&&services.profile_bytes[0]==6);
 CHECK(10,gm_speech_store_ce_load_profile(0,&p,&n)==GM_OK&&n==6&&equal(p,original,2)&&equal((GM_U8*)p+2,input,4));
 CHECK(11,gm_store_ce_release(p)==GM_OK);p=0;n=0;
 CHECK(12,gm_service_profile(&services,55,1,input,8)==0&&services.profile_bytes[0]==8);
 CHECK(13,gm_speech_store_ce_load_profile(0,&p,&n)==GM_OK&&n==8&&equal(p,input,8));
 CHECK(14,gm_store_ce_release(p)==GM_OK);p=0;n=0;
 CHECK(15,gm_service_dsm(&services,55,1,input,5000)==0&&services.profile_bytes[1]==5000);
 CHECK(16,gm_speech_store_ce_load_profile(1,&p,&n)==GM_OK&&n==5000&&equal(p,input,5000));
 CHECK(17,gm_store_ce_release(p)==GM_OK);p=0;n=0;
 CHECK(18,gm_service_cache_put(&services,"/DiskA/model.bin",5000,1,123,input)==0);
 CHECK(19,gm_store_ce_cache_load("/DiskA/model.bin",&p,&n)==GM_UNAVAILABLE&&!p&&!n);
 CHECK(20,gm_service_cache_put(&services,"/DiskA/model.bin",5000,0,4877,input+123)==0);
 CHECK(21,gm_service_cache_get(&services,"/DiskA/model.bin",&p)==0&&equal(p,input,5000));
 CHECK(22,gm_service_cache_get(&services,"/DiskA/model.bin",&p)==1&&equal(p,input,5000));
 CHECK(23,gm_speech_services_clear(&services)==GM_BUSY);
 CHECK(24,gm_service_cache_release(&services)==0);p=0;n=0;
 CHECK(25,gm_speech_services_clear(&services)==GM_OK);
 /* A fresh independent owner reads the same immutable records via native IO. */
 gm_speech_store_init(&reader);CHECK(26,gm_speech_store_begin(&reader,&gm_store_ce_api)==GM_OK);
 CHECK(27,gm_speech_store_load(&reader,"/profile/DSM",&p,&n)==GM_OK&&n==5000&&equal(p,input,5000));
 CHECK(28,gm_store_ce_release(p)==GM_OK);p=0;n=0;
 CHECK(29,gm_speech_store_save(&reader,"/cache/interrupted",input,4)==GM_OK);
 gm_store_prefix("/cache/interrupted",18,base);gm_store_name(name,base,2,".stage");
 CHECK(30,gm_store_ce_open(&gm_store_ce_context,name,1,&h)==GM_OK);
 CHECK(31,gm_store_ce_write(&gm_store_ce_context,h,input,1,&got)==GM_OK&&got==1&&gm_store_ce_close(&gm_store_ce_context,h)==GM_OK);
 CHECK(32,gm_speech_store_load(&reader,"/cache/interrupted",&p,&n)==GM_OK&&n==4&&equal(p,input,4));
 CHECK(33,gm_store_ce_release(p)==GM_OK);p=0;n=0;
 CHECK(34,gm_speech_store_save(&reader,"/cache/interrupted",input,8)==GM_OK&&reader.generation==3);
 CHECK(35,gm_store_ce_scan(&gm_store_ce_context,base,&last,&any)==GM_OK&&last==3&&any==3);
 CHECK(36,gm_speech_store_load(&reader,"/cache/interrupted",&p,&n)==GM_OK&&n==8&&equal(p,input,8));
 CHECK(37,gm_store_ce_release(p)==GM_OK);p=0;n=0;
 /* Corrupt the latest published test record. Never silently load version one. */
 CHECK(38,gm_store_ce_path(reader.final,path));
 {void*f=CreateFileW(path,0x40000000u,0,0,3,0x80,0);GM_U8 broken=0;CHECK(39,f!=(void*)0xffffffffu);
 CHECK(40,SetFilePointer(f,0,0,0)==0&&WriteFile(f,&broken,1,&got,0)&&got==1&&FlushFileBuffers(f)&&CloseHandle(f));}
 CHECK(41,gm_speech_store_load(&reader,"/cache/interrupted",&p,&n)==GM_REJECTED&&!p);
 CHECK(42,gm_speech_store_save(&reader,"/cache/interrupted",input,8)==GM_REJECTED&&!reader.unknown&&!reader.handle);
 CHECK(43,gm_factory_owners_absent()&&!gm_store_ce_owner.handle&&!gm_store_ce_context.enumeration);
 CHECK(44,gm_store_ce_reserve(&gm_store_ce_context,GM_STORE_BUDGET+1)==GM_REJECTED);
 CHECK(45,gm_store_ce_path("unexpected",path));
 {void*f=CreateFileW(path,0x40000000u,0,0,1,0x80,0);CHECK(46,f!=(void*)0xffffffffu&&WriteFile(f,input,1,&got,0)&&got==1&&FlushFileBuffers(f)&&CloseHandle(f));}
 CHECK(47,gm_store_ce_profile(0,input,8)==GM_REJECTED&&!gm_store_ce_owner.handle&&!gm_store_ce_owner.unknown);
 gm_store_prefix("/profile/user",13,base);
 CHECK(48,gm_store_ce_scan(&gm_store_ce_context,base,&last,&any)==GM_OK&&last==2&&any==2&&gm_speech_store_ce_load_profile(0,&p,&n)==GM_OK&&n==8&&equal(p,input,8));
 CHECK(49,gm_store_ce_release(p)==GM_OK);p=0;n=0;
 stage=0;finish(checks==49);CloseHandle(voice);ExitThread(0);return;
failed:finish(0);ExitThread(8);
}
