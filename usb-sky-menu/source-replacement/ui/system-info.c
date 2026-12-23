/* Read-only CE system information, async drive storage, and hardware specs.
 * Snapshot OS/RAM/CPU/display on entry or explicit refresh; drive & physical
 * store queries run on a background worker thread so USB (\DiskB) never stalls
 * the UI thread. */
typedef struct { U32 size,major,minor,build,platform; W description[128]; } GM_SYSTEM_VERSION;
typedef struct { U32 size,load,total_physical,available_physical,total_pagefile,
 available_pagefile,total_virtual,available_virtual; } GM_SYSTEM_MEMORY;
typedef struct { U32 store_size,free_size; } GM_STORE_INFORMATION;
typedef struct { U32 size; W profile[32]; U32 dev_class,dev_type,dev_flags; } GM_STORAGEDEVICEINFO;
typedef struct {
 U32 size;
 W device_name[8];
 W store_name[32];
 U32 dev_class,dev_type;
 GM_STORAGEDEVICEINFO sdi;
 U32 dev_flags;
 unsigned long long num_sectors;
 U32 bytes_per_sector;
 unsigned long long free_sectors;
 unsigned long long biggest_part;
 U32 created[2];
 U32 modified[2];
 U32 attributes;
 U32 partition_count;
 U32 mount_count;
} GM_STOREINFO;
typedef struct {
 W arch,reserved;
 U32 page_size;
 U32 min_addr,max_addr;
 U32 active_mask,cpu_count,cpu_type,alloc_gran;
 W cpu_level,cpu_rev;
} GM_SYSTEM_INFO;
_Static_assert(sizeof(GM_STORE_INFORMATION)==8,"STORE_INFORMATION ABI");
_Static_assert(sizeof(GM_STORAGEDEVICEINFO)==80,"STORAGEDEVICEINFO ABI");
_Static_assert(sizeof(GM_STOREINFO)==0xF0,"STOREINFO ABI");
_Static_assert(sizeof(GM_SYSTEM_INFO)==36,"SYSTEM_INFO ABI");

extern int GetVersionExW(GM_SYSTEM_VERSION *);
extern void GlobalMemoryStatus(GM_SYSTEM_MEMORY *);
extern int GetDiskFreeSpaceExW(const W*,unsigned long long*,unsigned long long*,unsigned long long*);
extern int GetStoreInformation(GM_STORE_INFORMATION *);
extern H FindFirstStore(GM_STOREINFO *);
extern int FindNextStore(H,GM_STOREINFO *);
extern int FindCloseStore(H);
extern void GetSystemInfo(GM_SYSTEM_INFO *);
extern int IsProcessorFeaturePresent(U32);
extern int QueryPerformanceFrequency(unsigned long long *);
extern int GetSystemMemoryDivision(U32*,U32*,U32*);
extern int GetSystemMetrics(int);
extern H GetDC(H);
extern int ReleaseDC(H,H);

/* Core OS/RAM state (collector.c IPC reads gm_system_info_valid/version/memory;
 * keep gm_system_info_valid strictly bits 1=OS and 2=RAM so native tests pass). */
static GM_SYSTEM_VERSION gm_system_info_version;
static GM_SYSTEM_MEMORY gm_system_info_memory;
static U32 gm_system_info_valid,gm_system_info_refreshes;
static int gm_system_info_hardware_ready;
static int gm_system_info_tab;   /* 0 = Overview, 1 = Storage & Specs */

/* Hardware specs snapshot (fast in-memory CE kernel/GDI queries). */
enum {
 GM_PF_FP_EMU=1u,
 GM_PF_ARM_V6=0x80000003u,GM_PF_ARM_V7=0x80000004u,
 GM_PF_ARM_THUMB=0x80000005u,GM_PF_ARM_DSP=0x80000007u,
 GM_PF_ARM_VFP_SP=0x8000000Fu,GM_PF_ARM_VFP_DP=0x80000010u,
 GM_PF_ARM_VFP3=0x8000001Au,GM_PF_ARM_NEON=0x8000001Bu
};
enum {
 GM_SPEC_SYSINFO=1u,GM_SPEC_QPC=2u,GM_SPEC_MEMDIV=4u,GM_SPEC_DISPLAY=8u
};
static GM_SYSTEM_INFO gm_sysinfo_cpu;
static U32 gm_sysinfo_specs_valid,gm_sysinfo_pf_bits;
static unsigned long long gm_sysinfo_qpc_freq;
static U32 gm_sysinfo_store_pages,gm_sysinfo_ram_pages,gm_sysinfo_div_page;
static int gm_sysinfo_disp_w,gm_sysinfo_disp_h,gm_sysinfo_disp_bpp;

/* Async drive storage & physical store snapshot (queried on worker thread). */
enum { GM_SYSINFO_DRIVES=4, GM_SYSINFO_MAX_STORES=6 };
typedef struct {
 int ok;
 unsigned long long total,free_bytes,used;
} GM_SYSINFO_DRIVE;
typedef struct {
 W dev[8];
 W name[32];
 unsigned long long total_bytes;
 U32 parts,mounts;
} GM_SYSINFO_HWSTORE;
typedef struct {
 GM_SYSINFO_DRIVE drives[GM_SYSINFO_DRIVES];   /* 0:\DiskA, 1:\DiskA3, 2:Object Store, 3:\DiskB */
 GM_SYSINFO_HWSTORE stores[GM_SYSINFO_MAX_STORES];
 U32 store_count,total_stores;
 U32 stamp;
} GM_SYSINFO_STORAGE;
static GM_SYSINFO_STORAGE gm_sysinfo_storage_job;    /* owned by worker while thread != 0 */
static GM_SYSINFO_STORAGE gm_sysinfo_storage_view;   /* owned by UI thread */
static H gm_sysinfo_storage_thread;
static int gm_sysinfo_storage_have;

