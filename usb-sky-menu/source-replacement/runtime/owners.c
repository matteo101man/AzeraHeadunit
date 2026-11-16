/* Read-only ownership preflight. Driver exclusivity remains the final guard. */
typedef void* GM_OH;
typedef unsigned short GM_OW;
#define GM_OL(s) ((const GM_OW*)L##s)
extern GM_OH LoadLibraryW(const GM_OW*);
extern void* GetProcAddressW(GM_OH,const GM_OW*);
extern int FreeLibrary(GM_OH);
typedef struct {GM_U32 size,usage,pid;void*heap;GM_U32 module,threads,parent;int priority;GM_U32 flags;GM_OW exe[260];GM_U32 membase,key;} GM_OP;
static int gm_owner_eq(const GM_OW*a,const GM_OW*b){GM_OW x,y;do{x=*a++;y=*b++;if(x>='A'&&x<='Z')x+=32;if(y>='A'&&y<='Z')y+=32;if(x!=y)return 0;}while(x);return 1;}
static int gm_factory_owner_scan(int media){GM_OH lib=LoadLibraryW(GM_OL("toolhelp.dll")),snapshot;GM_OP p={0};int ok=1,next;
 GM_OH(*snap)(GM_U32,GM_U32);int(*first)(GM_OH,void*),(*more)(GM_OH,void*),(*close_snapshot)(GM_OH);
 if(!lib)return 0;snap=(void*)GetProcAddressW(lib,GM_OL("CreateToolhelp32Snapshot"));first=(void*)GetProcAddressW(lib,GM_OL("Process32First"));more=(void*)GetProcAddressW(lib,GM_OL("Process32Next"));close_snapshot=(void*)GetProcAddressW(lib,GM_OL("CloseToolhelp32Snapshot"));
 if(!snap||!first||!more||!close_snapshot){FreeLibrary(lib);return 0;}
 snapshot=snap(2,0);if(!snapshot||snapshot==(GM_OH)0xffffffffu){FreeLibrary(lib);return 0;}
 p.size=sizeof p;next=first(snapshot,&p);if(!next)ok=0;
 while(next){if(media){if(gm_owner_eq(p.exe,GM_OL("HGAMedia.exe")))ok=0;}else if(gm_owner_eq(p.exe,GM_OL("HGAMedia.exe"))||gm_owner_eq(p.exe,GM_OL("UComH_New.exe"))||gm_owner_eq(p.exe,GM_OL("UComH.exe"))||gm_owner_eq(p.exe,GM_OL("btNeoP.exe"))||gm_owner_eq(p.exe,GM_OL("HGaPcomH.exe"))||gm_owner_eq(p.exe,GM_OL("HGAVoiceHandler.exe"))||gm_owner_eq(p.exe,GM_OL("CDPCore.exe"))||gm_owner_eq(p.exe,GM_OL("XMDataHandler.exe"))||gm_owner_eq(p.exe,GM_OL("SUDataHandler.exe"))||gm_owner_eq(p.exe,GM_OL("MatWindowsCE_ha.exe")))ok=0;p.size=sizeof p;next=more(snapshot,&p);}
 close_snapshot(snapshot);FreeLibrary(lib);return ok;
}
/* Standalone: G Market owns MIM1:, so every factory owner must be absent. */
static int gm_factory_owners_absent(void){return gm_factory_owner_scan(0);}
/* Media mode (PATH_Av seat): UComH keeps MIM1: and supervises HGaPcomH/btNeoP,
 * voice, CDPCore and the XM/Sirius handlers, so those are expected. Only a
 * second Media endpoint (the factory HGAMedia.exe) is refused. */
static int gm_factory_media_absent(void){return gm_factory_owner_scan(1);}
