/* Read-only CE system information. Snapshot only on entry or explicit refresh. */
typedef struct { U32 size,major,minor,build,platform; W description[128]; } GM_SYSTEM_VERSION;
typedef struct { U32 size,load,total_physical,available_physical,total_pagefile,
 available_pagefile,total_virtual,available_virtual; } GM_SYSTEM_MEMORY;
extern int GetVersionExW(GM_SYSTEM_VERSION *);
extern void GlobalMemoryStatus(GM_SYSTEM_MEMORY *);
static GM_SYSTEM_VERSION gm_system_info_version;
static GM_SYSTEM_MEMORY gm_system_info_memory;
static U32 gm_system_info_valid,gm_system_info_refreshes;
static int gm_system_info_hardware_ready;
static void gm_system_info_open(void){
 U32 i;unsigned char *p=(unsigned char*)&gm_system_info_version;
 for(i=0;i<sizeof gm_system_info_version;i++)p[i]=0;
 p=(unsigned char*)&gm_system_info_memory;
 for(i=0;i<sizeof gm_system_info_memory;i++)p[i]=0;
 gm_system_info_valid=0;
 gm_system_info_version.size=sizeof gm_system_info_version;
 if(GetVersionExW(&gm_system_info_version))gm_system_info_valid|=1;
 gm_system_info_memory.size=sizeof gm_system_info_memory;
 GlobalMemoryStatus(&gm_system_info_memory);
 if(gm_system_info_memory.size==sizeof gm_system_info_memory &&
    gm_system_info_memory.total_physical &&
    gm_system_info_memory.available_physical<=gm_system_info_memory.total_physical &&
    gm_system_info_memory.load<=100)gm_system_info_valid|=2;
 gm_system_info_hardware_ready=controller_ready!=0;
 if(gm_system_info_refreshes!=0xffffffffu)gm_system_info_refreshes++;
}
static W *gm_system_info_unsigned(W*out,U32 value){
 W digits[10];U32 n=0;
 do{digits[n++]=(W)('0'+value%10);value/=10;}while(value);
 while(n)*out++=digits[--n];*out=0;return out;
}
static void gm_system_info_row(H dc,const W*name,const W*value,int y){
 label(dc,name,30,y,255,34,20,rgb(29,61,99),0);
 label(dc,value,300,y,460,34,20,rgb(29,61,99),0);
}
static void gm_system_info_draw(H dc){
 W text[100],*out;
 if(gm_boot_version[0]){out=controller_copy(text,L("G Market "));controller_copy(out,gm_boot_version);}   /* installed by GMarketSetup */
 else{out=controller_copy(text,L("GMarket standalone v"));gm_system_info_unsigned(out,GM_VERSION);}
 gm_system_info_row(dc,L("Software"),text,74);
 if(gm_system_info_valid&1){
  out=controller_copy(text,L("Windows CE "));
  out=gm_system_info_unsigned(out,gm_system_info_version.major);*out++='.';
  gm_system_info_unsigned(out,gm_system_info_version.minor);
  gm_system_info_row(dc,L("Operating system"),text,118);
  gm_system_info_unsigned(text,gm_system_info_version.build);
  gm_system_info_row(dc,L("OS build"),text,162);
 }else{
  gm_system_info_row(dc,L("Operating system"),L("Information unavailable"),118);
  gm_system_info_row(dc,L("OS build"),L("Information unavailable"),162);
 }
 if(gm_system_info_valid&2){
  out=gm_system_info_unsigned(text,gm_system_info_memory.total_physical/1024);
  controller_copy(out,L(" KiB"));
  gm_system_info_row(dc,L("Physical RAM"),text,206);
  out=gm_system_info_unsigned(text,gm_system_info_memory.available_physical/1024);
  controller_copy(out,L(" KiB"));
  gm_system_info_row(dc,L("Available RAM"),text,250);
 }else{
  gm_system_info_row(dc,L("Physical RAM"),L("Information unavailable"),206);
  gm_system_info_row(dc,L("Available RAM"),L("Information unavailable"),250);
 }
 gm_system_info_row(dc,L("Hardware controls"),gm_system_info_hardware_ready?
  L("Controller initialized"):L("Initialization incomplete"),294);
 shape(dc,1,30,348,350,40,16,rgb(227,255,251),rgb(72,117,171),1);
 label(dc,L("Open CE desktop"),30,348,350,40,17,rgb(29,61,99),1);
 if(gm_update_ready&&gm_boot_managed()){   /* a signed update is waiting in GMarketInbox */
  shape(dc,1,410,348,350,40,16,rgb(255,238,190),rgb(72,117,171),2);label(dc,L("Restart to install update"),410,348,350,40,17,rgb(29,61,99),1);}
 else{shape(dc,1,410,348,350,40,16,rgb(227,255,251),rgb(72,117,171),1);
  gm_action_caption(dc,L("Refresh information"),410,348,350,40,1);}
 {W t[120],*o;U32 ph=gm_runtime_tone_phase();static const W*names[]={L("idle"),L("requesting"),L("granted"),L("releasing"),L("released"),L("unknown"),L("no car link")};
  o=controller_copy(t,gm_sfx_ready?L("UI sounds: "):L("UI sounds unavailable: "));o=controller_number(o,(int)gm_sfx_played);o=controller_copy(o,L(" played, "));
  o=controller_number(o,(int)gm_sfx_dropped);o=controller_copy(o,L(" dropped, wave device "));o=controller_number(o,(int)gm_sfx_device);
  o=controller_copy(o,L(", audio route "));controller_copy(o,ph<7?names[ph]:L("busy"));
  label(dc,t,30,394,730,26,15,rgb(29,61,99),0);}
}
/* ---- CE desktop: hide G Market over the Windows CE shell, with a small
 * always-on-top "Back to G Market" button. G Market keeps running (timers,
 * mirroring, audio) while hidden; the button restores the same window. */
