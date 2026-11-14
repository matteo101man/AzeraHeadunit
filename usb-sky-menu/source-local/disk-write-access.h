/* Recovery-only, temporary removal of the exact protection bit set by
 * AutoStartUp 0x11c6c. Guarded remount/retry only; no raw sector I/O, format or persistent flag. */
static H gm_access_store,gm_access_part;
static U32 gm_access_original;static int gm_access_changed;
static int(*gm_access_info)(H,void*);
static int(*gm_access_set)(H,U32);
static int gm_access_read(unsigned char*info){U32 i;for(i=0;i<296;i++)info[i]=0;*(U32*)info=296;return gm_access_info(gm_access_part,info);}
static int gm_access_begin(void){
 H core=GetModuleHandleW(L("coredll.dll"));H(*store)(const W*);H(*part)(H,const W*);
 unsigned char info[296] __attribute__((aligned(8)));U32 attrs;
 gm_access_store=gm_access_part=0;gm_access_changed=0;
 store=core?(void*)GetProcAddressW(core,L("OpenStore")):0;
 part=core?(void*)GetProcAddressW(core,L("OpenPartition")):0;
 gm_access_info=core?(void*)GetProcAddressW(core,L("GetPartitionInfo")):0;
 gm_access_set=core?(void*)GetProcAddressW(core,L("SetPartitionAttributes")):0;
 if(!store||!part||!gm_access_info||!gm_access_set){gm_diag_line(L("DiskA protection API unavailable; no attributes changed"));return 1;}
 gm_access_store=store(L("DSK1:"));if(!gm_access_store||gm_access_store==BAD){gm_access_store=0;gm_diag_number(L("OpenStore DSK1 API error; no attributes changed"),GetLastError());return 1;}
 gm_access_part=part(gm_access_store,L("Part00"));if(!gm_access_part||gm_access_part==BAD){gm_access_part=0;return gm_diag_fail(L("open DiskA partition"),L("DSK1: / Part00"),GetLastError());}
 if(!gm_access_read(info))return gm_diag_fail(L("DiskA partition info"),L("DSK1: / Part00"),GetLastError());
 /* ABI matches OEM's 296-byte PARTINFO, with attributes at byte 288. */
 ((W*)(info+4))[31]=0;((W*)(info+132))[63]=0;
 gm_diag_step(L("PARTITION name"),(W*)(info+4));gm_diag_step(L("PARTITION mounted volume"),(W*)(info+132));
 if(!samefold((W*)(info+4),L("Part00"))||(!samefold((W*)(info+132),L("DiskA"))&&!samefold((W*)(info+132),L("\\DiskA"))))return gm_diag_fail(L("partition identity mismatch; no attributes changed"),L("DSK1: / Part00"),0x57);
 attrs=*(U32*)(info+288);gm_access_original=attrs;gm_diag_number(L("DiskA partition attributes before"),attrs);
 if(!(attrs&2)){gm_diag_line(L("DiskA partition READONLY bit already clear"));return 1;}
 if(!gm_access_set(gm_access_part,attrs&~2u))return gm_diag_fail(L("clear DiskA partition READONLY"),L("DSK1: / Part00"),GetLastError());
 gm_access_changed=1;
 if(!gm_access_read(info))return gm_diag_fail(L("reread DiskA attributes after clear"),L("DSK1: / Part00"),GetLastError());
 gm_diag_number(L("DiskA partition attributes after clear"),*(U32*)(info+288));
 if(*(U32*)(info+288)!=(attrs&~2u))return gm_diag_fail(L("DiskA attribute clear not verified"),L("DSK1: / Part00"),0x17);
 gm_diag_line(L("DiskA READONLY temporarily cleared and verified; original protection restored at operation end"));return 1;
}
static int gm_access_end(void){
 unsigned char info[296] __attribute__((aligned(8)));int ok=1;
 if(gm_access_changed){
  if(!gm_access_read(info))ok=gm_diag_fail(L("read DiskA attributes before restore"),L("DSK1: / Part00"),GetLastError());
  else if(!gm_access_set(gm_access_part,(*(U32*)(info+288)&~2u)|(gm_access_original&2)))ok=gm_diag_fail(L("restore DiskA protection"),L("DSK1: / Part00"),GetLastError());
  else if(!gm_access_read(info))ok=gm_diag_fail(L("reread DiskA restored protection"),L("DSK1: / Part00"),GetLastError());
  else if((*(U32*)(info+288)&2)!=(gm_access_original&2))ok=gm_diag_fail(L("DiskA protection restore not verified"),L("DSK1: / Part00"),0x17);
  else {gm_diag_number(L("DiskA partition attributes restored"),*(U32*)(info+288));gm_diag_line(L("DiskA original READONLY protection restored and verified"));}
 }
 if(gm_access_part)CloseHandle(gm_access_part);if(gm_access_store)CloseHandle(gm_access_store);
 gm_access_part=gm_access_store=0;gm_access_changed=0;return ok;
}

static int gm_access_mount_ok=1,gm_access_remount_attempted;
static int gm_access_remount(void){H core;int(*dismount)(H),(*mount)(H);unsigned char info[296] __attribute__((aligned(8)));
 gm_access_mount_ok=1;if(gm_access_remount_attempted||!gm_access_part||!oemquiet())return 0;gm_access_remount_attempted=1;
 core=GetModuleHandleW(L("coredll.dll"));dismount=core?(void*)GetProcAddressW(core,L("DismountPartition")):0;mount=core?(void*)GetProcAddressW(core,L("MountPartition")):0;
 if(!dismount||!mount){gm_diag_line(L("DiskA remount API unavailable"));return 0;}
 if(!gm_access_read(info)||!samefold((W*)(info+132),L("DiskA")))return gm_diag_fail(L("remount partition identity check"),L("DSK1: / Part00"),0x17);
 gm_diag_line(L("NEW METHOD: dismount/mount verified DiskA partition once; no format or raw writes"));
 if(!dismount(gm_access_part))return gm_diag_fail(L("DiskA dismount"),L("DSK1: / Part00"),GetLastError());
 if(!mount(gm_access_part)&&!mount(gm_access_part)){gm_access_mount_ok=0;gm_result=L("CRITICAL: DiskA remount failed. Stay in CE recovery; no redirected startup activated.");return gm_diag_fail(L("DiskA remount"),L("DSK1: / Part00"),GetLastError());}
 if(!gm_access_read(info)||GetFileAttributesW(L("\\DiskA"))==0xffffffffu||(GetFileAttributesW(L("\\DiskA"))&16)==0){gm_access_mount_ok=0;return gm_diag_fail(L("DiskA remount verification"),L("DSK1: / Part00"),0x17);}
 gm_diag_line(L("DiskA remounted; retrying verified owner staging before relocated fallback"));return 1;
}
