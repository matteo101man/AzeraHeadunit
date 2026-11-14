"""Private CE candidate: notify clients before retiring transfer/pipe storage.
Exact version/byte guards; rotate an existing 52-byte instruction span only.
No original image modification, added code section or installation.
"""
from pathlib import Path
import hashlib,json,struct,sys
ROOT=Path(__file__).resolve().parent.parent;HERE=ROOT/'carplay-ce';OUT=HERE/'build/usbd-detach-fix';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
sha=lambda b:hashlib.sha256(b).hexdigest()
source=ROOT/'analysis/firmware/os-extracted/fs/Windows/usbd.dll';rom_path=ROOT/'analysis/firmware/original-os.nb0';base_rom=HERE/'build/hcd-short-fix/emulator-only-short-fix.nb0';base_meta=HERE/'build/hcd-short-fix/build.json'
original=source.read_bytes();rom=rom_path.read_bytes();combined=base_rom.read_bytes();hcd=json.loads(base_meta.read_text())
assert sha(original)=='1d0c1140be8a4cf4d512aae540797cb143140299e97cea9ea86da7cc5207a3d0'
assert sha(rom)=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c' and sha(combined)==hcd['privateROM_SHA256']
p=pefile.PE(data=original);assert p.OPTIONAL_HEADER.ImageBase==0xc0630000
meta=json.loads((ROOT/'analysis/carplay-research/ce-usbd/inputs/usbd.dll.json').read_text());assert meta['sha256']==sha(original)
triage=dict(path=str(source.relative_to(ROOT)),sha256=sha(original),quality='usable original ROM PE, coherent ARM routines and unwind data',machine=p.FILE_HEADER.Machine,imageBase=hex(p.OPTIONAL_HEADER.ImageBase),imports=meta['imports'],exports=[dict(name=e.name.decode(),address=hex(p.OPTIONAL_HEADER.ImageBase+e.address)) for e in p.DIRECTORY_ENTRY_EXPORT.symbols],scope='Offline original driver and disposable emulator-only candidate; no physical device or external target')
(OUT/'triage.json').write_text(json.dumps(triage,indent=2)+'\n')
def branch(at,target,condition=14,link=False):
 delta=target-at-8;assert delta%4==0 and -(1<<25)<=delta<(1<<25);return (condition<<28)|0x0a000000|(int(link)<<24)|((delta>>2)&0xffffff)
rva=0x3cc0
before=struct.pack('<13I',0xe1a04005,0xe3a0601f,0xe594301c,0xe3530000,0x11a00003,branch(0x3cd4,0x3694,1,True),0xe2844004,0xe2566001,branch(0x3ce0,0x3cc8,1),0xe1a00005,branch(0x3ce8,0x480c,14,True),0xe1a06000,branch(0x3cf0,0x3d1c))
# Callback dispatcher always returns TRUE; preserving the final return does not
# require carrying a volatile register across the pipe-retirement loop.
after=struct.pack('<13I',0xe1a00005,branch(0x3cc4,0x480c,14,True),0xe1a04005,0xe3a0601f,0xe594301c,0xe3530000,0x11a00003,branch(0x3cdc,0x3694,1,True),0xe2844004,0xe2566001,branch(0x3ce8,0x3cd0,1),0xe3a06001,branch(0x3cf0,0x3d1c))
assert p.get_data(rva,len(before))==before
offset=p.get_offset_from_rva(rva);image=bytearray(original);image[offset:offset+len(after)]=after
context=p.get_data(rva-8,len(before)+16);assert rom.count(context)==combined.count(context)==1;rom_offset=rom.find(context)+8;assert combined.find(context)+8==rom_offset
private=bytearray(combined);private[rom_offset:rom_offset+len(after)]=after
allowed=set(range(rom_offset,rom_offset+len(after)));assert all(a==b or i in allowed for i,(a,b) in enumerate(zip(combined,private)))
assert len(image)==len(original) and len(private)==len(rom)
candidate=OUT/'usbd-detach-candidate.dll';candidate.write_bytes(image);private_path=OUT/'emulator-only-detach-fix.nb0';private_path.write_bytes(private)
assert source.read_bytes()==original and rom_path.read_bytes()==rom and base_rom.read_bytes()==combined
report=dict(built=True,originalSHA256=sha(original),candidateSHA256=sha(image),originalROM_SHA256=sha(rom),baseROM_SHA256=sha(combined),privateROM_SHA256=sha(private),moduleRVA=rva,moduleFileOffset=offset,romOffset=rom_offset,beforeHex=before.hex(),afterHex=after.hex(),changedSpanBytes=52,originalUntouched=True,baseShortFixUntouched=True,addedSections=False,unwindLayoutChanged=False,installed=False,nativeTested=False,scope='Early client removal notification before original USBD pipe/transfer retirement; candidate also contains prior HCD RX fixes. Owner synchronization and hardware acceptance require separate evidence.',producerSHA256=sha(Path(__file__).read_bytes()))
(OUT/'build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['beforeHex','afterHex']},indent=2))
