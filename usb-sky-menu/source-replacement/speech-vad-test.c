/* Emulator-only, disposable CE RAM. Never deploy this executable to the car. */
#include "runtime/speech-store-ce.c"
#include "runtime/speech-vad-store-ce.c"
#include "runtime/speech-vad.c"
#include "runtime/owners.c"
#define VW(s) ((const unsigned short*)L##s)
extern void*CreateMutexW(void*,int,const unsigned short*);
extern GM_U32 SetFilePointer(void*,int,int*,GM_U32);
extern void ExitThread(GM_U32);
static GM_SPEECH_VAD vad;
static GM_SPEECH_ASSETS assets;
static GM_U8 input[5000],original[2]={9,8};
static GM_U32 checks,stage;
static int equal(const void*a,const void*b,GM_U32 n){GM_U32 i;for(i=0;i<n;i++)if(((const GM_U8*)a)[i]!=((const GM_U8*)b)[i])return 0;return 1;}
static void number(unsigned short*t,GM_U32*n,GM_U32 v){unsigned short d[12];GM_U32 k=0;do{d[k++]='0'+v%10;v/=10;}while(v);while(k)t[(*n)++]=d[--k];}
static void finish(int ok){unsigned short t[160];const unsigned short*p=ok?VW("PASS VAD native store"):VW("FAIL VAD native store");GM_U32 n=0,w=0;void*f;
 t[n++]=0xfeff;while(*p)t[n++]=*p++;t[n++]=' ';t[n++]='T';number(t,&n,checks);t[n++]=' ';t[n++]='S';number(t,&n,stage);t[n++]=' ';t[n++]='E';number(t,&n,gm_store_ce_context.last_error);t[n++]=' ';t[n++]='K';number(t,&n,gm_store_ce_owner.error);
 f=CreateFileW(VW("\\DiskB\\vad-result.txt"),0x40000000u,0,0,2,0x80,0);if(f!=(void*)0xffffffffu){WriteFile(f,t,n*2,&w,0);FlushFileBuffers(f);CloseHandle(f);}
}
#define CHECK(s,c) do{stage=(s);if(!(c))goto failed;checks++;}while(0)
void CollectorEntry(void){GM_U32 i,n=0,bytes=0,valid=0,got=0,h=0;void*p=0,*borrow=0,*voice;char normalized[33],base[18],name[48];unsigned short path[260];
 if(GetFileAttributesW(VW("\\DiskB\\GM-VAD-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(8);return;}
 CHECK(1,GetFileAttributesW(VW("\\DiskA3"))==0xffffffffu&&GetFileAttributesW(VW("\\DiskA"))==0xffffffffu);
 voice=CreateMutexW(0,0,VW("Voice_Handler"));CHECK(2,voice&&GetLastError()!=183&&gm_factory_owners_absent());
 CHECK(3,CreateDirectoryW(VW("\\DiskA3"),0)&&CreateDirectoryW(VW("\\DiskA3\\GMarket-replacement-v1"),0));
 CHECK(4,gm_speech_store_ce_begin()==GM_OK);
 CHECK(5,gm_speech_store_ce_load_tags(&p,&n)==GM_UNAVAILABLE&&!p&&!n);
 for(i=0;i<sizeof input;i++)input[i]=(i*17+9)&255;
 assets.phase=GM_ASSETS_READY;assets.items[3].data=original;assets.items[3].bytes=2;
 gm_speech_vad_init(&vad);CHECK(6,gm_speech_vad_bind(&vad,&assets,&gm_speech_vad_ce_api,7)==GM_OK&&vad.table[0]==40&&vad.table[1]==(GM_U32)&vad);
 CHECK(7,((GM_U32(*)(void*,void**,GM_U32*,GM_U32*))vad.table[2])(&vad,&borrow,&bytes,&valid)==0&&valid==1&&bytes==2&&equal(borrow,original,2)&&borrow!=original);
 CHECK(8,((GM_U32(*)(void*,GM_U32,GM_U32,const void*,GM_U32))vad.table[4])(&vad,99,0,input,5000)==0&&vad.tags_bytes==5002);
 CHECK(9,bytes==2&&equal(borrow,original,2));
 CHECK(10,gm_speech_store_ce_load_tags(&p,&n)==GM_OK&&n==5002&&equal(p,original,2)&&equal((GM_U8*)p+2,input,5000));
 CHECK(11,gm_store_ce_release(p)==GM_OK);p=0;n=0;
 CHECK(12,((GM_U32(*)(void*,void*))vad.table[3])(&vad,borrow)==0&&!vad.borrowed);borrow=0;
 CHECK(13,((GM_U32(*)(void*,GM_U32,GM_U32,const void*,GM_U32))vad.table[4])(&vad,99,1,input,12)==0&&vad.tags_bytes==12);
 CHECK(14,gm_speech_store_ce_load_tags(&p,&n)==GM_OK&&n==12&&equal(p,input,12));
 CHECK(15,gm_store_ce_release(p)==GM_OK);p=0;n=0;
 CHECK(16,((GM_U32(*)(void*,GM_U32,GM_U32,const void*,GM_U32))vad.table[4])(&vad,99,0,input,5000)==0&&vad.tags_bytes==5012);
 CHECK(17,((GM_U32(*)(void*,const char*))vad.table[5])(&vad,"+1 23-4,5_6.7\t8\n9\r0")==0);
 CHECK(18,gm_speech_vad_number(&vad,8,normalized)==GM_REJECTED&&vad.number_pending);
 CHECK(19,gm_speech_vad_number(&vad,7,normalized)==GM_OK&&equal(normalized,"+1234567890",12)&&!vad.number_pending);
 CHECK(20,((GM_U32(*)(void*,void**,GM_U32*,GM_U32*))vad.table[2])(&vad,&borrow,&bytes,&valid)==0&&valid==1&&bytes==5012);
 gm_speech_vad_revoke(&vad);
 CHECK(21,gm_speech_vad_clear(&vad)==GM_BUSY);
 CHECK(22,((GM_U32(*)(void*,void*))vad.table[3])(&vad,borrow)==0);borrow=0;
 CHECK(23,gm_speech_vad_clear(&vad)==GM_OK&&!vad.pending&&!vad.tags_owned);
 /* Fresh VAD owner adopts a separately loaded private revision as its asset. */
 CHECK(24,gm_speech_store_ce_load_tags(&p,&n)==GM_OK&&n==5012&&equal(p,input,12)&&equal((GM_U8*)p+12,input,5000));
 assets.items[3].data=p;assets.items[3].bytes=n;gm_speech_vad_init(&vad);
 CHECK(25,gm_speech_vad_bind(&vad,&assets,&gm_speech_vad_ce_api,8)==GM_OK);
 CHECK(26,((GM_U32(*)(void*,void**,GM_U32*,GM_U32*))vad.table[2])(&vad,&borrow,&bytes,&valid)==0&&valid==1&&bytes==5012&&borrow!=p&&equal(borrow,p,n));
 CHECK(27,((GM_U32(*)(void*,void*))vad.table[3])(&vad,borrow)==0);borrow=0;
 CHECK(28,((GM_U32(*)(void*,const char*))vad.table[5])(&vad,"555-0100")==0);
 gm_speech_vad_revoke(&vad);
 CHECK(29,gm_speech_vad_number(&vad,8,normalized)==GM_REJECTED&&!vad.number_pending);
 CHECK(30,gm_speech_vad_clear(&vad)==GM_OK&&equal(p,input,12)&&equal(original,"\x09\x08",2));
 CHECK(31,gm_store_ce_release(p)==GM_OK);p=0;n=0;assets.items[3].data=0;assets.items[3].bytes=0;
 /* An interrupted later stage must not mask the last committed tag revision. */
 gm_store_prefix("/vad/tags",9,base);gm_store_name(name,base,4,".stage");
 CHECK(32,gm_store_ce_open(&gm_store_ce_context,name,1,&h)==GM_OK);
 CHECK(33,gm_store_ce_write(&gm_store_ce_context,h,input,1,&got)==GM_OK&&got==1&&gm_store_ce_close(&gm_store_ce_context,h)==GM_OK);
 CHECK(34,gm_speech_store_ce_load_tags(&p,&n)==GM_OK&&n==5012&&equal(p,input,12)&&equal((GM_U8*)p+12,input,5000));
 CHECK(35,gm_store_ce_release(p)==GM_OK);p=0;n=0;
 /* Corrupt the latest published disposable record; forbid silent fallback. */
 CHECK(36,gm_store_ce_path(gm_store_ce_owner.final,path));
 {void*f=CreateFileW(path,0x40000000u,0,0,3,0x80,0);GM_U8 broken=0;CHECK(37,f!=(void*)0xffffffffu);
 CHECK(38,SetFilePointer(f,0,0,0)==0&&WriteFile(f,&broken,1,&got,0)&&got==1&&FlushFileBuffers(f)&&CloseHandle(f));}
 CHECK(39,gm_speech_store_ce_load_tags(&p,&n)==GM_REJECTED&&!p);
 CHECK(40,gm_store_ce_tags_save(input,8)==GM_REJECTED&&!gm_store_ce_owner.handle&&!gm_store_ce_owner.unknown);
 CHECK(41,!vad.borrowed&&!vad.pending&&!vad.tags&&!gm_store_ce_context.enumeration&&gm_factory_owners_absent());
 stage=0;finish(checks==41);CloseHandle(voice);ExitThread(0);return;
failed:finish(0);ExitThread(8);
}
