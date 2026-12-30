"""Build ARM ELF (Cortex-A8 ARMv7-A default, or ARMv4T) and package its ARM code as a CE PE with HIGHLOW relocations.
Requires the local Zig, pyelftools and pefile tools. Never runs the device executable.
"""
from pathlib import Path
import re, struct, subprocess, sys, hashlib, json, argparse
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'analysis'/'collector-tools'))
from elftools.elf.elffile import ELFFile
import pefile
SRC=Path(__file__).resolve().parent
parser=argparse.ArgumentParser()
parser.add_argument('--component',choices=['app','manager','mim-test','nav-test','controller-test','display-test','pcm-test','pcm-in-test','speech-output-test','speech-assets-test','speech-library-test','speech-store-test','speech-vad-test','speech-name-test','speech-root-test','speech-ppl-test','speech-dialogue-test','speech-engine-test','speech-session-test','speech-run-test','speech-stop-test','speech-result-test','speech-listen-test','speech-qdc-test','speech-entry-test','speech-flow-test','speech-next-test','speech-history-test','speech-render-test','speech-play-test','speech-frame-test','speech-turn-test','speech-worker-test','speech-collection-test','speech-controller-test','speech-shutdown-test','speech-collect-shutdown-test','speech-retire-test','vui-route-test','vui-shutdown-test'],default='app')
parser.add_argument('--cpu',choices=['arm7tdmi','cortex-a8'],default='cortex-a8')
parser.add_argument('--opt',choices=['O1','O2','Os'],default='O2')
parser.add_argument('--no-gc-sections',action='store_true')
args=parser.parse_args()
source=SRC/{'app':'collector.c','manager':'manager.c','mim-test':'mim-test.c','nav-test':'nav-test.c','controller-test':'controller-test.c','display-test':'display-test.c','pcm-test':'pcm-test.c','pcm-in-test':'pcm-in-test.c','speech-output-test':'speech-output-test.c','speech-assets-test':'speech-assets-test.c','speech-library-test':'speech-library-test.c','speech-store-test':'speech-store-test.c','speech-vad-test':'speech-vad-test.c','speech-name-test':'speech-name-test.c','speech-root-test':'speech-root-test.c','speech-ppl-test':'speech-ppl-test.c','speech-dialogue-test':'speech-dialogue-test.c','speech-engine-test':'speech-engine-test.c','speech-session-test':'speech-session-test.c','speech-run-test':'speech-run-test.c','speech-stop-test':'speech-stop-test.c','speech-result-test':'speech-result-test.c','speech-listen-test':'speech-listen-test.c','speech-qdc-test':'speech-qdc-test.c','speech-entry-test':'speech-entry-test.c','speech-flow-test':'speech-flow-test.c','speech-next-test':'speech-next-test.c','speech-history-test':'speech-history-test.c','speech-render-test':'speech-render-test.c','speech-play-test':'speech-play-test.c','speech-frame-test':'speech-frame-test.c','speech-turn-test':'speech-turn-test.c','speech-worker-test':'speech-worker-test.c','speech-collection-test':'speech-collection-test.c','speech-controller-test':'speech-controller-test.c','speech-shutdown-test':'speech-shutdown-test.c','speech-collect-shutdown-test':'speech-collect-shutdown-test.c','speech-retire-test':'speech-retire-test.c','vui-route-test':'vui-route-test.c','vui-shutdown-test':'vui-shutdown-test.c'}[args.component]
exename={'app':'GMarket.exe','manager':'GMarketManage.exe','mim-test':'GMarketMimTest.exe','nav-test':'GMarketNavTest.exe','controller-test':'GMarketControllerTest.exe','display-test':'GMarketDisplayTest.exe','pcm-test':'GMarketPcmTest.exe','pcm-in-test':'GMarketPcmInTest.exe','speech-output-test':'GMarketSpeechOutputTest.exe','speech-assets-test':'GMarketSpeechAssetsTest.exe','speech-library-test':'GMarketSpeechLibraryTest.exe','speech-store-test':'GMarketSpeechStoreTest.exe','speech-vad-test':'GMarketSpeechVadTest.exe','speech-name-test':'GMarketSpeechNameTest.exe','speech-root-test':'GMarketSpeechRootTest.exe','speech-ppl-test':'GMarketSpeechPplTest.exe','speech-dialogue-test':'GMarketSpeechDialogueTest.exe','speech-engine-test':'GMarketSpeechEngineTest.exe','speech-session-test':'GMarketSpeechSessionTest.exe','speech-run-test':'GMarketSpeechRunTest.exe','speech-stop-test':'GMarketSpeechStopTest.exe','speech-result-test':'GMarketSpeechResultTest.exe','speech-listen-test':'GMarketSpeechListenTest.exe','speech-qdc-test':'GMarketSpeechQdcTest.exe','speech-entry-test':'GMarketSpeechEntryTest.exe','speech-flow-test':'GMarketSpeechFlowTest.exe','speech-next-test':'GMarketSpeechNextTest.exe','speech-history-test':'GMarketSpeechHistoryTest.exe','speech-render-test':'GMarketSpeechRenderTest.exe','speech-play-test':'GMarketSpeechPlayTest.exe','speech-frame-test':'GMarketSpeechFrameTest.exe','speech-turn-test':'GMarketSpeechTurnTest.exe','speech-worker-test':'GMarketSpeechWorkerTest.exe','speech-collection-test':'GMarketSpeechCollectionTest.exe','speech-controller-test':'GMarketSpeechControllerTest.exe','speech-shutdown-test':'GMarketSpeechShutdownTest.exe','speech-collect-shutdown-test':'GMarketSpeechCollectShutdownTest.exe','speech-retire-test':'GMarketSpeechRetireTest.exe','vui-route-test':'GMarketVuiRouteTest.exe','vui-shutdown-test':'GMarketVuiShutdownTest.exe'}[args.component]
reportname={'app':'build-validation.json','manager':'manager-build-validation.json','mim-test':'mim-test-build-validation.json','nav-test':'nav-test-build-validation.json','controller-test':'controller-test-build-validation.json','display-test':'display-test-build-validation.json','pcm-test':'pcm-test-build-validation.json','pcm-in-test':'pcm-in-test-build-validation.json','speech-output-test':'speech-output-test-build-validation.json','speech-assets-test':'speech-assets-test-build-validation.json','speech-library-test':'speech-library-test-build-validation.json','speech-store-test':'speech-store-test-build-validation.json','speech-vad-test':'speech-vad-test-build-validation.json','speech-name-test':'speech-name-test-build-validation.json','speech-root-test':'speech-root-test-build-validation.json','speech-ppl-test':'speech-ppl-test-build-validation.json','speech-dialogue-test':'speech-dialogue-test-build-validation.json','speech-engine-test':'speech-engine-test-build-validation.json','speech-session-test':'speech-session-test-build-validation.json','speech-run-test':'speech-run-test-build-validation.json','speech-stop-test':'speech-stop-test-build-validation.json','speech-result-test':'speech-result-test-build-validation.json','speech-listen-test':'speech-listen-test-build-validation.json','speech-qdc-test':'speech-qdc-test-build-validation.json','speech-entry-test':'speech-entry-test-build-validation.json','speech-flow-test':'speech-flow-test-build-validation.json','speech-next-test':'speech-next-test-build-validation.json','speech-history-test':'speech-history-test-build-validation.json','speech-render-test':'speech-render-test-build-validation.json','speech-play-test':'speech-play-test-build-validation.json','speech-frame-test':'speech-frame-test-build-validation.json','speech-turn-test':'speech-turn-test-build-validation.json','speech-worker-test':'speech-worker-test-build-validation.json','speech-collection-test':'speech-collection-test-build-validation.json','speech-controller-test':'speech-controller-test-build-validation.json','speech-shutdown-test':'speech-shutdown-test-build-validation.json','speech-collect-shutdown-test':'speech-collect-shutdown-test-build-validation.json','speech-retire-test':'speech-retire-test-build-validation.json','vui-route-test':'vui-route-test-build-validation.json','vui-shutdown-test':'vui-shutdown-test-build-validation.json'}[args.component]
BUILD=SRC/'build'/args.component; BUILD.mkdir(parents=True,exist_ok=True)
OUT=SRC.parent/'GMarket-replacement-v1-candidate';OUT.mkdir(exist_ok=True)
ZIG=ROOT/'analysis'/'collector-tools'/'ziglang'/'zig.exe'
for wire in ('shared/bridge_protocol.h','shared/file_transfer.h','shared/wifi_control.h','ce/mailbox.h','ce/wifi_mailbox.h','network/service-api.h'):
    assert (SRC/'runtime/phone-bridge'/wire).read_bytes()==(ROOT/'phone-bridge'/wire).read_bytes(), 'Run sync-phone-wire.py before building: '+wire