/* Open HGaMedia: tap twice. G Market leaves open-factory.txt next to itself and
 * closes; GMarketBoot then starts the factory HGaMedia (install/boot.c). Its
 * Sound screen has an "Open G Market" button to come back (Isv\MatMessage.dll). */
static U32 gm_factory_armed_at;
static void gm_clearlogs_draw(H dc);static void gm_clearlogs_tap(void);static const W*gm_clearlogs_note(W*t);   /* ui/clear-logs.c */
static void gm_app_request_close(H h);   /* scene.c */
static volatile U32 gm_diag_busy,gm_diag_done_at,gm_diag_result;static W gm_diag_file[80];static void gm_diag_start(void);   /* diagnostics.c */
static volatile U32 gm_aprobe_busy,gm_aprobe_done_at;static W gm_aprobe_text[200];static void gm_aprobe_start(void);         /* diagnostics.c */
static void gm_cloud_send_logs(void);static void gm_cloud_info_draw(H dc);   /* ui/cloud.c */
static void gm_open_factory(void){W p[280];H f;U32 n=0;
 if(!gm_factory_armed_at||GetTickCount()-gm_factory_armed_at>=4000u){gm_factory_armed_at=GetTickCount()|1u;gm_ui_sound(GM_SFX_SELECT);return;}
 gm_factory_armed_at=0;
 if(!gm_boot_managed()||!gm_boot_sibling(p,L("open-factory.txt"))){controller_status=L("HGaMedia can only be opened when G Market was started by its launcher.");return;}
 f=CreateFileW(p,0x40000000u,0,0,2,0x80,0);if(f!=(H)0xffffffffu){WriteFile(f,"1",1,&n,0);CloseHandle(f);}
 logline(L("Information: switching to the factory HGaMedia."));if(app)gm_app_request_close(app);}

static void gm_sysinfo_zero(void*dst,U32 n){unsigned char*p=(unsigned char*)dst;U32 i;for(i=0;i<n;i++)p[i]=0;}
static void gm_sysinfo_copy_bytes(void*dst,const void*src,U32 n){unsigned char*d=(unsigned char*)dst;const unsigned char*s=(const unsigned char*)src;U32 i;for(i=0;i<n;i++)d[i]=s[i];}
static void gm_sysinfo_copy_w(W*dst,U32 cap,const W*src){U32 i;if(!cap)return;for(i=0;i+1<cap&&src[i];i++)dst[i]=src[i];dst[i]=0;}

static W *gm_system_info_unsigned(W*out,U32 value){
 W digits[10];U32 n=0;
 do{digits[n++]=(W)('0'+value%10);value/=10;}while(value);
 while(n)*out++=digits[--n];*out=0;return out;
}
static W *gm_sysinfo_u2(W*out,U32 value){*out++=(W)('0'+(value/10u)%10u);*out++=(W)('0'+value%10u);*out=0;return out;}
static W *gm_sysinfo_hex4(W*out,U32 value){
 static const W hx[]=L"0123456789ABCDEF";
 int shift=12;
 while(shift<28&&(value>>(shift+4)))shift+=4;
 *out++='0';*out++='x';
 for(;shift>=0;shift-=4)*out++=hx[(value>>shift)&15u];
 *out=0;return out;
}
/* Format a byte count cleanly as KB, MB (1 dec), or GB (2 dec) using shifts + 32-bit math only. */
static W *gm_sysinfo_bytes(W*out,unsigned long long bytes){
 unsigned long long kb=bytes>>10;
 if(kb>=1048576ull){
  U32 g100=(U32)((kb*100ull)>>20);
  out=gm_system_info_unsigned(out,g100/100u);*out++='.';
  out=gm_sysinfo_u2(out,g100%100u);return controller_copy(out,L(" GB"));
 }
 if(kb>=1024ull){
  U32 m10=(U32)((kb*10ull)>>10);
  out=gm_system_info_unsigned(out,m10/10u);*out++='.';
  *out++=(W)('0'+m10%10u);return controller_copy(out,L(" MB"));
 }
 if(bytes>0&&kb==0)kb=1;
 out=gm_system_info_unsigned(out,(U32)kb);return controller_copy(out,L(" KB"));
}
/* Compute bounded ratio (used * scale + total/2) / total using 32-bit math only. */
static U32 gm_sysinfo_ratio(unsigned long long used,unsigned long long total,U32 scale){
 unsigned long long u=used,t=total;U32 u32,t32,r;
 if(!total)return 0;
 if(u>t)u=t;
 while(t>0x003fffffull){u>>=1;t>>=1;}
 u32=(U32)u;t32=(U32)t;
 if(!t32)return 0;
 r=(u32*scale+t32/2u)/t32;
 return r>scale?scale:r;
}

