"""Execute original OEM playback getter/seek code in disposable ARM memory."""
from pathlib import Path
import hashlib,json,struct,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile,capstone
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
path=ROOT/'My Device/DiskA/application/AV/LibMMCodec.dll';sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
digest=sha(path);assert digest=='c12b131c530494b81b8f50f13ec337111d40633da087cf554ef29785226419f7'
pe=pefile.PE(str(path));assert pe.FILE_HEADER.Machine==0x1c2
exports={x.name.decode():x.address for x in pe.DIRECTORY_ENTRY_EXPORT.symbols if x.name}
imports={d.dll.decode():len(d.imports) for d in pe.DIRECTORY_ENTRY_IMPORT}
base=pe.OPTIONAL_HEADER.ImageBase;u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(base,(pe.OPTIONAL_HEADER.SizeOfImage+4095)&~4095);u.mem_write(base,pe.get_memory_mapped_image());u.mem_map(0x90000000,0x10000)
def word(at,v):u.mem_write(at,struct.pack('<I',v))
def read(at):return struct.unpack('<I',u.mem_read(at,4))[0]
def call(name,*args):
 for r,v in zip([UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3],list(args)+[0]*4):u.reg_write(r,v)
 u.reg_write(UC_ARM_REG_SP,0x9000f000);u.reg_write(UC_ARM_REG_LR,0x90000000);u.emu_start(base+exports[name],0x90000000,count=10000);assert u.reg_read(UC_ARM_REG_PC)==0x90000000
 return u.reg_read(UC_ARM_REG_R0)
obj=base+0x506068;out=0x90000100
word(obj+0x10,0);word(obj+0x14,240000);word(obj+0x1c,123456)
assert call('lmmCodecGetCurPlayTime',out)==0 and read(out)==123456
assert call('lmmCodecGetTotalPlayTime',out)==0 and read(out)==240000
assert call('lmmCodecGetPlayStatus')==0
word(obj+0x10,2);assert call('lmmCodecGetPlayStatus')==2
assert call('lmmCodecGetCurPlayTime',out)==0 and read(out)==123456
word(obj+0x10,0);assert call('lmmCodecSetCurPlayTime',4000)==0;assert call('lmmCodecGetCurPlayTime',out)==0 and read(out)==4000
assert call('lmmCodecSetCurPlayTime',180000)==0;assert call('lmmCodecGetCurPlayTime',out)==0 and read(out)==180000
word(obj+0x10,6);assert call('lmmCodecSetCurPlayTime',999)==0;assert call('lmmCodecGetCurPlayTime',out)==0 and read(out)==0
assert call('lmmCodecGetCurPlayTime',0)==1
assert sha(path)==digest
references=[ROOT/'analysis/internal-audio/corpus/LibMMCodec.dll/functions'/n for n in ['001137d4.c','00119140.c','001056d0.c','00119e3c.c','00118d80.c']]
report=dict(passed=True,compiledARMOriginalExecuted=True,originalSHA256=digest,originalUnchanged=True,machine='ARM Thumb PE DLL',importsQuality='readable',imports=imports,exports={n:hex(exports[n]) for n in ['lmmCodecGetCurPlayTime','lmmCodecGetTotalPlayTime','lmmCodecGetPlayStatus','lmmCodecSetCurPlayTime']},stateRVA='0x506068',currentOffset='0x1c',durationOffset='0x14',statusOffset='0x10',pausedStatus=2,units='milliseconds: original jump producer labels msTime and actualTime, and stores its actual-time result through this setter',pauseAndBothSeekDirections=True,nullOutputRejected=True,sourceSHA256={str(p.relative_to(ROOT)):sha(p) for p in [Path(__file__),*references]},tools={'pefile':pefile.__file__,'capstone':capstone.__file__},physicalPlaybackTested=False,scope='Original getter/seek bytes execute with explicit seeded object fields in disposable Unicorn RAM. No original files patched, no audio or OEM process executed on PC, no physical playback/route proof.')
outdir=HERE/'build/lyrics-core';outdir.mkdir(parents=True,exist_ok=True);(outdir/'original-clock-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','tools']},indent=2))