static H gm_desktop_back,gm_desktop_shell;static U32 gm_desktop_registered;
typedef H (*GM_FINDWINDOW)(const W*,const W*);typedef int (*GM_FOREGROUND)(H);
static void gm_desktop_leave(void){GM_FOREGROUND fg=(GM_FOREGROUND)oemexport(GetModuleHandleW(L("coredll.dll")),L("SetForegroundWindow"));
 if(gm_desktop_back){DestroyWindow(gm_desktop_back);gm_desktop_back=0;}
 /* The car boots without the CE shell: if G Market started it, close it again. */
 if(gm_desktop_shell){typedef int (*GM_TERMINATE)(H,U32);GM_TERMINATE term=(GM_TERMINATE)oemexport(GetModuleHandleW(L("coredll.dll")),L("TerminateProcess"));
  if(term)term(gm_desktop_shell,0);CloseHandle(gm_desktop_shell);gm_desktop_shell=0;}
 if(app&&IsWindow(app)){ShowWindow(app,5);SetWindowPos(app,(H)0xffffffffu,0,0,0,0,0x43);if(fg)fg(app);InvalidateRect(app,0,0);}
 logline(L("CE desktop: returned to G Market."));}
static int gm_desktop_proc(H h,U32 m,U32 w,U32 l){
 if(m==0xf){unsigned char ps[64] __attribute__((aligned(8)))={0};H dc=BeginPaint(h,ps);
  if(dc){shape(dc,0,0,0,220,52,0,rgb(29,61,99),rgb(29,61,99),1);shape(dc,1,3,3,214,46,18,rgb(227,255,251),rgb(72,117,171),2);
   label(dc,L("Back to G Market"),3,3,214,46,18,rgb(29,61,99),1);EndPaint(h,ps);}return 0;}
 if(m==0x202){gm_desktop_leave();return 0;}
 return DefWindowProcW(h,m,w,l);}
static void gm_desktop_enter(void){WC c={0};U32 pi[4]={0,0,0,0};
 GM_FINDWINDOW find=(GM_FINDWINDOW)oemexport(GetModuleHandleW(L("coredll.dll")),L("FindWindowW"));
 if(!app||!IsWindow(app))return;
 if(!gm_desktop_registered){c.instance=instance;c.name=L("AzeraDesktopBack");c.proc=(void*)gm_desktop_proc;
  if(!RegisterClassW(&c)){controller_status=L("CE desktop unavailable: button class failed.");return;}gm_desktop_registered=1;}
 /* Start the CE shell if it is not already running (the car may boot without it). */
 if(!find||!find(L("DesktopExplorerWindow"),0)){
  if(GetFileAttributesW(L("\\Windows\\explorer.exe"))==0xffffffffu){controller_status=L("CE desktop unavailable: explorer.exe missing.");return;}
  if(CreateProcessW(L("\\Windows\\explorer.exe"),0,0,0,0,0,0,0,0,pi)){gm_desktop_shell=(H)pi[0];if(pi[1])CloseHandle((H)pi[1]);}
  else{controller_status=L("CE desktop unavailable: explorer.exe did not start.");return;}}
 if(!gm_desktop_back)gm_desktop_back=CreateWindowExW(8u,L("AzeraDesktopBack"),L("Back to G Market"),0x90000000,572,4,220,52,0,0,instance,0);
 if(!gm_desktop_back){controller_status=L("CE desktop unavailable: return button failed.");return;}
 ShowWindow(app,0);logline(L("CE desktop: G Market hidden; Back to G Market button shown."));}
static int gm_system_info_tap(int x,int y){
 if(x>=30&&x<380&&y>=348&&y<388){gm_desktop_enter();return 1;}
 if(x>=410&&x<760&&y>=348&&y<388){if(gm_update_ready&&gm_boot_managed()){gm_ui_sound(GM_SFX_SELECT);gm_boot_restart_for_update();}else gm_system_info_open();return 1;}
 return 0;
}