for name in ('screen-control.h','screen-control.c','app-control.h','app-control.c','video-frame.h','video-frame.c','ce-frame-reader.h','ce-frame-reader.c','projection-input.h','projection-input.c','ce-projection-client.h','ce-projection-client.c','ce-projection-bound.h','ce-projection-bound.c'):
    assert (SRC/'runtime/carplay'/name).read_bytes()==(ROOT/'carplay-ce'/name).read_bytes(), 'CarPlay control mirror differs: '+name
BASE=0x10000
def align(n,a):return (n+a-1)&~(a-1)
def source_tree(path,seen=None):
    seen=set() if seen is None else seen
    path=path.resolve()
    if path in seen:return ''
    seen.add(path);text=path.read_text()
    for include in re.findall(r'^#include "([^"]+)"',text,re.M):
        text+='\n'+source_tree(path.parent/include,seen)
    return text
if args.component=='manager':
    app=OUT/'GMarket.exe';assert app.is_file(),'Build app first'
    header=[]
    for name,path in [('gmm_payload',app),('gmm_factory_config',ROOT/'My Device/DiskA/application/systemCfg.xml')]:
        data=path.read_bytes();header.append('static const unsigned char '+name+'[]={')
        header.extend(','.join('0x%02x'%b for b in data[i:i+24])+',' for i in range(0,len(data),24))
        header.append('};')
    (SRC/'maintenance/payload.h').write_text('\n'.join(header)+'\n')
