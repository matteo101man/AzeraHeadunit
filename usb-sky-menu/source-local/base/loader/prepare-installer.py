from pathlib import Path
import hashlib
ROOT=Path(__file__).resolve().parents[2];SRC=Path(__file__).resolve().parent
code=(SRC.parent/'source-v10/installer.c').read_text(encoding='utf-8')
code=code.replace('#define BAD', 'void __aeabi_memclr4(void*p,U32 n){volatile unsigned char*s=p;while(n--)*s++=0;}\n#define BAD')
code=code.replace('extern int DeleteFileW','extern int MoveFileW(const W*,const W*);\nextern H LoadLibraryW(const W*);\nextern void* GetProcAddressW(H,const W*);\nextern int FreeLibrary(H);\nextern int DeleteFileW')
code=code.replace('static int exact(void){H h=CreateFileW(target,','static int exactbytes(const W*path,const unsigned char*bytes,U32 size){H h=CreateFileW(path,')
start=code.index('static int exactbytes(');end=code.index('static void install(',start)
code=code[:start]+code[start:end].replace('sizeof payload','size').replace('payload[p+i]','bytes[p+i]')+code[end:]
prior=(ROOT/'analysis/device-results/safe-menu-car-20261007/installed-loader-before-update.dll').read_bytes()
assert hashlib.sha256(prior).hexdigest()=='aac15ddd5a91840b93c0ef6d93397e66b89c6a01fd80f8c811e0d2c51c7e42be'
(SRC/'legacy-payload.h').write_text('static const unsigned char initial_safe_payload[] __attribute__((aligned(8)))={'+','.join(map(str,prior))+'};\n')
feedback=(ROOT/'analysis/device-results/safe-menu-car-20261007/car-feedback-loader-before-bt-routing.dll').read_bytes()
assert hashlib.sha256(feedback).hexdigest()=='eb718e4845846f81ddc92496938df828bb61913c7766fa91804d8be5dfdbb597'
with (SRC/'legacy-payload.h').open('a') as f:f.write('static const unsigned char feedback_safe_payload[] __attribute__((aligned(8)))={'+','.join(map(str,feedback))+'};\n')
routing=(ROOT/'analysis/device-results/safe-menu-car-20261007/bt-routing-loader-before-menu.dll').read_bytes()
assert hashlib.sha256(routing).hexdigest()=='6039db4a1c126ae4081c757da97698e705a8dbda0f954c78a8a34e78d1ffa1b2'
with (SRC/'legacy-payload.h').open('a') as f:f.write('static const unsigned char routing_safe_payload[] __attribute__((aligned(8)))={'+','.join(map(str,routing))+'};\n')
menu=(ROOT/'analysis/device-results/safe-menu-car-20261007/bt-menu-loader-before-background-read.dll').read_bytes()
assert hashlib.sha256(menu).hexdigest()=='448e91ada23c5d3986e2be4712701347f71bbf61161270afa049ba03adf1abac'
with (SRC/'legacy-payload.h').open('a') as f:f.write('static const unsigned char menu_safe_payload[] __attribute__((aligned(8)))={'+','.join(map(str,menu))+'};\n')
background=(ROOT/'analysis/device-results/safe-menu-car-20261007/bt-background-loader-before-diagnostics.dll').read_bytes()
assert hashlib.sha256(background).hexdigest()=='09177c18ed2503417e5acec3f54b6f0b238d217d0ee55cd87ec1b02d7074e198'
with (SRC/'legacy-payload.h').open('a') as f:f.write('static const unsigned char background_safe_payload[] __attribute__((aligned(8)))={'+','.join(map(str,background))+'};\n')
diagnostics=(ROOT/'analysis/device-results/safe-menu-car-20261007/bt-diagnostics-loader-before-live-state.dll').read_bytes()
assert hashlib.sha256(diagnostics).hexdigest()=='2f54e95d984f8b8e7a7a9473d41ded2cc047cf243fbb79fb94d860c5e3e1e1dc'
with (SRC/'legacy-payload.h').open('a') as f:f.write('static const unsigned char diagnostics_safe_payload[] __attribute__((aligned(8)))={'+','.join(map(str,diagnostics))+'};\n')
live=(ROOT/'analysis/device-results/safe-menu-car-20261007/live-status-loader-before-heron-splash.dll').read_bytes()
assert hashlib.sha256(live).hexdigest()=='3abe133e24de9c15daf56ac84a307bcf8419759b1faf6e8e38ac979e73dba6bd'
with (SRC/'legacy-payload.h').open('a') as f:f.write('static const unsigned char live_safe_payload[] __attribute__((aligned(8)))={'+','.join(map(str,live))+'};\n')
heron=(ROOT/'analysis/device-results/safe-menu-car-20261007/heron-loader-before-responsive-status.dll').read_bytes()
assert hashlib.sha256(heron).hexdigest()=='2f431d3300dba23f39f53eb29ce013bf33d17269b684a8890e1639c55449969c'
with (SRC/'legacy-payload.h').open('a') as f:f.write('static const unsigned char heron_safe_payload[] __attribute__((aligned(8)))={'+','.join(map(str,heron))+'};\n')
code=code.replace('#include "payload.h"','#include "payload.h"\n#include "legacy-payload.h"')
start=code.index('static void install(void)');end=code.index('static void uninstall(void)',start)
code=code[:start]+r'''
static int exactpath(const W*path){return exactbytes(path,payload,sizeof payload);}
static int exact(void){return exactpath(target);}
static int recognized(void){return exact()||exactbytes(target,initial_safe_payload,sizeof initial_safe_payload)||exactbytes(target,feedback_safe_payload,sizeof feedback_safe_payload)||exactbytes(target,routing_safe_payload,sizeof routing_safe_payload)||exactbytes(target,menu_safe_payload,sizeof menu_safe_payload)||exactbytes(target,background_safe_payload,sizeof background_safe_payload)||exactbytes(target,diagnostics_safe_payload,sizeof diagnostics_safe_payload)||exactbytes(target,live_safe_payload,sizeof live_safe_payload)||exactbytes(target,heron_safe_payload,sizeof heron_safe_payload);}
static const W*pending=L("\\DiskA3\\Isv\\MatMessage.safe-pending-v1");
static const W*failed=L("\\DiskA3\\Isv\\MatMessage.safe-failed-v1");
typedef struct {U32 size,usage,pid;void*heap;U32 module,threads,parent;int priority;U32 flags;W exe[260];U32 membase,key;} PE;
static int samefold(const W*a,const W*b){W x,y;do{x=*a++;y=*b++;if(x>='A'&&x<='Z')x+=32;if(y>='A'&&y<='Z')y+=32;if(x!=y)return 0;}while(x);return 1;}
static int oemquiet(void){H lib=LoadLibraryW(L("toolhelp.dll")),s;PE p={0};int quiet=1,next;
 H(*snap)(U32,U32);int(*first)(H,void*),(*more)(H,void*),(*close_snapshot)(H);
 if(!lib)return 0;
 snap=(void*)GetProcAddressW(lib,L("CreateToolhelp32Snapshot"));first=(void*)GetProcAddressW(lib,L("Process32First"));more=(void*)GetProcAddressW(lib,L("Process32Next"));close_snapshot=(void*)GetProcAddressW(lib,L("CloseToolhelp32Snapshot"));
 if(!snap||!first||!more||!close_snapshot){FreeLibrary(lib);return 0;}
 s=snap(0x40000002u,0);if(s==BAD||!s){FreeLibrary(lib);return 0;}p.size=sizeof p;
 if(!first(s,&p)){close_snapshot(s);FreeLibrary(lib);return 0;}
 do{const W*name=p.exe,*q=p.exe;p.exe[259]=0;while(*q){if(*q=='\\')name=q+1;q++;}
 if(samefold(name,L("HGAMedia.exe"))||samefold(name,L("UComH_New.exe"))){quiet=0;break;}p.size=sizeof p;next=more(s,&p);}while(next);
 /* ERROR_NO_MORE_FILES is required: enumeration failures must fail closed. */
 if(quiet&&GetLastError()!=18)quiet=0;if(!close_snapshot(s))quiet=0;FreeLibrary(lib);return quiet;
}
static void install(void){H h;U32 n=0,attr;int ok;
 if(GetFileAttributesW(target)!=0xffffffffu){msg(L("Active MatMessage.dll already exists. Choose NO in this installer to remove a recognized safe loader first. Unknown hooks require splash recovery. Nothing overwritten."),0);return;}
 if(GetFileAttributesW(pending)!=0xffffffffu||GetFileAttributesW(failed)!=0xffffffffu){msg(L("A previous staging file exists. Installation stopped; preserve it for diagnosis. Nothing overwritten."),0);return;}
 if(!oemquiet()){msg(L("Hyundai media/controller is running, or process enumeration failed. Install only from the CE recovery desktop before those applications start."),0);return;}
 attr=GetFileAttributesW(folder);if(attr==0xffffffffu){if(!CreateDirectoryW(folder,0)){fail(L("Could not create Isv folder."));return;}}else if(!(attr&16)){msg(L("Isv is not a directory. Nothing changed."),0);return;}
 logline(L("INSTALL stage inactive filename; preserve all existing quarantine files."));if(logbad)return;
 h=CreateFileW(pending,0x40000000u,0,0,1,0x80,0);if(h==BAD){fail(L("Could not create inactive staging file."));return;}
 ok=WriteFile(h,payload,sizeof payload,&n,0)&&n==sizeof payload;if(!FlushFileBuffers(h))ok=0;if(!CloseHandle(h))ok=0;if(ok)ok=exactpath(pending);
 if(!ok){fail(L("Staging verification failed. Inactive file retained for diagnosis; no active boot DLL created."));return;}
 logline(L("STAGE PASS byte-for-byte readback and flush; about to activate by rename."));if(logbad)return;
 if(!oemquiet()||GetFileAttributesW(target)!=0xffffffffu){msg(L("Activation refused: Hyundai started or an active hook appeared. Inactive staging file retained."),0);return;}
 if(!MoveFileW(pending,target)){fail(L("Activation rename failed. Inactive file retained; no overwrite requested."));return;}
 if(!exact()){logline(L("ACTIVE readback failed; attempting quarantine."));if(!MoveFileW(target,failed))fail(L("CRITICAL: could not quarantine failed active hook. Do not restart; use the CE recovery desktop to rename MatMessage.dll out of the boot path."));else msg(L("Active readback failed. Hook quarantined; nothing will load at boot."),0);return;}
 logline(L("INSTALL PASS small loader verified. Large app remains on USB and loads only on tap."));
 msg(L("Small Homebrew launcher installed and verified. Keep AzeraSafeMenu-v1 on DiskB to open the app. Hyundai can start without the USB.\r\nUse NO in this installer to remove this exact loader.\r\nKeep the damaged v7 quarantine file for diagnosis."),0);
}
''' +code[end:]
# One installer removes the current or original known safe loader only.
# Installation verification still requires its exact CURRENT payload.
code=code.replace('if(!exact()){fail(L("Uninstall refused: menu plugin is missing or differs from this installer. Nothing deleted."));return;}', 'if(!oemquiet()){msg(L("Hyundai media/controller is running, or enumeration failed. Remove only from the CE recovery desktop."),0);return;}\n if(!recognized()){fail(L("Uninstall refused: not a recognized safe loader. Nothing deleted."));return;}')
code=code.replace('Remove the exact matching MatMessage.dll from the dedicated DiskA3 folder?', 'Remove the recognized safe MatMessage.dll from DiskA3/Isv?')
code=code.replace(' if(!DeleteFileW(target))', ' if(!oemquiet()||!recognized()){msg(L("Removal refused: factory processes started or loader changed after confirmation. Nothing deleted."),0);return;}\n if(!DeleteFileW(target))')
code=code.replace('NO: uninstall the exact matching menu plugin.', 'NO: remove a recognized current or initial safe loader.')
# Aligned buffers are required by this CE filesystem's WriteFile implementation.
start=code.index('static void logline(');end=code.index('static int msg(',start)
code=code[:start]+'''static void logline(const W*s){W text[512] __attribute__((aligned(8)));U32 i=0,n;if(logh==BAD)return;while(s[i]&&i<509){text[i]=s[i];i++;}text[i++]=13;text[i++]=10;if(!WriteFile(logh,text,i*2,&n,0)||n!=i*2)logbad=1;if(!FlushFileBuffers(logh))logbad=1;}\n'''+code[end:]
code=code.replace('unsigned char bom[2]={255,254};','unsigned char bom[2] __attribute__((aligned(8)))={255,254};')
code=code.replace('Azera Hyundai Homebrew Radio v10.','Azera safe launcher v1.')
code=code.replace('YES: install the Hyundai menu plugin in a NEW DiskA3/Isv folder.','YES: install the small, staged Homebrew launcher in DiskA3/Isv.')
(SRC/'installer.c').write_text(code,encoding='utf-8')
builder=(SRC.parent/'source-v10/build-installer.py').read_text(encoding='utf-8').replace('AzeraSkyMenu-v10','AzeraSafeMenu-v1').replace('v10-installer-build-validation','safe-installer-build-validation')
builder=builder.replace("runner=SRC/'build-one.py'", '''code=code.replace("assert not pe.get_warnings(),pe.get_warnings()", "assert all(w == 'Imported symbols contain entries typical of packed executables.' for w in pe.get_warnings()),pe.get_warnings()")
proof="""names=list(dict.fromkeys(names))
original=pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll'))
exports={e.name.decode() for e in original.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
assert set(names)<=exports, 'Missing original coredll imports: '+str(set(names)-exports)
toolhelp=pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/toolhelp.dll'))
exports={e.name.decode() for e in toolhelp.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
assert {'CreateToolhelp32Snapshot','Process32First','Process32Next','CloseToolhelp32Snapshot'}<=exports
"""
code=code.replace('names=list(dict.fromkeys(names))',proof)
code=code.replace('report=dict(', 'report=dict(original_coredll_named_imports_verified=True,original_toolhelp_dynamic_exports_verified=True,')
runner=SRC/'build-one.py' ''')
(SRC/'build-installer.py').write_text(builder,encoding='utf-8')
