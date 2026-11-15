"""Compile the receiver's CE frame writer for ARM and inject OS failures."""
from pathlib import Path
base=Path(__file__).with_name('validate_video_frame.py').read_text()
base=base[:base.index('pattern=bytes(')].replace("build/video-frame-tests","build/frame-writer-tests").replace("tests/video-frame-arm.c","tests/frame-writer-arm.c")
exec(compile(base,str(Path(__file__)),'exec'))
pins[str(Path(__file__).with_name('validate_video_frame.py').relative_to(ROOT))]=sha(Path(__file__).with_name('validate_video_frame.py'))
def state():call(24);return list(struct.unpack('<32I',u.mem_read(symbols['meta'],128)))
def reset_writer():call(0)
pattern=bytes((i*29+i//800)%256 for i in range(768000));u.mem_write(symbols['input'],pattern);checks=[]
reset_writer();assert call(20)==0 and state()[:10]==[1,0,0,0,0,1,1,1,1,0];assert state()[10]==76
assert call(21)==0 and call(4)==0 and data()==pattern;put('now',3000);assert call(22)==0 and call(5)==1;assert call(23)==0 and state()[:10]==[0,0,0,0,0,0,0,0,0,1] and call(11)==1
assert call(20)==0 and call(21)==0 and state()[9]==2;assert call(23)==0
checks.append('real-size RGB565 writer lifecycle, static-frame heartbeat, stop erasure and sequence preservation')
reset_writer();assert call(20)==0;put('lock_result',258);assert call(21)==1 and state()[9]==0;put('lock_result',0);put('input_bytes',1);assert call(21)==2;put('input_bytes',768000);assert call(21)==0;put('lock_result',128);assert call(22)==3 and state()[:4]==[0,1,0,1];put('lock_result',0);assert call(23)==0 and call(11)==1
checks.append('nonblocking contention, malformed raster and abandoned mutex do not expose an incomplete frame')
reset_writer();assert call(20)==0;put('release_ok',0);assert call(21)==1 and state()[2:5]==[1,0,1] and state()[9]==1;assert call(22)==1 and call(21)==1 and state()[9]==1;put('release_ok',1);assert call(21)==0 and state()[9]==1 and state()[4]==0;assert call(4)==0 and data()==pattern;assert call(23)==0
checks.append('failed publish unlock retains one committed transaction and returns its acknowledgement once without duplicating the sequence')
for flag,index in [('release_ok',2),('unmap_ok',5),('close_ok',6)]:
 reset_writer();assert call(20)==0 and call(21)==0;put(flag,0);assert call(23)==1 and state()[index]==1;put(flag,1);assert call(23)==0 and call(11)==1
reset_writer();put('release_ok',0);assert call(20)==1 and state()[1:3]==[1,1];put('release_ok',1);assert call(23)==0 and call(11)==1
for flag in ['create_ok','map_ok']:
 reset_writer();put(flag,0);assert call(20)==1 and state()[:8]==[0]*8
checks.append('failed open/unlock/unmap/handle close retain all resource ownership until cleanup succeeds')
reset_writer();assert call(20)==0 and call(21)==0;modify(3,901);before=bytes(u.mem_read(symbols['mapping'],768128));assert call(21)==3 and call(23)==0 and bytes(u.mem_read(symbols['mapping'],768128))==before
reset_writer();assert call(1)==0 and call(2)==0;before=bytes(u.mem_read(symbols['mapping'],768128));assert call(20)==3 and bytes(u.mem_read(symbols['mapping'],768128))==before and state()[:8]==[0]*8
checks.append('old or conflicting publishers cannot claim, update or erase a replacement map')
reset_writer();assert call(20)==0;u.mem_write(symbols['writer']+12+4,struct.pack('<I',71));u.mem_write(symbols['writer']+12+12,struct.pack('<I',0xffffffff));assert call(21)==4 and call(23)==0 and call(11)==1
checks.append('sequence exhaustion retires the writer instead of wrapping')
report=dict(passed=True,compiledARM=True,groups=len(checks),checks=checks,contextBytes=76,sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),OSFailuresInjected=True,nativeUSBTested=False)
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