included=set();combined_source=source_tree(source,included)
source_hashes={str(p.relative_to(SRC)).replace('\\','/'):hashlib.sha256(p.read_bytes()).hexdigest() for p in included}
names=re.findall(r'extern\s+[^;\n]*?\b(\w+)\s*\(',combined_source)
names=list(dict.fromkeys(names))
asm=['.syntax unified','.arm','.section .text.api,"ax",%progbits']
for i,name in enumerate(names):
    asm += [f'.global {name}',f'.type {name},%function',f'{name}:',f'ldr ip, =iat_{i}','ldr ip, [ip]','bx ip','.ltorg']
asm += ['.section .idata,"aw",%progbits','.balign 8','imports:',
        '.long ilt-0x10000,0,0,dllname-0x10000,iat-0x10000','.long 0,0,0,0,0','ilt:']
asm += [f'.long hint_{i}-0x10000' for i in range(len(names))]+['.long 0','iat:']
for i in range(len(names)):asm += [f'iat_{i}:',f'.long hint_{i}-0x10000']
asm += ['.long 0','dllname:','.asciz "coredll.dll"']
for i,name in enumerate(names):asm += ['.balign 2',f'hint_{i}:','.short 0',f'.asciz "{name}"']
(BUILD/'imports.s').write_text('\n'.join(asm)+'\n')
(BUILD/'layout.ld').write_text('''ENTRY(CollectorEntry)
SECTIONS {
 . = 0x11000;
 .text : { *(.text*) *(.rodata*) }
 . = ALIGN(4096);
 .data : { *(.data*) }
 .bss : { *(.bss*) *(COMMON) }
 . = ALIGN(4096);
 .idata : { KEEP(*(.idata)) }
 /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment*) *(.note*) }
}
''')
# Cortex-A8 (TI OMAP3530):
#  +no_movt: keep all symbol relocations R_ARM_ABS32 (PE HIGHLOW); immediate movw stays enabled.
#  -neon-vfp3-vfp2: avoid NEON d16-d31 usage because WinCE 6.0 kernel.dll only saves/restores d0-d15.
zig_cpu={'arm7tdmi':'arm7tdmi','cortex-a8':'cortex_a8+no_movt+strict_align-neon-vfp3-vfp2'}[args.cpu]
use_gc=not args.no_gc_sections
common=[str(ZIG),'cc','-target','arm-freestanding-eabi',f'-mcpu={zig_cpu}','-marm']
def command(args):
    r=subprocess.run(args,cwd=BUILD,capture_output=True,text=True)
    if r.returncode:raise RuntimeError(r.stdout+r.stderr)
    if r.stderr:print(r.stderr)