static void gm_sysinfo_specs_query(void){
 U32 sp=0,rp=0,ps=0;unsigned long long qf=0;int w=0,h=0,bpp=0;H sdc;
 gm_sysinfo_zero(&gm_sysinfo_cpu,sizeof gm_sysinfo_cpu);
 gm_sysinfo_specs_valid=0;gm_sysinfo_pf_bits=0;gm_sysinfo_qpc_freq=0;
 gm_sysinfo_store_pages=gm_sysinfo_ram_pages=gm_sysinfo_div_page=0;
 gm_sysinfo_disp_w=gm_sysinfo_disp_h=gm_sysinfo_disp_bpp=0;
 GetSystemInfo(&gm_sysinfo_cpu);
 if(gm_sysinfo_cpu.page_size||gm_sysinfo_cpu.cpu_count)gm_sysinfo_specs_valid|=GM_SPEC_SYSINFO;
 if(IsProcessorFeaturePresent(GM_PF_ARM_V6))gm_sysinfo_pf_bits|=1u;
 if(IsProcessorFeaturePresent(GM_PF_ARM_V7))gm_sysinfo_pf_bits|=2u;
 if(IsProcessorFeaturePresent(GM_PF_ARM_THUMB))gm_sysinfo_pf_bits|=4u;
 if(IsProcessorFeaturePresent(GM_PF_ARM_DSP))gm_sysinfo_pf_bits|=8u;
 if(IsProcessorFeaturePresent(GM_PF_ARM_VFP_SP))gm_sysinfo_pf_bits|=16u;
 if(IsProcessorFeaturePresent(GM_PF_ARM_VFP_DP))gm_sysinfo_pf_bits|=32u;
 if(IsProcessorFeaturePresent(GM_PF_ARM_VFP3))gm_sysinfo_pf_bits|=64u;
 if(IsProcessorFeaturePresent(GM_PF_ARM_NEON))gm_sysinfo_pf_bits|=128u;
 if(IsProcessorFeaturePresent(GM_PF_FP_EMU))gm_sysinfo_pf_bits|=256u;
 if(QueryPerformanceFrequency(&qf)&&qf>0){gm_sysinfo_qpc_freq=qf;gm_sysinfo_specs_valid|=GM_SPEC_QPC;}
 if(GetSystemMemoryDivision(&sp,&rp,&ps)&&ps>0){
  gm_sysinfo_store_pages=sp;gm_sysinfo_ram_pages=rp;gm_sysinfo_div_page=ps;
  gm_sysinfo_specs_valid|=GM_SPEC_MEMDIV;
 }
 w=GetSystemMetrics(0);h=GetSystemMetrics(1);
 sdc=GetDC(0);
 if(sdc){
  int bits=GetDeviceCaps(sdc,12),planes=GetDeviceCaps(sdc,14);
  if(w<=0)w=GetDeviceCaps(sdc,8);
  if(h<=0)h=GetDeviceCaps(sdc,10);
  bpp=bits*(planes>0?planes:1);
  ReleaseDC(0,sdc);
 }
 if(w>0&&h>0){gm_sysinfo_disp_w=w;gm_sysinfo_disp_h=h;gm_sysinfo_disp_bpp=bpp;gm_sysinfo_specs_valid|=GM_SPEC_DISPLAY;}
}

static U32 gm_sysinfo_storage_run(void*arg){
 GM_SYSINFO_STORAGE*j=(GM_SYSINFO_STORAGE*)arg;
 static const W*paths[3]={L("\\DiskA"),L("\\DiskA3"),L("\\DiskB")};
 static const int slots[3]={0,1,3};
 int k;
 gm_sysinfo_zero(j,sizeof *j);
 /* 1. Logical drive capacities via GetDiskFreeSpaceExW */
 for(k=0;k<3;k++){
  unsigned long long avail=0,total=0,freeb=0;
  GM_SYSINFO_DRIVE*d=&j->drives[slots[k]];
  if(GetDiskFreeSpaceExW(paths[k],&avail,&total,&freeb)&&total>0&&freeb<=total){
   d->ok=1;d->total=total;d->free_bytes=freeb;d->used=total-freeb;
  }
 }
 /* 2. WinCE Object Store (RAM filesystem) via GetStoreInformation */
 {GM_STORE_INFORMATION si={0,0};
  if(GetStoreInformation(&si)&&si.store_size>0&&si.free_size<=si.store_size){
   GM_SYSINFO_DRIVE*d=&j->drives[2];
   d->ok=1;d->total=(unsigned long long)si.store_size;
   d->free_bytes=(unsigned long long)si.free_size;
   d->used=d->total-d->free_bytes;
  }
 }
 /* 3. Physical storage devices via FindFirstStore / FindNextStore / FindCloseStore */
 {GM_STOREINFO st;H sh;
  gm_sysinfo_zero(&st,sizeof st);st.size=sizeof st;st.sdi.size=sizeof st.sdi;
  sh=FindFirstStore(&st);
  if(sh&&sh!=(H)0xffffffffu){
   for(;;){
    j->total_stores++;
    if(j->store_count<GM_SYSINFO_MAX_STORES){
     GM_SYSINFO_HWSTORE*hw=&j->stores[j->store_count++];
     U32 bps=st.bytes_per_sector?st.bytes_per_sector:512u;
     gm_sysinfo_copy_w(hw->dev,8,st.device_name);
     gm_sysinfo_copy_w(hw->name,32,st.store_name[0]?st.store_name:st.sdi.profile);
     hw->total_bytes=st.num_sectors*(unsigned long long)bps;
     hw->parts=st.partition_count;hw->mounts=st.mount_count;
    }
    gm_sysinfo_zero(&st,sizeof st);st.size=sizeof st;st.sdi.size=sizeof st.sdi;
    if(!FindNextStore(sh,&st))break;
    if(j->total_stores>=16u)break;
   }
   FindCloseStore(sh);
  }
 }
 j->stamp=GetTickCount()|1u;
 return 0;
}
static void gm_sysinfo_storage_poll(void){
 if(!gm_sysinfo_storage_thread)return;
 if(WaitForSingleObject(gm_sysinfo_storage_thread,0)!=0)return;
 if(!CloseHandle(gm_sysinfo_storage_thread))return;
 gm_sysinfo_storage_thread=0;
 gm_sysinfo_copy_bytes(&gm_sysinfo_storage_view,&gm_sysinfo_storage_job,sizeof gm_sysinfo_storage_view);
 gm_sysinfo_storage_have=1;
}
static void gm_sysinfo_storage_start(void){
 gm_sysinfo_storage_poll();
 if(gm_sysinfo_storage_thread)return;
 gm_sysinfo_storage_thread=CreateThread(0,0,gm_sysinfo_storage_run,&gm_sysinfo_storage_job,0,0);
}

