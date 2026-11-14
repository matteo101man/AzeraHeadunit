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
 out=controller_copy(text,L("GMarket standalone v"));
 gm_system_info_unsigned(out,GM_VERSION);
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
 shape(dc,1,410,348,350,40,16,rgb(227,255,251),rgb(72,117,171),1);
 gm_action_caption(dc,L("Refresh information"),410,348,350,40,1);
 label(dc,L("Memory values are from the latest refresh."),30,394,730,26,16,rgb(29,61,99),0);
}
static int gm_system_info_tap(int x,int y){
 if(x>=410&&x<760&&y>=348&&y<388){gm_system_info_open();return 1;}
 return 0;
}
