/* Recovery diagnostics are independent of the runtime Logging ON/OFF flag.
 * First failure survives rollback. Reports are unique UTF-16LE text files. */
static H gm_diag_handle=BAD;
static W gm_diag_path[260],gm_diag_first[640],gm_diag_status[1000];
static int gm_diag_bad;
static U32 gm_diag_exports;
/* Only the serialized recovery worker uses this writable, page-aligned buffer.
 * Do not hand image-mapped payload pointers directly to storage drivers. */
static unsigned char gm_ram[4096] __attribute__((aligned(4096)));
static int gm_ram_write(H h,const unsigned char*data,U32 count,U32*written){
 U32 i;if(count>sizeof gm_ram)return 0;for(i=0;i<count;i++)gm_ram[i]=data[i];return WriteFile(h,gm_ram,count,written,0);
}
static W*gm_diag_hex(W*p,U32 value){U32 i;for(i=0;i<8;i++)*p++=L("0123456789ABCDEF")[(value>>(28-i*4))&15];*p=0;return p;}
static W*gm_diag_append(W*p,const W*s,W*end){while(*s&&p<end)*p++=*s++;*p=0;return p;}
static void gm_diag_line(const W*s){
 W text[1024] __attribute__((aligned(8)));U32 n=0,wrote=0;
 if(gm_diag_handle==BAD)return;
 while(*s&&n<1021)text[n++]=*s++;text[n++]=13;text[n++]=10;
 if(!WriteFile(gm_diag_handle,text,n*2,&wrote,0)||wrote!=n*2)gm_diag_bad=1;
 if(!FlushFileBuffers(gm_diag_handle))gm_diag_bad=1;
}
static int gm_diag_fail(const W*stage,const W*path,U32 error){
 W text[640] __attribute__((aligned(8)));W*p=text,*end=text+639;U32 i;
 p=gm_diag_append(p,L("FAIL: "),end);p=gm_diag_append(p,stage,end);
 p=gm_diag_append(p,L(" | "),end);p=gm_diag_append(p,path,end);
 p=gm_diag_append(p,L(" | CE error 0x"),end);
 for(i=0;i<8&&p<end;i++)*p++=L("0123456789ABCDEF")[(error>>(28-i*4))&15];*p=0;
 if(!gm_diag_first[0])gm_diag_append(gm_diag_first,text,gm_diag_first+639);
 gm_diag_line(text);return 0;
}
static void gm_diag_step(const W*stage,const W*path){
 W text[640] __attribute__((aligned(8)));W*p=gm_diag_append(text,stage,text+639);
 gm_diag_append(gm_diag_append(p,L(" | "),text+639),path,text+639);gm_diag_line(text);
}
static void gm_diag_number(const W*label,U32 value){W text[160] __attribute__((aligned(8)));W*p=gm_diag_append(text,label,text+140);gm_diag_hex(gm_diag_append(p,L(" 0x"),text+140),value);gm_diag_line(text);}
static U32 gm_diag_hash(U32 hash,const unsigned char*data,U32 size){U32 i;for(i=0;i<size;i++)hash=(hash^data[i])*16777619u;return hash;}
static void gm_diag_metadata(const W*path){
 H h;U32 high=0,low,a=GetFileAttributesW(path),error=a==0xffffffffu?GetLastError():0;
 gm_diag_step(L("FILE"),path);gm_diag_number(L("attributes"),a);if(error)gm_diag_number(L("attributes API error"),error);
 h=CreateFileW(path,0x80000000u,1,0,3,0x80,0);if(h==BAD){gm_diag_number(L("metadata open API error"),GetLastError());return;}
 low=GetFileSize(h,&high);error=low==0xffffffffu?GetLastError():0;
 gm_diag_number(L("size high"),high);gm_diag_number(L("size low"),low);if(error)gm_diag_number(L("file size API error"),error);CloseHandle(h);
}
static void gm_diag_volume(const W*path){
 U32 available[2] __attribute__((aligned(8)))={0},total[2] __attribute__((aligned(8)))={0},freebytes[2] __attribute__((aligned(8)))={0};
 gm_diag_step(L("VOLUME"),path);
 if(!GetDiskFreeSpaceExW(path,available,total,freebytes)){gm_diag_number(L("free space API error"),GetLastError());return;}
 gm_diag_number(L("available high"),available[1]);gm_diag_number(L("available low"),available[0]);gm_diag_number(L("total high"),total[1]);gm_diag_number(L("total low"),total[0]);
}
static void gm_diag_processes(void){
 H lib=LoadLibraryW(L("toolhelp.dll")),snapshot;PE p={0};U32 count=0,e;int more;
 H(*snap)(U32,U32);int(*first)(H,void*),(*next)(H,void*),(*close_snapshot)(H);
 if(!lib){gm_diag_number(L("process library API error"),GetLastError());return;}
 snap=(void*)GetProcAddressW(lib,L("CreateToolhelp32Snapshot"));first=(void*)GetProcAddressW(lib,L("Process32First"));next=(void*)GetProcAddressW(lib,L("Process32Next"));close_snapshot=(void*)GetProcAddressW(lib,L("CloseToolhelp32Snapshot"));
 if(!snap||!first||!next||!close_snapshot){gm_diag_line(L("Process diagnostic exports unavailable."));FreeLibrary(lib);return;}
 snapshot=snap(0x40000002u,0);if(snapshot==BAD||!snapshot){gm_diag_number(L("process snapshot API error"),GetLastError());FreeLibrary(lib);return;}
 p.size=sizeof p;more=first(snapshot,&p);
 while(more&&count++<64){p.exe[259]=0;gm_diag_step(L("PROCESS"),p.exe);gm_diag_number(L("process PID"),p.pid);gm_diag_number(L("process parent PID"),p.parent);p.size=sizeof p;more=next(snapshot,&p);}
 e=GetLastError();gm_diag_number(L("process enumeration end code"),e);if(count>=64)gm_diag_line(L("Process report limited to 64 entries."));
 close_snapshot(snapshot);FreeLibrary(lib);
}
static int gm_diag_filehash(const W*path,U32*size,U32*hash){
 unsigned char bytes[1024] __attribute__((aligned(8)));H h;U32 n;int ok=1;*size=0;*hash=2166136261u;
 h=CreateFileW(path,0x80000000u,1,0,3,0x80,0);if(h==BAD)return 0;
 while(1){n=0;if(!ReadFile(h,bytes,sizeof bytes,&n,0)){ok=0;break;}if(!n)break;*size+=n;if(*size>8u*1024u*1024u){ok=0;break;}*hash=gm_diag_hash(*hash,bytes,n);}
 if(!CloseHandle(h))ok=0;return ok;
}
static void gm_diag_export(const W*source,const unsigned char*expected,U32 size){
 W base[260],actual[260],wanted[260];H h;U32 i,n,offset=0,sz,hash;int ok=1;
 if(!gm_diag_path[0]||gm_diag_exports>=4)return;gm_diag_exports++;
 /* Never alter the failing file. Use the unique report name for artifacts. */
 gm_copy(base,gm_diag_path);for(i=0;base[i];i++);if(i>4)base[i-4]=0;
 gm_copy(gm_copy(actual,base),L(".evidence-"));for(i=0;actual[i];i++);actual[i++]=(W)('0'+gm_diag_exports);gm_copy(actual+i,L(".actual.bin"));
 gm_copy(gm_copy(wanted,base),L(".evidence-"));for(i=0;wanted[i];i++);wanted[i++]=(W)('0'+gm_diag_exports);gm_copy(wanted+i,L(".expected.bin"));
 gm_diag_metadata(source);
 if(gm_diag_filehash(source,&sz,&hash)){gm_diag_number(L("source diagnostic reread bytes"),sz);gm_diag_number(L("source diagnostic reread FNV1a32"),hash);}
 else gm_diag_number(L("source diagnostic reread API error"),GetLastError());
 if(CopyFileW(source,actual,1)){
  h=CreateFileW(actual,0x40000000u,0,0,3,0x80,0);
  if(h==BAD)gm_diag_number(L("evidence actual flush-open API error"),GetLastError());
  else {if(!FlushFileBuffers(h))gm_diag_number(L("evidence actual flush API error"),GetLastError());CloseHandle(h);}
  gm_diag_step(L("EVIDENCE actual"),actual);
  if(gm_diag_filehash(actual,&sz,&hash)){gm_diag_number(L("exported actual bytes"),sz);gm_diag_number(L("exported actual FNV1a32"),hash);}else gm_diag_number(L("actual evidence readback API error"),GetLastError());
 }else gm_diag_number(L("actual evidence copy API error"),GetLastError());
 h=CreateFileW(wanted,0x40000000u,0,0,1,0x80,0);
 if(h==BAD){gm_diag_number(L("expected evidence open API error"),GetLastError());return;}
 while(offset<size){U32 count=size-offset;if(count>sizeof gm_ram)count=sizeof gm_ram;n=0;
  if(!gm_ram_write(h,expected+offset,count,&n)||n!=count){gm_diag_number(L("expected evidence write API error"),GetLastError());ok=0;break;}offset+=n;}
 if(!FlushFileBuffers(h))ok=0;if(!CloseHandle(h))ok=0;
 if(ok&&gm_diag_filehash(wanted,&sz,&hash)&&sz==size&&hash==gm_diag_hash(2166136261u,expected,size))gm_diag_step(L("EVIDENCE expected verified"),wanted);
 else gm_diag_line(L("Expected evidence export incomplete or readback differs; diagnostic only."));
}
static int gm_diag_name(const W*base){
 U32 i,j;W*p=gm_copy(gm_copy(gm_diag_path,base),L("-"));
 for(i=1;i<10000;i++){for(j=0;j<8;j++)p[j]=L("0123456789ABCDEF")[(i>>(28-j*4))&15];gm_copy(p+8,L(".txt"));if(gm_absent(gm_diag_path))return 1;}return 0;
}
static void gm_diag_begin(int allow_internal){
 W base[260];U32 i,last=0,wrote=0;static const W bom[4] __attribute__((aligned(8)))={0xfeff};
 gm_diag_first[0]=gm_diag_path[0]=0;gm_diag_bad=0;gm_diag_handle=BAD;gm_diag_exports=0;
 for(i=0;gm_exe[i]&&i<230;i++){base[i]=gm_exe[i];if(base[i]=='\\')last=i+1;}base[last]=0;
 gm_copy(base+last,L("GMarket-install"));
 if(gm_diag_name(base))gm_diag_handle=CreateFileW(gm_diag_path,0x40000000u,0,0,1,0x80,0);
 if(gm_diag_handle==BAD&&allow_internal&&gm_directory(gm_recovery)){
  gm_copy(gm_copy(base,gm_recovery),L("\\GMarket-install"));
  if(gm_diag_name(base))gm_diag_handle=CreateFileW(gm_diag_path,0x40000000u,0,0,1,0x80,0);
 }
 if(gm_diag_handle==BAD){gm_diag_bad=1;gm_diag_path[0]=0;return;}
 if(!WriteFile(gm_diag_handle,bom,2,&wrote,0)||wrote!=2)gm_diag_bad=1;
 gm_diag_line(L("GMarket v2 installation diagnostics revision 6 / UTF-16LE / numeric fields hexadecimal"));
 gm_diag_step(L("Manager"),gm_exe);
 gm_diag_line(L("Short successful writes use synthetic error 0x1D; content mismatch uses 0x17."));
 gm_diag_volume(L("\\DiskA\\"));gm_diag_volume(L("\\DiskA3\\"));gm_diag_volume(L("\\DiskB\\"));
 gm_diag_metadata(gm_exe);gm_diag_metadata(L("\\DiskA\\application\\BT\\btNeoP.exe"));gm_diag_metadata(L("\\DiskA\\application\\BT\\ABH.dll"));
 gm_diag_processes();
}
static void gm_diag_finish(void){
 W*p=gm_diag_status,*end=gm_diag_status+999;
 gm_diag_step(L("RESULT"),gm_result);
 if(gm_diag_first[0])gm_diag_step(L("FIRST FAILURE (preserved after rollback)"),gm_diag_first);
 if(gm_diag_handle!=BAD){if(!CloseHandle(gm_diag_handle))gm_diag_bad=1;gm_diag_handle=BAD;}
 p=gm_diag_append(p,gm_result,end);
 if(gm_diag_first[0])p=gm_diag_append(gm_diag_append(p,L("\r\n"),end),gm_diag_first,end);
 p=gm_diag_append(p,gm_diag_bad?L("\r\nDiagnostics could not be fully saved. "):L("\r\nDiagnostics saved: "),end);
 gm_diag_append(p,gm_diag_path,end);gm_result=gm_diag_status;
}
static int gm_verify(const W*path,const unsigned char*data,U32 size){
 H h=CreateFileW(path,0x80000000u,1,0,3,0x80,0);U32 pos=0,n,i,want,e=h==BAD?GetLastError():0,differences=0,hash=2166136261u,expectedhash=gm_diag_hash(2166136261u,data,size);int ok=1;
 gm_diag_step(L("READBACK"),path);gm_diag_number(L("expected size"),size);gm_diag_number(L("expected FNV1a32"),expectedhash);
 if(h==BAD)return gm_diag_fail(L("readback open"),path,e);
 while(pos<size){want=size-pos;if(want>sizeof check)want=sizeof check;n=0;
  if(!ReadFile(h,check,want,&n,0)){e=GetLastError();gm_diag_fail(L("readback read"),path,e);ok=0;break;}
  hash=gm_diag_hash(hash,check,n);
  for(i=0;i<n;i++)if(check[i]!=data[pos+i]){
   if(!differences){gm_diag_fail(L("readback content mismatch"),path,0x17);ok=0;}
   if(differences<8){U32 j,start=i>8?i-8:0,end=i+9<n?i+9:n;W text[400] __attribute__((aligned(8)));W*p=text;
    gm_diag_number(L("mismatch absolute offset"),pos+i);gm_diag_number(L("expected byte"),data[pos+i]);gm_diag_number(L("actual byte"),check[i]);
    p=gm_diag_append(p,L("context expected: "),text+399);for(j=start;j<end;j++)p=gm_diag_hex(p,data[pos+j]);gm_diag_line(text);
    p=gm_diag_append(text,L("context actual: "),text+399);for(j=start;j<end;j++)p=gm_diag_hex(p,check[j]);gm_diag_line(text);
   }differences++;
  }
  pos+=n;if(n!=want){gm_diag_number(L("short read requested"),want);gm_diag_number(L("short read returned"),n);gm_diag_fail(L("readback short"),path,0x17);ok=0;break;}
 }
 if(pos==size){n=0;if(!ReadFile(h,check,1,&n,0)){gm_diag_fail(L("readback trailing read"),path,GetLastError());ok=0;}
  else if(n){gm_diag_fail(L("readback extra bytes"),path,0x17);ok=0;}}
 if(!CloseHandle(h)){gm_diag_fail(L("readback close"),path,GetLastError());ok=0;}
 gm_diag_number(L("observed bytes within expected length"),pos);gm_diag_number(L("observed FNV1a32"),hash);gm_diag_number(L("differing bytes within expected length"),differences);
 if(!ok)gm_diag_export(path,data,size);return ok;
}