static void gm_system_info_refresh_core(void){
 gm_sysinfo_zero(&gm_system_info_version,sizeof gm_system_info_version);
 gm_sysinfo_zero(&gm_system_info_memory,sizeof gm_system_info_memory);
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
 gm_sysinfo_specs_query();
 if(gm_system_info_refreshes!=0xffffffffu)gm_system_info_refreshes++;
}
static void gm_system_info_open(void){
 gm_system_info_tab=0;
 gm_system_info_refresh_core();
}

static void gm_sysinfo_text(H dc,const W*text,int x,int y,int w,int h,int size,U32 color,int bold,U32 align){
 int hangul=gm_text_hangul(text,-1);H f=font_cached_face(size,bold?700:400,hangul),old;RECT r={x,y,x+w,y+h};int temp=0;
 if(!f){f=font_face(size,bold?700:400,hangul);temp=1;}if(!f)return;
 old=SelectObject(dc,f);SetBkMode(dc,1);SetTextColor(dc,color);DrawTextW(dc,text,-1,&r,0x24u|align);SelectObject(dc,old);if(temp)DeleteObject(f);
}
static void gm_system_info_row(H dc,const W*name,const W*value,int y){
 gm_sysinfo_text(dc,name,30,y,185,26,18,rgb(29,61,99),0,0);
 gm_sysinfo_text(dc,value,220,y,378,26,18,rgb(29,61,99),0,0);   /* x 604..766: Send logs and cloud status */
}
static void gm_sysinfo_tabs_draw(H dc){
 gm_puffy_button(dc,26,56,176,30,1,gm_system_info_tab==0);
 label(dc,L("Overview"),26,56,176,28,15,rgb(29,61,99),1);
 gm_puffy_button(dc,212,56,208,30,1,gm_system_info_tab==1);
 label(dc,L("Storage & Specs"),212,56,208,28,15,rgb(29,61,99),1);
 if(gm_system_info_tab==1){
  int busy=gm_sysinfo_storage_thread!=0;
  if(busy)gm_sysinfo_text(dc,L("Scanning drives..."),430,58,204,26,13,rgb(72,117,171),0,2);
  gm_puffy_button(dc,644,56,136,30,!busy,0);
  gm_symbol(dc,GM_ICON_REFRESH,654,61,18,!busy);
  gm_sysinfo_text(dc,busy?L("Scanning"):L("Refresh"),674,56,98,28,14,busy?rgb(110,130,150):rgb(29,61,99),1,1);
 }
}
static void gm_sysinfo_drive_row(H dc,int y,const W*title,const GM_SYSINFO_DRIVE*d,int is_usb,int busy,int have){
 W text[96],*o;
 gm_sysinfo_text(dc,title,32,y,246,18,13,rgb(29,61,99),1,0);
 if(!have&&busy){
  gm_sysinfo_text(dc,L("Checking..."),278,y,104,18,12,rgb(72,117,171),0,2);
  shape(dc,1,32,y+20,350,11,6,rgb(206,227,236),rgb(110,160,197),1);
  gm_sysinfo_text(dc,L("Querying volume on background thread..."),32,y+32,350,16,12,rgb(72,117,171),0,0);
  return;
 }
 if(!d->ok||!d->total){
  gm_sysinfo_text(dc,is_usb?L("Not mounted"):L("Unavailable"),278,y,104,18,12,rgb(110,130,150),1,2);
  shape(dc,1,32,y+20,350,11,6,rgb(219,230,235),rgb(130,157,177),1);
  gm_sysinfo_text(dc,is_usb?L("Insert a USB drive to inspect \\DiskB"):L("Volume not mounted or unavailable"),32,y+32,350,16,12,rgb(110,130,150),0,0);
  return;
 }
 {U32 pct=gm_sysinfo_ratio(d->used,d->total,100u);
  int fw=(int)gm_sysinfo_ratio(d->used,d->total,348u);
  U32 bar_c=pct>=88u?rgb(214,86,86):pct>=70u?rgb(232,168,56):rgb(56,178,134);
  U32 bar_e=pct>=88u?rgb(165,52,52):pct>=70u?rgb(184,122,30):rgb(38,138,102);
  o=gm_system_info_unsigned(text,pct);controller_copy(o,L("% used"));
  gm_sysinfo_text(dc,text,278,y,104,18,12,bar_e,1,2);
  shape(dc,1,32,y+20,350,11,6,rgb(206,227,236),rgb(110,160,197),1);
  if(d->used>0&&fw<6)fw=6;
  if(fw>0)shape(dc,1,33,y+21,fw,9,5,bar_c,bar_e,1);
  o=gm_sysinfo_bytes(text,d->used);o=controller_copy(o,L(" / "));
  o=gm_sysinfo_bytes(o,d->total);o=controller_copy(o,L("  ("));
  o=gm_sysinfo_bytes(o,d->free_bytes);controller_copy(o,L(" free)"));
  gm_sysinfo_text(dc,text,32,y+32,350,16,12,rgb(29,61,99),0,0);
 }
}
static void gm_sysinfo_spec_row(H dc,int idx,const W*key,const W*val){
 int y=134+idx*27;
 if(idx&1)shape(dc,1,414,y,358,25,6,rgb(212,248,247),rgb(212,248,247),1);
 gm_sysinfo_text(dc,key,420,y,80,25,12,rgb(72,117,171),1,0);
 gm_sysinfo_text(dc,val,502,y,268,25,12,rgb(29,61,99),0,0);
}
static void gm_sysinfo_draw_specs_tab(H dc){
 W text[120],*o;
 int busy=gm_sysinfo_storage_thread!=0;
 int have=gm_sysinfo_storage_have;
 /* ---- Left card: Internal & Removable Drive Storage (x=20..394, y=94..416) ---- */
 shape(dc,1,20,94,374,322,18,rgb(227,255,251),rgb(72,117,171),2);
 shape(dc,1,26,100,362,28,12,rgb(193,246,246),rgb(110,160,197),1);
 gm_sysinfo_text(dc,L("Drive Storage"),36,100,220,28,15,rgb(29,61,99),1,0);
 gm_sysinfo_text(dc,busy?L("Updating..."):have?L("Live"):L("Ready"),256,100,122,28,12,rgb(72,117,171),1,2);
 gm_sysinfo_drive_row(dc,134,L("Internal App (\\DiskA)"),&gm_sysinfo_storage_view.drives[0],0,busy,have);
 gm_sysinfo_drive_row(dc,184,L("Internal Flash (\\DiskA3)"),&gm_sysinfo_storage_view.drives[1],0,busy,have);
 gm_sysinfo_drive_row(dc,234,L("Object Store (RAM FS)"),&gm_sysinfo_storage_view.drives[2],0,busy,have);
 gm_sysinfo_drive_row(dc,284,L("USB Drive (\\DiskB)"),&gm_sysinfo_storage_view.drives[3],1,busy,have);
 /* Hardware stores enumerated via FindFirstStore / FindNextStore */
 shape(dc,0,32,338,350,1,0,rgb(160,198,218),rgb(160,198,218),1);
 gm_sysinfo_text(dc,L("Hardware Storage Devices"),32,342,240,16,12,rgb(72,117,171),1,0);
 if(have&&gm_sysinfo_storage_view.total_stores>0){
  o=gm_system_info_unsigned(text,gm_sysinfo_storage_view.total_stores);
  controller_copy(o,gm_sysinfo_storage_view.total_stores==1?L(" store"):L(" stores"));
  gm_sysinfo_text(dc,text,272,342,110,16,11,rgb(72,117,171),0,2);
 }
 if(!have&&busy){
  gm_sysinfo_text(dc,L("Enumerating CE storage manager devices..."),32,362,350,18,12,rgb(72,117,171),0,0);
 }else if(!have||!gm_sysinfo_storage_view.store_count){
  gm_sysinfo_text(dc,L("No physical flash/disk stores reported by CE."),32,362,350,18,12,rgb(110,130,150),0,0);
 }else{
  U32 i,shown=gm_sysinfo_storage_view.store_count<3u?gm_sysinfo_storage_view.store_count:3u;
  for(i=0;i<shown;i++){
   const GM_SYSINFO_HWSTORE*hw=&gm_sysinfo_storage_view.stores[i];
   W short_name[18];U32 k;
   for(k=0;k<17&&hw->name[k];k++)short_name[k]=hw->name[k];short_name[k]=0;
   o=text;
   if(hw->dev[0]){o=controller_copy(o,hw->dev);o=controller_copy(o,L(" "));}
   if(short_name[0]){o=controller_copy(o,short_name);o=controller_copy(o,L(" - "));}
   if(hw->total_bytes)o=gm_sysinfo_bytes(o,hw->total_bytes);
   else o=controller_copy(o,L("?"));
   if(hw->parts){o=controller_copy(o,L(" ("));o=gm_system_info_unsigned(o,hw->parts);o=controller_copy(o,L("p)"));}
   if(i==2&&gm_sysinfo_storage_view.total_stores>3u){
    o=controller_copy(o,L(" +"));gm_system_info_unsigned(o,gm_sysinfo_storage_view.total_stores-3u);
   }
   gm_sysinfo_text(dc,text,32,360+(int)i*17,350,16,11,rgb(29,61,99),0,0);
  }
 }
 /* ---- Right card: Headunit Computer Specs (x=406..780, y=94..416) ---- */
 shape(dc,1,406,94,374,322,18,rgb(227,255,251),rgb(72,117,171),2);
 shape(dc,1,412,100,362,28,12,rgb(193,246,246),rgb(110,160,197),1);
 gm_sysinfo_text(dc,L("Headunit Computer Specs"),422,100,342,28,15,rgb(29,61,99),1,0);
 /* Row 0: Unit */
 gm_sysinfo_spec_row(dc,0,L("Unit"),L("Hyundai Autonet GEN 2.0 (HG Azera)"));
 /* Row 1: SoC / CPU */
 {U32 cores=(gm_sysinfo_specs_valid&GM_SPEC_SYSINFO)&&gm_sysinfo_cpu.cpu_count?gm_sysinfo_cpu.cpu_count:1u;
  o=controller_copy(text,L("TI OMAP3530 - Cortex-A8 ("));
  o=gm_system_info_unsigned(o,cores);
  controller_copy(o,cores==1?L(" core)"):L(" cores)"));
  gm_sysinfo_spec_row(dc,1,L("SoC / CPU"),text);}
 /* Row 2: Live GetSystemInfo */
 if(gm_sysinfo_specs_valid&GM_SPEC_SYSINFO){
  o=controller_copy(text,gm_sysinfo_cpu.arch==5?L("ARM"):gm_sysinfo_cpu.arch==0?L("x86"):L("CPU"));
  o=controller_copy(o,L(" | "));o=gm_sysinfo_hex4(o,gm_sysinfo_cpu.cpu_type);
  o=controller_copy(o,L(" | L"));o=gm_system_info_unsigned(o,(U32)gm_sysinfo_cpu.cpu_level);
  o=controller_copy(o,L(" r"));o=gm_system_info_unsigned(o,(U32)gm_sysinfo_cpu.cpu_rev);
  o=controller_copy(o,L(" | "));o=gm_system_info_unsigned(o,gm_sysinfo_cpu.page_size>>10);
  controller_copy(o,L(" KB pg"));
  gm_sysinfo_spec_row(dc,2,L("CPU Info"),text);
 }else gm_sysinfo_spec_row(dc,2,L("CPU Info"),L("Unavailable"));
 /* Row 3: GPU / DSP */
 gm_sysinfo_spec_row(dc,3,L("GPU / DSP"),L("PowerVR SGX + TI ARMDSP"));
 /* Row 4: FPU / SIMD + QPC timer */
 {int first=1;o=text;*o=0;
  if(gm_sysinfo_pf_bits&(64u|16u|32u)){
   o=controller_copy(o,(gm_sysinfo_pf_bits&64u)?L("VFPv3"):(gm_sysinfo_pf_bits&32u)?L("VFP DP"):L("VFP SP"));
   first=0;
  }else if(gm_sysinfo_pf_bits&256u){o=controller_copy(o,L("SoftFP"));first=0;}
  if(gm_sysinfo_pf_bits&128u){if(!first)o=controller_copy(o,L(", "));o=controller_copy(o,L("NEON"));first=0;}
  if(gm_sysinfo_pf_bits&2u){if(!first)o=controller_copy(o,L(", "));o=controller_copy(o,L("ARMv7"));first=0;}
  else if(gm_sysinfo_pf_bits&1u){if(!first)o=controller_copy(o,L(", "));o=controller_copy(o,L("ARMv6"));first=0;}
  if(gm_sysinfo_pf_bits&8u){if(!first)o=controller_copy(o,L(", "));o=controller_copy(o,L("DSP"));first=0;}
  if(first){o=controller_copy(o,L("ARM"));first=0;}
  if(gm_sysinfo_specs_valid&GM_SPEC_QPC){
   U32 qf32=gm_sysinfo_qpc_freq>0xffffffffull?0xffffffffu:(U32)gm_sysinfo_qpc_freq;
   o=controller_copy(o,L(" | QPC "));
   if(qf32>=1000000u){
    U32 m10=qf32/100000u;
    o=gm_system_info_unsigned(o,m10/10u);*o++='.';*o++=(W)('0'+m10%10u);controller_copy(o,L(" MHz"));
   }else if(qf32>=1000u){
    U32 k10=qf32/100u;
    o=gm_system_info_unsigned(o,k10/10u);*o++='.';*o++=(W)('0'+k10%10u);controller_copy(o,L(" kHz"));
   }else{
    o=gm_system_info_unsigned(o,qf32);controller_copy(o,L(" Hz"));
   }
  }
  gm_sysinfo_spec_row(dc,4,L("FPU / SIMD"),text);}
 /* Row 5: OS */
 if(gm_system_info_valid&1){
  o=controller_copy(text,L("Windows Embedded CE "));
  o=gm_system_info_unsigned(o,gm_system_info_version.major);*o++='.';
  o=gm_system_info_unsigned(o,gm_system_info_version.minor);
  o=controller_copy(o,L(" (b"));
  o=gm_system_info_unsigned(o,gm_system_info_version.build);
  controller_copy(o,L(")"));
  gm_sysinfo_spec_row(dc,5,L("OS"),text);
 }else gm_sysinfo_spec_row(dc,5,L("OS"),L("Windows Embedded CE 6.0"));
 /* Row 6: Physical RAM (Used / Total + Free + Load %) */
 if(gm_system_info_valid&2){
  U32 tot_b=gm_system_info_memory.total_physical;
  U32 free_b=gm_system_info_memory.available_physical;
  if(tot_b>=1048576u){
   U32 tot_mb=(tot_b+524288u)>>20,free_mb=(free_b+524288u)>>20;
   U32 used_mb=tot_mb>=free_mb?tot_mb-free_mb:0u;
   o=gm_system_info_unsigned(text,used_mb);o=controller_copy(o,L("/"));
   o=gm_system_info_unsigned(o,tot_mb);o=controller_copy(o,L(" MB ("));
   o=gm_system_info_unsigned(o,free_mb);o=controller_copy(o,L(" free, "));
   o=gm_system_info_unsigned(o,gm_system_info_memory.load);
   controller_copy(o,L("%)"));
  }else{
   o=gm_sysinfo_bytes(text,(unsigned long long)(tot_b-free_b));o=controller_copy(o,L(" / "));
   o=gm_sysinfo_bytes(o,(unsigned long long)tot_b);o=controller_copy(o,L(" ("));
   o=gm_system_info_unsigned(o,gm_system_info_memory.load);
   controller_copy(o,L("%)"));
  }
  gm_sysinfo_spec_row(dc,6,L("Memory"),text);
 }else gm_sysinfo_spec_row(dc,6,L("Memory"),L("Unavailable"));
 /* Row 7: WinCE Program vs Storage RAM split */
 if(gm_sysinfo_specs_valid&GM_SPEC_MEMDIV){
  unsigned long long prog=(unsigned long long)gm_sysinfo_ram_pages*(unsigned long long)gm_sysinfo_div_page;
  unsigned long long stor=(unsigned long long)gm_sysinfo_store_pages*(unsigned long long)gm_sysinfo_div_page;
  o=controller_copy(text,L("Prog "));o=gm_sysinfo_bytes(o,prog);
  o=controller_copy(o,L(" / Store "));gm_sysinfo_bytes(o,stor);
  gm_sysinfo_spec_row(dc,7,L("RAM Split"),text);
 }else gm_sysinfo_spec_row(dc,7,L("RAM Split"),L("Unavailable"));
 /* Row 8: Display */
 if(gm_sysinfo_specs_valid&GM_SPEC_DISPLAY){
  o=gm_system_info_unsigned(text,(U32)gm_sysinfo_disp_w);
  o=controller_copy(o,L(" x "));
  o=gm_system_info_unsigned(o,(U32)gm_sysinfo_disp_h);
  if(gm_sysinfo_disp_bpp>0){
   o=controller_copy(o,L(", "));
   o=gm_system_info_unsigned(o,(U32)gm_sysinfo_disp_bpp);
   controller_copy(o,L("-bit color"));
  }
  gm_sysinfo_spec_row(dc,8,L("Display"),text);
 }else gm_sysinfo_spec_row(dc,8,L("Display"),L("800 x 480"));
 /* Row 9: Live Uptime + Build */
 {U32 sec=GetTickCount()/1000u,hr=sec/3600u,mn=(sec/60u)%60u,sc=sec%60u;
  o=text;if(hr<10u)*o++='0';
  o=gm_system_info_unsigned(o,hr);*o++=':';o=gm_sysinfo_u2(o,mn);*o++=':';o=gm_sysinfo_u2(o,sc);
  o=controller_copy(o,L(" | G Market "));
  if(gm_boot_version[0])controller_copy(o,gm_boot_version);
  else{o=controller_copy(o,L("v"));gm_system_info_unsigned(o,GM_VERSION);}
  gm_sysinfo_spec_row(dc,9,L("Uptime"),text);}
}