gc_cc=['-ffunction-sections','-fdata-sections'] if use_gc else []
gc_ld=['--gc-sections'] if use_gc else []
command(common+[f'-{args.opt}','-ffreestanding','-fshort-wchar','-fno-builtin','-fno-pic','-fno-stack-protector','-fno-unwind-tables','-fno-asynchronous-unwind-tables']+gc_cc+['-c',str(source),'-o','collector.o'])
command(common+['-c','imports.s','-o','imports.o'])
command([str(ZIG),'build-exe','collector.o','imports.o','-target','arm-freestanding-eabi',f'-mcpu={zig_cpu}','-T','layout.ld','--emit-relocs','-femit-bin=collector.elf','-fentry=CollectorEntry']+gc_ld)
with (BUILD/'collector.elf').open('rb') as f:
    elf=ELFFile(f);syms=elf.get_section_by_name('.symtab')
    unresolved=[s.name for s in syms.iter_symbols() if s['st_shndx']=='SHN_UNDEF' and s.name]
    assert not unresolved,unresolved
    sections=[]
    for name,flags in [('.text',0x60000020),('.data',0xc0000040),('.idata',0xc0000040)]:
        sec=elf.get_section_by_name(name);data=sec.data();vs=sec['sh_size']
        if name=='.data':
            bss=elf.get_section_by_name('.bss')
            vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr'])
        sections.append(dict(name=name,rva=sec['sh_addr']-BASE,data=data,vs=vs,flags=flags))
    relocs=[];types={}
    for sec in elf.iter_sections():
        if sec['sh_type']!='SHT_REL':continue
        target=elf.get_section(sec['sh_info'])
        if not target['sh_flags'] & 2:continue # Debug metadata is not loaded into the PE.
        if target.name=='.idata':continue # These entries are RVAs, never relocate them.
        assert target.name in ('.text','.data'),target.name
        for r in sec.iter_relocations():
            t=r['r_info_type'];types[t]=types.get(t,0)+1
            if t==2:
                assert target['sh_addr'] <= r['r_offset'] < target['sh_addr']+target['sh_size']
                relocs.append(r['r_offset']-BASE) # R_ARM_ABS32 -> PE HIGHLOW
            elif t not in (0,3,28,29):raise ValueError(f'Unsupported relocation {t} at {r["r_offset"]:#x}')
    entry=elf.header['e_entry']-BASE
relocdata=b''
for page in sorted({x&~4095 for x in relocs}):
    values=[0x3000|(x&4095) for x in sorted(set(relocs)) if x&~4095==page]
    if len(values)&1:values.append(0)
    relocdata+=struct.pack('<II',page,8+len(values)*2)+struct.pack('<'+'H'*len(values),*values)
