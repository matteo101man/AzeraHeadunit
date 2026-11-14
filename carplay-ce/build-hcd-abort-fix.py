"""Version-guarded private HCD active AbortQueue destructor fix. No installation."""
from pathlib import Path
import hashlib,json,struct,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;OUT=HERE/'build/hcd-abort-fix';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
original=ROOT/'analysis/firmware/os-extracted/fs/Windows/musbhcd.dll';base=HERE/'build/hcd-short-fix/musbhcd-short-candidate.dll';base_meta=HERE/'build/hcd-short-fix/build.json';rom=HERE/'build/usbd-detach-fix/emulator-only-detach-fix.nb0';rom_meta=HERE/'build/usbd-detach-fix/build.json'
hcd=json.loads(base_meta.read_text());usbd=json.loads(rom_meta.read_text());assert sha(original)==hcd['originalSHA256'] and sha(base)==hcd['candidateSHA256'] and sha(rom)==usbd['privateROM_SHA256']
p=pefile.PE(str(original));image=bytearray(base.read_bytes());private=bytearray(rom.read_bytes())
assert p.get_data(0x7384,8)==struct.pack('<2I',0xe5900064,0xe12fff1e)
# All three callers' native pipe vtables use exactly that pure +0x64 getter.
for table,close in [(0x2560,0xc08c8624),(0x2628,0xc08c7e30),(0x2670,0xc08c8398)]:
 assert struct.unpack('<I',p.get_data(table+8,4))[0]==close and struct.unpack('<I',p.get_data(table+0x40,4))[0]==0xc08c7384
def bl(at,target):return 0xeb000000|(((target-at-8)//4)&0xffffff)
rva=0x7614;before=p.get_data(rva,76)
# Preserve Abort -> Sleep(2) -> Complete, then invoke the same virtual deleting
# destructor used by the queued path and normal completion. The two redundant
# pure getter calls become one direct field load. Existing stack/unwind unchanged.
after=struct.pack('<19I',0xe594006c,bl(0x7618,0x8e78),0xe3a00002,bl(0x7620,0x10990),0xe594006c,bl(0x7628,0x930c),0xe594006c,0xe5903000,0xe3a01001,0xe5933000,0xe1a0e00f,0xe12fff13,0xe3a05000,0xe584506c,0xe5940064,0xe5805004,0xe1a00000,0xe1a00000,0xe1a00000)
off=p.get_offset_from_rva(rva);assert bytes(image[off:off+76])==before
context=p.get_data(rva-8,92);assert bytes(private).count(context)==1;romoff=bytes(private).find(context)+8
image[off:off+76]=after;private[romoff:romoff+76]=after
assert len(image)==len(base.read_bytes()) and len(private)==len(rom.read_bytes())
assert private[:romoff]==rom.read_bytes()[:romoff] and private[romoff+76:]==rom.read_bytes()[romoff+76:]
candidate=OUT/'musbhcd-abort-candidate.dll';candidate.write_bytes(image);target=OUT/'emulator-only-abort-fix.nb0';target.write_bytes(private)
files=[original,base,base_meta,rom,rom_meta,Path(__file__)];pins={str(f.relative_to(ROOT)):sha(f) for f in files}
report=dict(built=True,originalSHA256=sha(original),baseHCD_SHA256=sha(base),baseROM_SHA256=sha(rom),candidateSHA256=sha(candidate),privateROM_SHA256=sha(target),moduleRVA=rva,moduleFileOffset=off,romOffset=romoff,beforeHex=before.hex(),afterHex=after.hex(),changedSpanBytes=76,sourceSHA256=pins,originalUntouched=True,installed=False,scope='Active transfer deletion in original HCD AbortQueue. Composite private ROM retains prior HCD RX and USBD early-notify fixes; no physical acceptance.')
(OUT/'build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['beforeHex','afterHex','sourceSHA256']},indent=2))