static void gm_system_info_draw(H dc){
 W text[100],*out;
 gm_sysinfo_storage_poll();
 gm_sysinfo_tabs_draw(dc);
 if(gm_system_info_tab==1){gm_sysinfo_draw_specs_tab(dc);return;}
 /* ---- Tab 0: Overview ---- */
 if(gm_boot_version[0]){out=controller_copy(text,L("G Market "));controller_copy(out,gm_boot_version);}   /* installed by GMarketSetup */
 else{out=controller_copy(text,L("GMarket standalone v"));gm_system_info_unsigned(out,GM_VERSION);}
 gm_sysinfo_text(dc,L("Software"),30,90,185,22,16,rgb(29,61,99),0,0);gm_sysinfo_text(dc,text,220,90,378,22,16,rgb(29,61,99),0,0);
 gm_sysinfo_text(dc,L("Map: (c) OpenStreetMap / ODbL + US Census; imagery: USDA / USGS"),30,112,568,15,11,rgb(72,117,171),0,0);
 if(gm_system_info_valid&1){
  out=controller_copy(text,L("Windows CE "));
  out=gm_system_info_unsigned(out,gm_system_info_version.major);*out++='.';
  out=gm_system_info_unsigned(out,gm_system_info_version.minor);out=controller_copy(out,L(" (build "));
  out=gm_system_info_unsigned(out,gm_system_info_version.build);controller_copy(out,L(")"));
  gm_system_info_row(dc,L("Operating system"),text,128);
 }else gm_system_info_row(dc,L("Operating system"),L("Information unavailable"),128);
 /* 2.0.20: live position from the factory GPS service (ui/gps-feed.c) */
 gm_gps_text(text);gm_sysinfo_text(dc,L("Position"),30,156,185,26,18,rgb(29,61,99),0,0);gm_sysinfo_text(dc,text,220,156,378,26,gm_gps_state==GM_GPS_LIVE?15:16,rgb(29,61,99),0,0);
 if(gm_system_info_valid&2){
  out=gm_system_info_unsigned(text,gm_system_info_memory.total_physical/1024);
  controller_copy(out,L(" KiB"));
  gm_system_info_row(dc,L("Physical RAM"),text,184);
  out=gm_system_info_unsigned(text,gm_system_info_memory.available_physical/1024);
  controller_copy(out,L(" KiB"));
  gm_system_info_row(dc,L("Available RAM"),text,212);
 }else{
  gm_system_info_row(dc,L("Physical RAM"),L("Information unavailable"),184);
  gm_system_info_row(dc,L("Available RAM"),L("Information unavailable"),212);
 }
 gm_cloud_info_draw(dc);   /* x 610..760: Send logs and the cloud status (ui/cloud.c) */
 gm_clearlogs_draw(dc);    /* x 610..760, y 210..248: Clear logs (ui/clear-logs.c) */
 /* read-only hardware check: could radio/Bluetooth audio reach the CPU (diagnostics.c) */
 shape(dc,1,30,254,730,38,16,gm_aprobe_busy?rgb(225,231,225):rgb(227,255,251),rgb(72,117,171),1);
 label(dc,gm_aprobe_busy?L("Testing the audio path..."):L("Audio path test (can K.K. hear radio / Bluetooth directly?)"),30,254,730,38,16,rgb(29,61,99),1);
 shape(dc,1,30,300,350,40,16,rgb(227,255,251),rgb(72,117,171),1);
 label(dc,L("Open CE desktop"),30,300,350,40,17,rgb(29,61,99),1);
 if(gm_update_ready&&gm_boot_managed()){   /* a signed update is waiting in GMarketInbox */
  shape(dc,1,410,300,350,40,16,rgb(255,238,190),rgb(72,117,171),2);label(dc,L("Restart to install update"),410,300,350,40,17,rgb(29,61,99),1);}
 else{shape(dc,1,410,300,350,40,16,rgb(227,255,251),rgb(72,117,171),1);
  gm_action_caption(dc,L("Refresh information"),410,300,350,40,1);}
 /* second row: back to the factory media app, and the RAM/state report */
 {int arm=gm_factory_armed_at&&GetTickCount()-gm_factory_armed_at<4000u;
  shape(dc,1,30,346,350,40,16,arm?rgb(255,238,190):rgb(227,255,251),rgb(72,117,171),arm?2:1);label(dc,arm?L("Tap again: open HGaMedia"):L("Open HGaMedia"),30,346,350,40,17,rgb(29,61,99),1);}
 shape(dc,1,410,346,350,40,16,gm_diag_busy?rgb(225,231,225):rgb(227,255,251),rgb(72,117,171),1);
 label(dc,gm_diag_busy?L("Saving RAM report..."):L("Save RAM report to USB"),410,346,350,40,17,rgb(29,61,99),1);
 {W t[120],*o;U32 ph=gm_runtime_tone_phase();static const W*names[]={L("idle"),L("requesting"),L("granted"),L("releasing"),L("released"),L("unknown"),L("no car link")};
  o=controller_copy(t,gm_sfx_ready?L("UI sounds: "):L("UI sounds unavailable: "));o=controller_number(o,(int)gm_sfx_played);o=controller_copy(o,L(" played, "));
  o=controller_number(o,(int)gm_sfx_dropped);o=controller_copy(o,L(" dropped, wave device "));o=controller_number(o,(int)gm_sfx_device);
  o=controller_copy(o,L(", audio route "));controller_copy(o,ph<7?names[ph]:L("busy"));
  if(gm_aprobe_done_at&&GetTickCount()-gm_aprobe_done_at<60000u&&gm_aprobe_text[0]){label(dc,gm_aprobe_text,30,392,730,26,13,rgb(29,61,99),0);return;}   /* audio path test result, 1 min */
  {W c[96];if(gm_clearlogs_note(c)){label(dc,c,30,392,730,26,15,rgb(29,61,99),0);return;}}
  if(gm_diag_done_at&&GetTickCount()-gm_diag_done_at<8000u){o=controller_copy(t,gm_diag_result?L("RAM report saved: "):L("RAM report not saved (USB stick?) "));controller_copy(o,gm_diag_result?gm_diag_file+19:L(""));}
  label(dc,t,30,392,730,26,15,rgb(29,61,99),0);}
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
 /* Top tab bar (y=56..86) */
 if(y>=56&&y<86){
  if(x>=26&&x<202){if(gm_system_info_tab!=0){gm_system_info_tab=0;gm_ui_sound(GM_SFX_SELECT);}return 1;}
  if(x>=212&&x<420){if(gm_system_info_tab!=1){gm_system_info_tab=1;gm_ui_sound(GM_SFX_SELECT);gm_system_info_refresh_core();gm_sysinfo_storage_start();}return 1;}
  if(gm_system_info_tab==1&&x>=644&&x<780){gm_ui_sound(GM_SFX_SELECT);gm_system_info_refresh_core();gm_sysinfo_storage_start();return 1;}
 }
 if(gm_system_info_tab==1)return 1;
 /* Tab 0: Overview controls */
 if(x>=610&&x<760&&y>=66&&y<118){gm_cloud_send_logs();return 1;}
 if(x>=610&&x<760&&y>=210&&y<248){gm_clearlogs_tap();return 1;}
 if(x>=30&&x<380&&y>=300&&y<340){gm_desktop_enter();return 1;}
 if(x>=30&&x<380&&y>=346&&y<386){gm_open_factory();return 1;}
 if(x>=30&&x<760&&y>=254&&y<292){gm_ui_sound(GM_SFX_SELECT);gm_aprobe_start();return 1;}
 if(x>=410&&x<760&&y>=346&&y<386){gm_ui_sound(GM_SFX_SELECT);gm_diag_start();return 1;}
 if(x>=410&&x<760&&y>=300&&y<340){if(gm_update_ready&&gm_boot_managed()){gm_ui_sound(GM_SFX_SELECT);gm_boot_restart_for_update();}else gm_system_info_refresh_core();return 1;}
 return 0;
}
