/* Private fixed-root provider. Bind once in the exclusive speech worker. */
#include "speech-store.c"
#include "speech-services.h"
extern void*CreateFileW(const unsigned short*,GM_U32,GM_U32,void*,GM_U32,GM_U32,void*);
extern int ReadFile(void*,void*,GM_U32,GM_U32*,void*);
extern int WriteFile(void*,const void*,GM_U32,GM_U32*,void*);
extern int FlushFileBuffers(void*);
extern int CloseHandle(void*);
extern int MoveFileW(const unsigned short*,const unsigned short*);
extern int CreateDirectoryW(const unsigned short*,void*);
extern GM_U32 GetFileAttributesW(const unsigned short*);
extern GM_U32 GetLastError(void);
extern void*FindFirstFileW(const unsigned short*,void*);
extern int FindNextFileW(void*,void*);
extern int FindClose(void*);
extern void*LocalAlloc(GM_U32,GM_U32);
extern void*LocalFree(void*);
static const unsigned short gm_store_ce_root[]=L"\\DiskA3\\GMarket-replacement-v1\\SpeechStore-v1";
typedef struct {GM_U32 last_error;void*enumeration;} GM_STORE_CE_CONTEXT;
static GM_SPEECH_STORE gm_store_ce_owner;
static GM_STORE_CE_CONTEXT gm_store_ce_context;
static GM_U32 gm_store_ce_bound;
static GM_U32 gm_store_ce_error(void){gm_store_ce_context.last_error=GetLastError();if(!gm_store_ce_context.last_error)gm_store_ce_context.last_error=13;return GM_REJECTED;}
static int gm_store_ce_path(const char*name,unsigned short*out){GM_U32 i=0,j=0;while(gm_store_ce_root[i]){out[i]=gm_store_ce_root[i];i++;}out[i++]='\\';while(name[j]&&j<47){char c=name[j++];if(!((c>='0'&&c<='9')||(c>='A'&&c<='F')||c=='-'||c=='.'||c=='*'||(c>='a'&&c<='z')))return 0;out[i++]=c;}if(name[j])return 0;out[i]=0;return 1;}
static GM_U32 gm_store_ce_scan(void*ctx,const char*base,GM_U32*last,GM_U32*any){
 unsigned short path[260];GM_U8 entry[600] __attribute__((aligned(8)));char pattern[20];GM_U32 i,j,g,count=0,e=GM_OK;void*h;GM_STORE_CE_CONTEXT*c=ctx;
 *last=*any=0;for(i=0;i<17;i++)pattern[i]=base[i];pattern[17]='*';pattern[18]=0;if(!gm_store_ce_path(pattern,path))return GM_INVALID;
 h=FindFirstFileW(path,entry);if(h==(void*)0xffffffffu){GM_U32 err=GetLastError();if(err==2||err==18)return GM_OK;return gm_store_ce_error();}if(!h){c->enumeration=h;return GM_UNKNOWN;}c->enumeration=h;
 do{const unsigned short*n=(const void*)(entry+40);GM_U32 attr=*(GM_U32*)entry;if(++count>4096||attr&16){e=GM_REJECTED;break;}
  for(i=0;i<17;i++)if(n[i]!=(unsigned short)base[i])break;if(i!=17){e=GM_REJECTED;break;}
  g=0;for(i=17;i<25;i++){j=n[i];if(j>='0'&&j<='9')j-='0';else if(j>='A'&&j<='F')j=j-'A'+10;else break;g=(g<<4)|j;}if(i!=25||!g){e=GM_REJECTED;break;}
  if(n[25]=='.'&&n[26]=='b'&&n[27]=='i'&&n[28]=='n'&&!n[29]){if(g>*last)*last=g;}
  else if(!(n[25]=='.'&&n[26]=='s'&&n[27]=='t'&&n[28]=='a'&&n[29]=='g'&&n[30]=='e'&&!n[31])){e=GM_REJECTED;break;}
  if(g>*any)*any=g;
 }while(FindNextFileW(h,entry));
 if(!e&&GetLastError()!=18)e=gm_store_ce_error();
 if(!FindClose(h))return GM_UNKNOWN;c->enumeration=0;return e;
}
/* Bound retained revisions and interrupted stages across the whole namespace. */
static GM_U32 gm_store_ce_reserve(void*ctx,GM_U32 bytes){unsigned short path[260];GM_U8 entry[600] __attribute__((aligned(8)));GM_U32 total=0,count=0,e=GM_OK,i,j,n,rounded;void*h;GM_STORE_CE_CONTEXT*c=ctx;
 if(bytes>GM_STORE_BUDGET-4095)return GM_REJECTED;bytes=(bytes+4095)&~4095u;
 if(!gm_store_ce_path("*",path))return GM_INVALID;h=FindFirstFileW(path,entry);
 if(h==(void*)0xffffffffu){GM_U32 err=GetLastError();return err==2||err==18?GM_OK:gm_store_ce_error();}if(!h)return GM_UNKNOWN;c->enumeration=h;
 do{const unsigned short*name=(const void*)(entry+40);
  if(name[0]=='.'&&(!name[1]||(name[1]=='.'&&!name[2])))continue;
  if(++count>=4096||(*(GM_U32*)entry&16)||*(GM_U32*)(entry+28)){e=GM_REJECTED;break;}
  for(i=0;i<25;i++){j=name[i];if(i==16){if(j!='-')break;}else if(!((j>='0'&&j<='9')||(j>='A'&&j<='F')))break;}
  if(i!=25||!((name[25]=='.'&&name[26]=='b'&&name[27]=='i'&&name[28]=='n'&&!name[29])||(name[25]=='.'&&name[26]=='s'&&name[27]=='t'&&name[28]=='a'&&name[29]=='g'&&name[30]=='e'&&!name[31]))){e=GM_REJECTED;break;}
  n=*(GM_U32*)(entry+32);if(n>GM_STORE_BUDGET-4095){e=GM_REJECTED;break;}rounded=(n+4095)&~4095u;
  if(rounded>GM_STORE_BUDGET-total){e=GM_REJECTED;break;}total+=rounded;
 }while(FindNextFileW(h,entry));
 if(!e&&GetLastError()!=18)e=gm_store_ce_error();if(!FindClose(h))return GM_UNKNOWN;c->enumeration=0;
 if(!e&&bytes>GM_STORE_BUDGET-total)e=GM_REJECTED;return e;
}
static GM_U32 gm_store_ce_open(void*ctx,const char*name,GM_U32 write,GM_U32*out){unsigned short path[260];void*h;(void)ctx;*out=0;if(!gm_store_ce_path(name,path))return GM_INVALID;h=CreateFileW(path,write?0x40000000u:0x80000000u,write?0:1,0,write?1:3,0x80,0);if(h==(void*)0xffffffffu)return gm_store_ce_error();if(!h)return GM_UNKNOWN;*out=(GM_U32)h;return GM_OK;}
static GM_U32 gm_store_ce_read(void*c,GM_U32 h,void*p,GM_U32 n,GM_U32*got){(void)c;return ReadFile((void*)h,p,n,got,0)?GM_OK:gm_store_ce_error();}
static GM_U32 gm_store_ce_write(void*c,GM_U32 h,const void*p,GM_U32 n,GM_U32*got){(void)c;return WriteFile((void*)h,p,n,got,0)?GM_OK:gm_store_ce_error();}
static GM_U32 gm_store_ce_flush(void*c,GM_U32 h){(void)c;return FlushFileBuffers((void*)h)?GM_OK:gm_store_ce_error();}
static GM_U32 gm_store_ce_close(void*c,GM_U32 h){(void)c;return CloseHandle((void*)h)?GM_OK:gm_store_ce_error();}
static GM_U32 gm_store_ce_publish(void*c,const char*a,const char*b){unsigned short from[260],to[260];(void)c;if(!gm_store_ce_path(a,from)||!gm_store_ce_path(b,to))return GM_INVALID;return MoveFileW(from,to)?GM_OK:gm_store_ce_error();}
static void*gm_store_ce_allocate(GM_U32 n){return LocalAlloc(0,n);}
static GM_U32 gm_store_ce_release(void*p){return LocalFree(p)?GM_UNKNOWN:GM_OK;}
static const GM_SPEECH_STORE_API gm_store_ce_api={&gm_store_ce_context,gm_store_ce_scan,gm_store_ce_reserve,gm_store_ce_open,gm_store_ce_read,gm_store_ce_write,gm_store_ce_flush,gm_store_ce_close,gm_store_ce_publish,gm_store_ce_allocate};
static GM_U32 gm_store_ce_profile(GM_U32 slot,const void*p,GM_U32 n){if(!gm_store_ce_bound)return GM_UNAVAILABLE;if(slot>1)return GM_INVALID;return gm_speech_store_save(&gm_store_ce_owner,slot?"/profile/DSM":"/profile/user",p,n);}
static int gm_store_ce_cache_key(const char*k,char*out){GM_U32 i=0;const char*prefix="/cache";if(!k||(*k!='/'&&*k!='\\'))return 0;while(prefix[i]){out[i]=prefix[i];i++;}while(*k&&i<GM_STORE_KEY-1){char c=*k++;if(c<32||c>=127)return 0;out[i++]=c;}if(*k)return 0;out[i]=0;return 1;}
static GM_U32 gm_store_ce_cache_load(const char*k,void**p,GM_U32*n){char key[GM_STORE_KEY];if(!gm_store_ce_bound)return GM_UNAVAILABLE;if(!gm_store_ce_cache_key(k,key))return GM_INVALID;return gm_speech_store_load(&gm_store_ce_owner,key,p,n);}
static GM_U32 gm_store_ce_cache_save(const char*k,const void*p,GM_U32 n){char key[GM_STORE_KEY];if(!gm_store_ce_bound)return GM_UNAVAILABLE;if(!gm_store_ce_cache_key(k,key))return GM_INVALID;return gm_speech_store_save(&gm_store_ce_owner,key,p,n);}
static const GM_SPEECH_SERVICE_API gm_speech_services_ce_api={gm_store_ce_allocate,gm_store_ce_release,gm_store_ce_profile,gm_store_ce_cache_load,gm_store_ce_cache_save};
static GM_U32 gm_speech_store_ce_begin(void){GM_U32 attr,err;if(gm_store_ce_bound)return GM_BUSY;attr=GetFileAttributesW(gm_store_ce_root);if(attr==0xffffffffu){err=GetLastError();if((err!=2&&err!=3)||!CreateDirectoryW(gm_store_ce_root,0))return gm_store_ce_error();}else if(!(attr&16))return GM_REJECTED;
 gm_speech_store_init(&gm_store_ce_owner);gm_store_ce_context.last_error=0;gm_store_ce_context.enumeration=0;err=gm_speech_store_begin(&gm_store_ce_owner,&gm_store_ce_api);if(!err)gm_store_ce_bound=1;return err;
}
/* Caller adopts returned profile bytes before pinning the assets for creation. */
static GM_U32 gm_speech_store_ce_load_profile(GM_U32 slot,void**p,GM_U32*n){if(!gm_store_ce_bound)return GM_UNAVAILABLE;if(slot>1)return GM_INVALID;return gm_speech_store_load(&gm_store_ce_owner,slot?"/profile/DSM":"/profile/user",p,n);}
