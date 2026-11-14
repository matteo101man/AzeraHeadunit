/* Private worker file ownership. No original file is written. */
#include "speech-assets.c"
extern void*CreateFileW(const unsigned short*,GM_U32,GM_U32,void*,GM_U32,GM_U32,void*);
extern GM_U32 GetFileSize(void*,GM_U32*);
extern int ReadFile(void*,void*,GM_U32,GM_U32*,void*);
extern int CloseHandle(void*);
extern GM_U32 GetLastError(void);
extern void*LocalAlloc(GM_U32,GM_U32);
extern void*LocalFree(void*);
static GM_U32 gm_asset_ce_error(void){GM_U32 e=GetLastError();return e?e:13;}
static GM_U32 gm_asset_ce_open(const unsigned short*p,GM_U32*h){void*f=CreateFileW(p,0x80000000u,1,0,3,0x80,0);if(f==(void*)0xffffffffu)return gm_asset_ce_error();*h=(GM_U32)f;return 0;}
static GM_U32 gm_asset_ce_size(GM_U32 h,GM_U32*n){GM_U32 high=0,size=GetFileSize((void*)h,&high);if(size==0xffffffffu)return GetLastError()?GetLastError():223;if(high)return 223;*n=size;return 0;}
static GM_U32 gm_asset_ce_read(GM_U32 h,void*p,GM_U32 n,GM_U32*got){return ReadFile((void*)h,p,n,got,0)?0:gm_asset_ce_error();}
static GM_U32 gm_asset_ce_close(GM_U32 h){return CloseHandle((void*)h)?0:gm_asset_ce_error();}
static void*gm_asset_ce_allocate(GM_U32 n){return LocalAlloc(0,n);}
static GM_U32 gm_asset_ce_release(void*p){return LocalFree(p)?13:0;}
static const GM_SPEECH_ASSET_API gm_speech_assets_ce_api={gm_asset_ce_open,gm_asset_ce_size,gm_asset_ce_read,gm_asset_ce_close,gm_asset_ce_allocate,gm_asset_ce_release};
