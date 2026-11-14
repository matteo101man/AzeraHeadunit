/* Private original-ROM fixture. Never deploy this executable to a headunit. */
#include "runtime/speech-assets-ce.c"
#include "runtime/owners.c"
#include "speech-assets-fixtures.h"
#define AW(s) ((const unsigned short*)L##s)
extern GM_U32 GetFileAttributesW(const unsigned short*);
extern int CreateDirectoryW(const unsigned short*,void*);
extern int CopyFileW(const unsigned short*,const unsigned short*,int);
extern int DeleteFileW(const unsigned short*);
extern int WriteFile(void*,const void*,GM_U32,GM_U32*,void*);
extern int FlushFileBuffers(void*);
extern void ExitThread(GM_U32);
static GM_SPEECH_ASSETS assets;
static GM_U32 checks,stage,native_error;
static GM_U32 crc(const void*p,GM_U32 n){const GM_U8*b=p;GM_U32 c=0xffffffffu,i;while(n--){c^=*b++;for(i=0;i<8;i++)c=(c>>1)^((c&1)?0xedb88320u:0);}return ~c;}
static void number(unsigned short*t,GM_U32*n,GM_U32 v){unsigned short d[12];GM_U32 k=0;do{d[k++]='0'+v%10;v/=10;}while(v);while(k)t[(*n)++]=d[--k];}
static void finish(int ok){unsigned short t[160];const unsigned short*p=ok?AW("PASS speech assets native"):AW("FAIL speech assets native");GM_U32 n=0,w=0;void*f;
 t[n++]=0xfeff;while(*p)t[n++]=*p++;t[n++]=' ';t[n++]='T';number(t,&n,checks);t[n++]=' ';t[n++]='S';number(t,&n,stage);t[n++]=' ';t[n++]='E';number(t,&n,assets.error);t[n++]=' ';t[n++]='K';number(t,&n,assets.phase);t[n++]=' ';t[n++]='A';number(t,&n,assets.cause_error);
 t[n++]=' ';t[n++]='G';number(t,&n,native_error);
 f=CreateFileW(AW("\\DiskB\\assets-result.txt"),0x40000000u,0,0,2,0x80,0);if(f!=(void*)0xffffffffu){WriteFile(f,t,n*2,&w,0);FlushFileBuffers(f);CloseHandle(f);}
}
static int dirs(const unsigned short*p){unsigned short s[260];GM_U32 i;for(i=0;p[i]&&i<259;i++){s[i]=p[i];if(i&&s[i]=='\\'){s[i]=0;if(GetFileAttributesW(s)==0xffffffffu&&!CreateDirectoryW(s,0))return 0;s[i]='\\';}}return p[i]==0;}
static int stage_original(GM_U32 language,GM_U32 slot){unsigned short src[260];const unsigned short*d=gm_speech_asset_path(language,slot),*prefix=AW("\\DiskB\\fixtures\\"),*base=d;GM_U32 i=0;const unsigned short*p=d;
 while(*p){if(*p=='\\')base=p+1;p++;}while(*prefix)src[i++]=*prefix++;while(*base&&i<259)src[i++]=*base++;src[i]=0;
 return !*base&&GetFileAttributesW(d)==0xffffffffu&&dirs(d)&&CopyFileW(src,d,1);
}
static int optional_files(void){GM_U32 i,w;void*f;const GM_U8 b[7]={1,2,3,4,5,6,7};for(i=0;i<6;i++)if(i!=1&&i!=2){const unsigned short*p=gm_speech_asset_path(1,i);
 stage=40+i*6;if(GetFileAttributesW(p)!=0xffffffffu||!dirs(p))goto bad;
 stage++;f=CreateFileW(p,0x40000000u,0,0,1,0x80,0);if(f==(void*)0xffffffffu)goto bad;
 stage++;w=0;if(!WriteFile(f,b,7,&w,0)||w!=7)goto bad;
 stage++;if(!FlushFileBuffers(f))goto bad;
 stage++;if(!CloseHandle(f))goto bad;
 }return 1;
bad:native_error=GetLastError();return 0;}
void CollectorEntry(void){GM_U32 l,i,mode;GM_U8 b[7]={1,2,3,4,5,6,7};
 if(GetFileAttributesW(AW("\\DiskB\\GM-ASSETS-EMULATOR-ONLY.marker"))==0xffffffffu){ExitThread(8);return;}
 stage=1;if(!gm_factory_owners_absent())goto failed;checks++;
 /* Refuse existing factory-shaped files before staging disposable RAM fixtures. */
 stage=2;for(l=1;l<=3;l++)for(i=0;i<6;i++)if(GetFileAttributesW(gm_speech_asset_path(l,i))!=0xffffffffu)goto failed;checks++;
 stage=3;checks++;
 gm_speech_assets_init(&assets);
 for(mode=0;mode<2;mode++){
  if(mode){stage=4;if(!optional_files())goto failed;checks++;}
  for(l=1;l<=3;l++){
   stage=3;for(i=1;i<=2;i++)if(!stage_original(l,i))goto failed;
   stage=5;if(gm_speech_assets_load(&assets,&gm_speech_assets_ce_api,l)!=GM_OK)goto failed;checks++;
   stage=6;for(i=0;i<6;i++){
    if(i==1||i==2){if(assets.items[i].bytes!=gm_asset_expected[l-1][i-1][0]||crc(assets.items[i].data,assets.items[i].bytes)!=gm_asset_expected[l-1][i-1][1])goto failed;}
    else if(mode){if(assets.items[i].bytes!=7||crc(assets.items[i].data,7)!=crc(b,7))goto failed;}
    else if(!assets.items[i].missing||assets.items[i].data||assets.items[i].bytes)goto failed;
    checks++;
   }
   stage=7;if(gm_speech_assets_pin(&assets)!=GM_OK||gm_speech_assets_clear(&assets)!=GM_BUSY||gm_speech_assets_load(&assets,&gm_speech_assets_ce_api,l)!=GM_BUSY)goto failed;checks++;
   stage=8;if(gm_speech_assets_unpin(&assets)!=GM_OK||gm_speech_assets_clear(&assets)!=GM_OK||assets.file||assets.phase!=GM_ASSETS_EMPTY)goto failed;checks++;
   /* Limit RAM object-store use; delete only this round's verified fixtures. */
   for(i=1;i<=2;i++)if(!DeleteFileW(gm_speech_asset_path(l,i)))goto failed;
  }
 }
 stage=9;if(GetFileAttributesW(gm_speech_asset_path(1,1))!=0xffffffffu)goto failed;checks++;
 if(gm_speech_assets_load(&assets,&gm_speech_assets_ce_api,1)!=GM_REJECTED||assets.phase!=GM_ASSETS_FAILED||assets.error!=2||!assets.items[0].data||gm_speech_assets_pin(&assets)!=GM_UNAVAILABLE)goto failed;checks++;
 stage=10;if(gm_speech_assets_clear(&assets)!=GM_OK||assets.file||assets.items[0].data||assets.cause_error!=2)goto failed;checks++;
 stage=0;finish(checks==61&&gm_factory_owners_absent());ExitThread(0);return;
failed:finish(0);ExitThread(8);
}
