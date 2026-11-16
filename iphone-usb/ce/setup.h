#ifndef AZERA_IPHONE_SETUP_H
#define AZERA_IPHONE_SETUP_H
/* Match recovered usbd RegisterClientDriverID (C0631824), Settings
 * (C0631B48) and decimal key formatter (C0633ED0). Use user-mode registry
 * APIs, never load the original host DLL into this GUI application. */
static DWORD setup_stage,setup_error,setup_pid;
static int setup_hex(char c){return c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:c>='a'&&c<='f'?c-'a'+10:-1;}
static unsigned setup_copy(WCHAR *out,unsigned n,LPCWSTR s){while(*s&&n<259)out[n++]=*s++;out[n]=0;return n;}
static unsigned setup_decimal(WCHAR *out,unsigned n,DWORD v){WCHAR b[12];unsigned k=0;do{b[k++]=(WCHAR)('0'+v%10);v/=10;}while(v);while(k&&n<259)out[n++]=b[--k];out[n]=0;return n;}
static int setup_same(LPCWSTR a,LPCWSTR b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
/* HcdSelectConfiguration C06312C4 reads this DWORD from the device's
 * LoadClients tuple BEFORE HCD configures it. Value is bConfigurationValue,
 * not descriptor index: measured mux config 3 is at index 2. A value the
 * phone does not offer selects the default configuration (selector case 5).
 * Mode 4 registers capture configuration 5 from the start (see read_mode);
 * the UI still retargets to 6-8 if the capture configuration appears there. */
static DWORD setup_value=3;
static int setup_config(LPCWSTR parent,LPCWSTR identity,int remove){
    HANDLE hklm=(HANDLE)0x80000002u,key=0,id=0;DWORD value=0,owned=0,type=0,bytes=4,disposition;int e,missing,foreign;
    setup_stage=10;e=RegOpenKeyExW(hklm,parent,0,0,&key);if(e){setup_error=e;return 0;}
    e=RegQueryValueExW(key,W("bConfigurationValue"),0,&type,&value,&bytes);missing=e==2;
    if(e&&!missing){setup_error=e;goto fail;}
    /* Lab values: 3 (mux) or 5-8 (capture). Anything else, e.g. the phone's
     * network configuration 4, is foreign: kept on removal, never replaced. */
    foreign=!missing&&(type!=4||bytes!=4||!(value==3||(value>=5&&value<=8)));
    if(foreign){if(remove){RegCloseKey(key);return 1;}setup_error=183;goto fail;}
    e=RegOpenKeyExW(hklm,identity,0,0,&id);if(e){setup_error=e;goto fail;}
    bytes=4;type=0;e=RegQueryValueExW(id,W("MuxConfigOwned.v1"),0,&type,&owned,&bytes);
    if(e!=2&&(e||type!=4||bytes!=4||owned!=1)){setup_error=e?e:13;goto fail;}
    if(remove){
        if(owned==1&&!missing){e=RegDeleteValueW(key,W("bConfigurationValue"));if(e){setup_error=e;goto fail;}}
        RegCloseKey(id);RegCloseKey(key);return 1;
    }
    /* Only a value the lab wrote may be changed to another lab value. */
    if(!missing&&value!=setup_value&&owned!=1){setup_error=183;goto fail;}
    /* Record ownership first so an interrupted write remains removable.
     * A matching policy that predates the lab is retained on uninstall. */
    if(missing){owned=1;e=RegSetValueExW(id,W("MuxConfigOwned.v1"),0,4,&owned,4);if(e){setup_error=e;goto fail;}}
    value=setup_value;e=RegSetValueExW(key,W("bConfigurationValue"),0,4,&value,4);if(e){setup_error=e;goto fail;}
    value=0;bytes=4;type=0;e=RegQueryValueExW(key,W("bConfigurationValue"),0,&type,&value,&bytes);
    if(e||type!=4||bytes!=4||value!=setup_value){setup_error=e?e:13;goto fail;}
    RegCloseKey(id);RegCloseKey(key);return 1;
fail:
    if(id)RegCloseKey(id);if(key)RegCloseKey(key);return 0;
}
static int setup_existing(HANDLE key,LPCWSTR dll){WCHAR existing[260];DWORD bytes=sizeof(existing),type=0;int e;
    e=RegQueryValueExW(key,W("DLL"),0,&type,existing,&bytes);
    if(e==2)return 0; /* Fresh key: no DLL value yet. */
    if(e||type!=1||bytes<2||bytes>sizeof(existing)||(bytes&1)||existing[bytes/2-1]){setup_error=e?e:13;return -1;}
    if(!setup_same(existing,dll)){setup_error=183;return -1;}return 1;
}
static int lab_setup(int remove){
    WCHAR path[260],binding[260],parent[260],verified[260];char file[16];DWORD n=0,i,pid=0,disposition,type,bytes;int d,e,ok=0,ownership;
    HANDLE f,dll=0,key=0;HANDLE hklm=(HANDLE)0x80000002u;
    LPCWSTR root=W("\\DiskA3\\IPhoneLab\\"),identity=W("Drivers\\USB\\ClientDrivers\\AzeraIPhoneLab.v1");
    setup_error=setup_pid=0;setup_stage=1;
    if(!sibling(path,W("AzeraIPhone.pid"))){setup_error=87;return 0;}
    for(i=0;root[i];i++)if(path[i]!=root[i]){setup_error=87;return 0;}
    setup_stage=2;f=CreateFileW(path,0x80000000u,1,0,3,0,0);
    if(f==(HANDLE)0xffffffffu){setup_error=GetLastError();return 0;}
    e=ReadFile(f,file,sizeof(file),&n,0);CloseHandle(f);setup_error=87;
    if(!e||n<4||n>6)return 0;
    for(i=0;i<4;i++){d=setup_hex(file[i]);if(d<0)return 0;pid=pid*16+(unsigned)d;}
    for(i=4;i<n;i++)if(file[i]!='\r'&&file[i]!='\n')return 0;
    if(pid<0x1290||pid>0x12af)return 0;setup_pid=pid;setup_error=0;
    n=setup_copy(binding,0,W("Drivers\\USB\\LoadClients\\1452_"));n=setup_decimal(binding,n,pid);
    n=setup_copy(binding,n,W("\\Default\\Default"));setup_copy(parent,0,binding);
    setup_copy(binding,n,W("\\AzeraIPhoneLab.v1"));
    if(!sibling(path,W("AzeraIPhone.dll"))){setup_error=87;return 0;}
    if(remove){
        setup_stage=9;e=RegOpenKeyExW(hklm,binding,0,0,&key);
        if(e==2){setup_error=2;return 0;}if(e){setup_error=e;return 0;}
        ownership=setup_existing(key,path);RegCloseKey(key);key=0;
        if(ownership!=1){if(!setup_error)setup_error=13;return 0;}
        if(!setup_config(parent,identity,1))return 0;setup_stage=9;
        e=RegDeleteKeyW(hklm,binding);if(e){setup_error=e;return 0;}
        e=RegDeleteKeyW(hklm,identity);if(e&&e!=2){setup_error=e;return 0;}
        setup_stage=setup_error=0;return 1;
    }
    setup_stage=5;dll=LoadLibraryW(path);if(!dll){setup_error=GetLastError();return 0;}
    setup_stage=6;if(!GetProcAddressW(dll,W("USBDeviceAttach"))){setup_error=GetLastError();goto done;}
    /* Check an existing binding before creating any registration keys. */
    setup_stage=8;e=RegOpenKeyExW(hklm,binding,0,0,&key);
    if(!e){ownership=setup_existing(key,path);RegCloseKey(key);key=0;if(ownership<0)goto done;}
    else if(e!=2){setup_error=e;goto done;}
    setup_stage=7;e=RegCreateKeyExW(hklm,identity,0,0,0,0,0,&key,&disposition);
    if(e){setup_error=e;goto done;}RegCloseKey(key);key=0;
    setup_stage=8;e=RegCreateKeyExW(hklm,binding,0,0,0,0,0,&key,&disposition);
    if(e){setup_error=e;goto done;}
    /* Recheck after opening the writable key. Do not replace foreign values. */
    if(setup_existing(key,path)<0)goto done;
    for(n=0;path[n];n++);e=RegSetValueExW(key,W("DLL"),0,1,path,(n+1)*2);
    if(e){setup_error=e;goto done;}
    bytes=sizeof(verified);type=0;e=RegQueryValueExW(key,W("DLL"),0,&type,verified,&bytes);
    if(e||type!=1||bytes!=(n+1)*2||verified[n]||!setup_same(path,verified)){setup_error=e?e:13;goto done;}
    RegCloseKey(key);key=0;
    if(!setup_config(parent,identity,0))goto done;
    ok=1;setup_error=setup_stage=0;
done:
    if(key)RegCloseKey(key);if(dll)FreeLibrary(dll);return ok;
}
#endif
