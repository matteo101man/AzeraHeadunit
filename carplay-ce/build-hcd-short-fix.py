"""Build isolated HCD receive candidates and a disposable emulator ROM.
Require exact owner's bytes; change only two instruction spans; never install.
Use per-packet mode0 RX DMA. Throughput needs separate measurement.
"""
from pathlib import Path
import hashlib,json,struct,sys
ROOT=Path(__file__).resolve().parent.parent
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
HERE=Path(__file__).resolve().parent;OUT=HERE/'build/hcd-short-fix';OUT.mkdir(parents=True,exist_ok=True)
INPUT=ROOT/'analysis/firmware/os-extracted/fs/Windows/musbhcd.dll'
ROM=ROOT/'analysis/firmware/original-os.nb0'
EXPECTED='0e496a0cae94b90eacbc0eed20f945917db2af962226f5562569d21d54fd5449'
ROM_SHA='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
sha=lambda b:hashlib.sha256(b).hexdigest()
original=INPUT.read_bytes();rom=ROM.read_bytes()
assert sha(original)==EXPECTED and sha(rom)==ROM_SHA,'Unknown HCD/ROM: refuse patch'
p=pefile.PE(data=original);assert p.OPTIONAL_HEADER.ImageBase==0xc08c0000
# r6=transfer; r9=continuation output, initially zero. Continue iff
# count >= maximum AND requested total > accumulated count. A conditional CMP
# preserves a failed first comparison, making HI false. r1/r2/r3 and flags
# are scratch at C08C9C48, per the original disassembly.
decision=struct.pack('<10I',0xe5961020,0xe596301c,0xe0833001,0xe586301c,
 0xe596202c,0xe1510002,0x25962018,0x21520003,0x83a03001,0x85893000)
spans=[(0x9c20,bytes.fromhex('201096e51c3096e5182096e5033081e01c3086e5020053e10200002a000051e30130a01300308915'),decision),
 # Replace conditional enable of RX multi-packet DMA with mode0 selection.
 (0x662c,struct.pack('<I',0x83a08001),struct.pack('<I',0xe3a08000))]
image=bytearray(original);private=bytearray(rom);patches=[]
for rva,before,after in spans:
 assert len(before)==len(after) and p.get_data(rva,len(before))==before
 off=p.get_offset_from_rva(rva);image[off:off+len(after)]=after
 context=p.get_data(rva-8,len(before)+16)
 assert rom.count(context)==1,'Ambiguous or compressed ROM span: refuse'
 romoff=rom.find(context)+8;assert rom[romoff:romoff+len(before)]==before
 private[romoff:romoff+len(after)]=after
 patches.append(dict(moduleRVA=rva,moduleFileOffset=off,romOffset=romoff,beforeHex=before.hex(),afterHex=after.hex()))
assert len(image)==len(original) and len(private)==len(rom)
allowed={i for patch in patches for i in range(patch['romOffset'],patch['romOffset']+len(bytes.fromhex(patch['beforeHex'])))}
assert all(a==b or i in allowed for i,(a,b) in enumerate(zip(rom,private)))
target=OUT/'musbhcd-short-candidate.dll';target.write_bytes(image)
private_path=OUT/'emulator-only-short-fix.nb0';private_path.write_bytes(private)
assert INPUT.read_bytes()==original and ROM.read_bytes()==rom
report=dict(built=True,originalSHA256=EXPECTED,candidateSHA256=sha(image),originalROM_SHA256=ROM_SHA,
 privateROM_SHA256=sha(private),patches=patches,changedSpanBytes=sum(len(a) for _,_,a in spans),
 originalUntouched=True,nativeBootTested=False,installed=False,RXPolicy='DMA mode0 per packet; TX unchanged',
 scope='Isolated receive completion / per-packet DMA candidate. Physical throughput, hardware acceptance and full CarPlay remain unproven.',
 producerSHA256=sha(Path(__file__).read_bytes()))
(OUT/'build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
