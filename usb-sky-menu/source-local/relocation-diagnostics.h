/* Bounded read-only snapshots. Never launch factory programs as a probe. */
static U32 gm_collect_count,gm_collect_total;
static void gm_collect_copy(const W*source,U32 limit){
 W dest[260];unsigned char data[4096] __attribute__((aligned(4096)));H in,out;U32 n,w,high=0,size,offset=0,i;int ok=1;
 if(!gm_diag_path[0]||gm_collect_count>=32)return;
 in=CreateFileW(source,0x80000000u,3,0,3,0x80,0);if(in==BAD){gm_diag_number(L("collection source open error"),GetLastError());return;}
 size=GetFileSize(in,&high);if(high||size==0xffffffffu||size>limit||size>4u*1024u*1024u-gm_collect_total){gm_diag_line(L("Collection omitted: file/total size limit; source preserved."));CloseHandle(in);return;}
 gm_copy(dest,gm_diag_path);for(i=0;dest[i];i++);if(i>225){gm_diag_line(L("Collection path too long; source preserved."));CloseHandle(in);return;}if(i>4)dest[i-4]=0;
 gm_copy(gm_copy(dest+(i>4?i-4:0),L(".collected-")),L(""));for(i=0;dest[i];i++);gm_diag_hex(dest+i,++gm_collect_count);gm_copy(dest+i+8,L(".bin"));
 out=CreateFileW(dest,0x40000000u,0,0,1,0x80,0);if(out==BAD){gm_diag_number(L("collection output open error"),GetLastError());CloseHandle(in);return;}
 while(offset<size){U32 want=size-offset;if(want>sizeof data)want=sizeof data;n=w=0;
  if(!ReadFile(in,data,want,&n,0)||n!=want||!WriteFile(out,data,n,&w,0)||w!=n){gm_diag_number(L("collection transfer error"),GetLastError());ok=0;break;}offset+=n;
 }
 if(!FlushFileBuffers(out))ok=0;if(!CloseHandle(out))ok=0;if(!CloseHandle(in))ok=0;gm_collect_total+=offset;
 gm_diag_step(L("COLLECTED source"),source);gm_diag_step(ok?L("COLLECTED output"):L("COLLECTED incomplete output"),dest);
 if(ok){U32 actualsize,actualhash,sourcehash,sourcesize;if(gm_diag_filehash(dest,&actualsize,&actualhash)&&gm_diag_filehash(source,&sourcesize,&sourcehash)&&actualsize==sourcesize&&actualhash==sourcehash)gm_diag_line(L("Collection readback size/hash verified."));else gm_diag_line(L("Collection readback differs or source changed; evidence not confirmed."));}
}
static void gm_collect_file(const W*path,const unsigned char*expected,U32 expectedsize,int export_file){
 U32 size,hash;gm_diag_metadata(path);
 if(gm_diag_filehash(path,&size,&hash)){gm_diag_number(L("snapshot bytes"),size);gm_diag_number(L("snapshot FNV1a32"),hash);
  if(expected){gm_diag_number(L("snapshot expected bytes"),expectedsize);gm_diag_number(L("snapshot expected FNV1a32"),gm_diag_hash(2166136261u,expected,expectedsize));gm_diag_line(exactbytes(path,expected,expectedsize)?L("SNAPSHOT IDENTITY: byte-exact"):L("SNAPSHOT IDENTITY: differs from supplied image"));}
 }else gm_diag_number(L("snapshot read unavailable/error"),GetLastError());
 if(export_file&&!gm_absent(path))gm_collect_copy(path,65536u);
}
static void gm_collect_registry(const W*path){
 H key=0,c=GetModuleHandleW(L("coredll.dll"));U32 index,e,type,namesize,size,j,k;W name[260],line[400];unsigned char bytes[4096] __attribute__((aligned(8)));
 int(*enumerate)(H,U32,W*,U32*,U32*,U32*,void*,U32*)=c?(void*)GetProcAddressW(c,L("RegEnumValueW")):0;
 gm_diag_step(L("REGISTRY HKLM"),path);
 if(!enumerate||!gm_redirect_apis()){gm_diag_line(L("Registry collection API unavailable."));return;}
 e=gm_reg_open((H)0x80000002u,path,0,0x20019,&key);if(e){gm_diag_number(L("registry collection open error"),e);return;}
 for(index=0;index<128;index++){
  namesize=259;size=sizeof bytes;type=0;name[0]=0;e=enumerate(key,index,name,&namesize,0,&type,bytes,&size);name[259]=0;
  if(e==259)break;gm_diag_number(L("registry value index"),index);
  if(e){gm_diag_number(L("registry enumeration error"),e);gm_diag_number(L("registry required bytes"),size);if(e!=234)break;continue;}
  gm_diag_step(L("REGISTRY VALUE"),name);gm_diag_number(L("registry type"),type);gm_diag_number(L("registry bytes"),size);
  if(size>sizeof bytes){gm_diag_line(L("Registry returned invalid size; omitted."));continue;}
  if((type==1||type==2)&&size>=2&&!(size&1)&&!((W*)bytes)[size/2-1])gm_diag_step(L("registry string"),(W*)bytes);
  for(j=0;j<size;j+=32){W*p=gm_diag_append(line,L("registry raw bytes: "),line+399);for(k=j;k<size&&k<j+32;k++){*p++=L("0123456789ABCDEF")[bytes[k]>>4];*p++=L("0123456789ABCDEF")[bytes[k]&15];}*p=0;gm_diag_line(line);}
 }
 if(index==128)gm_diag_line(L("Registry enumeration limited to 128 values."));gm_reg_close(key);
}
static void gm_collect_logs(void){
 unsigned char entry[600] __attribute__((aligned(8)));H c=GetModuleHandleW(L("coredll.dll")),find;W path[260];U32 count=0,i;W*name=(W*)(entry+40);
 H(*first)(const W*,void*)=c?(void*)GetProcAddressW(c,L("FindFirstFileW")):0;int(*next)(H,void*)=c?(void*)GetProcAddressW(c,L("FindNextFileW")):0;int(*close)(H)=c?(void*)GetProcAddressW(c,L("FindClose")):0;
 if(!first||!next||!close){gm_diag_line(L("Runtime log enumeration API unavailable."));return;}
 for(i=0;i<sizeof entry;i++)entry[i]=0;find=first(L("\\DiskA3\\GMarket-v2\\Logs\\*"),entry);
 if(find==BAD){gm_diag_number(L("runtime logs empty/unavailable error"),GetLastError());return;}
 do{name[259]=0;for(i=0;name[i]&&i<180;i++)if(name[i]=='\\'||name[i]=='/')break;
  if(name[0]!='.'&&name[i]==0&&!(*(U32*)entry&16)){gm_copy(gm_copy(path,L("\\DiskA3\\GMarket-v2\\Logs\\")),name);gm_diag_metadata(path);gm_collect_copy(path,262144u);}
  count++;
 }while(count<16&&next(find,entry));if(count>=16)gm_diag_line(L("Runtime log collection limited to 16 entries."));close(find);
}
static void gm_collect_snapshot(const W*phase,int full){
 W path[260];U32 i;H core=GetModuleHandleW(L("coredll.dll")),window;H(*find)(const W*,const W*)=core?(void*)GetProcAddressW(core,L("FindWindowW")):0;
 gm_diag_step(L("RELOCATION SNAPSHOT"),phase);gm_diag_number(L("direct relocation mode"),gm_relocate_mode);gm_diag_number(L("relocation attempted"),gm_redirect_attempted);gm_diag_number(L("relocation staged"),gm_redirect_ready);
 gm_collect_registry(L("Init"));gm_collect_registry(L("Loader"));gm_collect_registry(L("System\\StorageManager\\Profiles\\moviNAND"));
 gm_diag_processes();if(find){static const W*classes[]={L("UComH"),L("AzeraBtOwnerBridge1"),L("GMarketRecovery")};for(i=0;i<3;i++){window=find(classes[i],0);gm_diag_step(L("WINDOW class"),classes[i]);gm_diag_number(L("window handle"),(U32)window);}}
 gm_collect_file(L("\\DiskA\\Application\\systemCfg.xml"),gm_factory_config,sizeof gm_factory_config,1);
 gm_collect_file(gm_redirect_backup,0,0,1);gm_collect_file(L("\\Windows\\AutoStartUp.exe"),0,0,0);
 gm_collect_file(L("\\DiskA3\\Isv\\MatMessage.dll"),payload,sizeof payload,0);
 gm_diag_metadata(L("\\DiskB"));gm_diag_metadata(gm_logdisabled);gm_diag_metadata(gm_logflag);
 gm_diag_line(L("Runtime logging policy: ON by default with DiskB USB present at component startup and no Logging.disabled override; OFF without USB. Legacy Logging.enabled never enables USB-free logging."));
 if(!full)return;
 gm_collect_file(L("\\DiskA\\Application\\UComH_New.exe"),gm_relocated_2,sizeof gm_relocated_2,0);
 gm_collect_file(gm_bt_owner,gm_bt_original,sizeof gm_bt_original,0);gm_collect_file(gm_bt_backup,gm_bt_original,sizeof gm_bt_original,0);
 for(i=0;i<sizeof gm_relocated_files/sizeof gm_relocated_files[0];i++){gm_copy(gm_copy(gm_copy(path,gm_redirect_root),L("\\")),gm_relocated_files[i].name);gm_collect_file(path,gm_relocated_files[i].data,gm_relocated_files[i].size,samefold(gm_relocated_files[i].name,L("systemCfg.xml")));}
 gm_collect_file(L("\\DiskA\\Shared\\hmi.dll"),0,0,0);gm_collect_file(L("\\DiskA\\Shared\\gfile.dll"),0,0,0);gm_collect_file(L("\\Windows\\MMTimer.dll"),0,0,0);
 gm_diag_line(L("Expected chain: Init Launch100 -> DiskA3 GMarketBT AutoStartUp -> UComH_New -> module-directory systemCfg PATH_Bt -> HGaPcomH -> btNeoP. No probe processes started; file/registry presence does not prove boot execution."));gm_collect_logs();
}