last=sections[-1];rrva=align(last['rva']+last['vs'],4096)
sections.append(dict(name='.reloc',rva=rrva,data=relocdata,vs=len(relocdata),flags=0x42000040))
headersize=align(0x80+24+224+len(sections)*40,512)
rawpos=headersize
for sec in sections:
    sec['raw']=rawpos;sec['rawsize']=align(len(sec['data']),512);rawpos+=sec['rawsize']
header=bytearray(headersize);header[:2]=b'MZ';struct.pack_into('<I',header,0x3c,0x80)
header[0x80:0x84]=b'PE\0\0'
struct.pack_into('<HHIIIHH',header,0x84,0x1c2,len(sections),0,0,0,224,0x102)
o=0x98;struct.pack_into('<HBBIIIIII',header,o,0x10b,1,0,sections[0]['rawsize'],sum(s['rawsize'] for s in sections[1:]),0,entry,sections[0]['rva'],sections[1]['rva'])
struct.pack_into('<III',header,o+28,BASE,4096,512)
struct.pack_into('<HHHHHH',header,o+40,4,0,1,0,4,2)
struct.pack_into('<IIII',header,o+52,0,align(rrva+len(relocdata),4096),headersize,0)
struct.pack_into('<HH',header,o+68,9,0)
struct.pack_into('<IIIIII',header,o+72,0x100000,0x10000,0x100000,0x1000,0,16)
idata=sections[2];struct.pack_into('<II',header,o+96+8,idata['rva'],40)
struct.pack_into('<II',header,o+96+5*8,rrva,len(relocdata))
for i,sec in enumerate(sections):
    pos=o+224+i*40;header[pos:pos+8]=sec['name'].encode().ljust(8,b'\0')
    struct.pack_into('<IIIIIIHHI',header,pos+8,sec['vs'],sec['rva'],sec['rawsize'],sec['raw'],0,0,0,0,sec['flags'])
image=bytes(header)+b''.join(s['data'].ljust(s['rawsize'],b'\0') for s in sections)
exe=OUT/exename;exe.write_bytes(image)
pe=pefile.PE(data=image)
assert pe.FILE_HEADER.Machine==0x1c2 and pe.OPTIONAL_HEADER.Subsystem==9
actual=[x.name.decode() for d in pe.DIRECTORY_ENTRY_IMPORT for x in d.imports]
assert actual==names,(actual,names)
assert len(pe.DIRECTORY_ENTRY_IMPORT)==1 and pe.DIRECTORY_ENTRY_IMPORT[0].dll.lower()==b'coredll.dll'
parsed=[e.rva for b in pe.DIRECTORY_ENTRY_BASERELOC for e in b.entries if e.type==3]
assert sorted(parsed)==sorted(set(relocs))
assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')], pe.get_warnings()
assert all(hashlib.sha256((SRC/name).read_bytes()).hexdigest()==digest for name,digest in source_hashes.items()),'Source changed during build'
report=dict(file=str(exe),bytes=len(image),sha256=hashlib.sha256(image).hexdigest(),cpu=args.cpu,mcpu=zig_cpu,opt=args.opt,gcSections=use_gc,sourceFilesSHA256=source_hashes,machine='ARM/Thumb interworking 0x1c2',subsystem='Windows CE GUI 9',entry=hex(BASE+entry),imports=names,highlow_relocations=len(parsed),elf_relocation_types=types,device_tested=False)
(OUT/reportname).write_text(json.dumps(report,indent=2)+'\n')
rom=pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll'))
exports={e.name.decode() for e in rom.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
missing=sorted(set(names)-exports)
assert not missing,missing
report['originalROMImportsVerified']=True
report['takeoverEnabled']=False
(OUT/reportname).write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'file':str(exe),'bytes':len(image),'imports':len(names),'originalROMImportsVerified':True,'takeoverEnabled':False},indent=2))
