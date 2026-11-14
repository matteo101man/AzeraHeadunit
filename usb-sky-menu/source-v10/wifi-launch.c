/* Helper runs separately so driver enumeration cannot block the media UI. */
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern U32 GetFileAttributesW(const W*);
static void wifi_launch(void){
 U32 pi[4]={0,0,0,0};const W *path=L("\\DiskB\\AzeraSkyMenu-v10\\AzeraWifiCheck.exe");
 if(GetFileAttributesW(path)==0xffffffffu){controller_status=L("Wi-Fi helper missing: keep v5 folder on USB.");return;}
 if(!CreateProcessW(path,0,0,0,0,0,0,0,0,pi)){controller_status=L("Wi-Fi helper could not start; check USB.");return;}
 if(pi[0])CloseHandle((H)pi[0]);if(pi[1])CloseHandle((H)pi[1]);
 controller_status=L("Wi-Fi check opened; its result window reports USB save.");
}
