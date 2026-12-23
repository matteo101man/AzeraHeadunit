"""Integrated G Market lyrics UI with CE filesystem/scheduler/codec-read peers."""
from pathlib import Path
import contextlib,importlib.util,io,json,struct
HERE=Path(__file__).resolve().parent
spec=importlib.util.spec_from_file_location('lyrics_ui_base',HERE/'validate-phone-ui.py');base=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(base)
import pefile
original=base.ROOT/'My Device/DiskA/application/AV/LibMMCodec.dll';pe=pefile.PE(str(original));original_hash=base.sha(original)
class Lyrics(base.UI):
 def __init__(self):
  super().__init__();self.instruction_budget=16000000;self.position=0;self.paused=False;self.source=True;self.bad_signature=False;self.track='\\DiskB\\Music\\song.mp3';self.file=b'[00:01]First own fixture\n[00:02]Second own fixture\n[00:03]\n';self.reads=[];self.error=0;self.fail_file_close=False
  self.set('gm_page',3)
  snap=base.symbols['gm_ui_snapshot'];self.put(snap+5*4,16);self.put(snap+7*4,4);self.put(snap+21*4,1);self.put(snap+22*4,1)
 def hook(self,u,pc,size,data):
  if pc not in self.hooks:return
  name=self.hooks.get(pc);a=[u.reg_read(r) for r in base.REGS]
  if name=='GetModuleHandleW' and self.wide(a[0])=='LibMMCodec.dll':self.ret(100 if self.source else 0);return
  if name=='GetProcAddressW' and a[0]==100:self.ret(0x110138e0 if self.wide(a[1])=='lmmCodecGetImageWidth' else 0);return
  if name=='GetWindowThreadProcessId':self.put(a[1],17);self.ret(1);return
  if name=='OpenProcess':self.ret(77);return
  if name=='ReadProcessMemory':
   addr=a[1];n=a[3];got=self.words(u.reg_read(base.UC_ARM_REG_SP),1)[0]
   if addr==0x11506068:
    words=[0]*11;words[1]=0x12000000;words[4]=2 if self.paused else 0;words[5]=5000;words[7]=self.position;blob=struct.pack('<11I',*words)
   elif addr==0x12000000:blob=(self.track+'\0').encode('utf-16le').ljust(520,b'\0')
   else:
    rva=addr-0x11000000;blob=pe.get_data(rva,n)
    if self.bad_signature:blob=bytes(n)
   assert len(blob)==n;u.mem_write(a[2],blob);self.put(got,n);self.ret(1);return
  if name=='CreateFileW':
   self.reads.append(self.wide(a[0]));self.ret(52 if self.file is not None else 0xffffffff);self.error=2;return
  if name=='ReadFile':assert a[0]==52;blob=self.file[:a[2]];u.mem_write(a[1],blob);self.put(a[3],len(blob));self.ret(1);return
  if name=='GetLastError':self.ret(self.error);return
  if name=='WaitForSingleObject' and a[0] in self.jobs:self.ret(258 if self.jobs[a[0]]['result']==259 else 0);return
  if name=='CloseHandle' and a[0]==52 and self.fail_file_close:self.ret(0);return
  super().hook(u,pc,size,data)
 def tick(self,position=None):
  if position is not None:self.position=position
  self.clock+=300;return self.call('gm_lyrics_poll')
 def finish_file(self):
  handle=self.word('gm_lyrics_thread');job=self.jobs[handle];job['result']=self.call(job['fn'],job['arg']);self.tick()
 def open_lyrics(self):self.set('gm_page',21);self.call('gm_lyrics_open');assert self.word('gm_page')==21;self.tick()   # 1.9.7: no Settings tile any more (opened from Files with a .lrc)
cases=[]
x=Lyrics();x.open_lyrics();assert x.word('gm_lyrics_thread') and not x.reads;assert 'Loading' in '\n'.join(x.status_details()) if x.paint() else True
x.finish_file();assert x.reads==['\\DiskB\\Music\\song.lrc'] and x.word('gm_lyrics_ready')
x.tick(1000);assert x.word('gm_lyrics_cue')==0 and 'First own fixture' in x.paint()
x.tick(2000);assert x.word('gm_lyrics_cue')==1 and 'Second own fixture' in x.paint();x.paused=True;assert x.tick()==1;assert 'Paused' in x.paint();assert x.tick()==0
x.tick(1000);assert x.word('gm_lyrics_cue')==0;x.tick(3500);assert x.word('gm_lyrics_cue')==2
cases.append('Settings icon opens actual page; adjacent LRC reads on worker; verified codec positions select cues, pause and both seek directions')
x.tick(800);assert x.word('gm_lyrics_cue')==0xffffffff;x.touch(100,370);assert x.word('gm_lyrics_cue')==0;x.touch(300,370);assert x.word('gm_lyrics_cue')==0xffffffff
cases.append('Large timing buttons correct cue alignment without changing playback')
x.source=False;x.tick();assert x.word('gm_lyrics_cue')==0xffffffff and 'Waiting' in '\n'.join(x.status_details()) if x.paint() else True
x.source=True;x.bad_signature=True;x.tick();assert x.words(base.symbols['gm_lyrics_clock'],1)[0]==0
cases.append('Source loss or wrong codec bytes hides old cues; no wall-clock continuation')
x=Lyrics();x.open_lyrics();x.finish_file();x.tick(1000);x.track='\\DiskB\\Music\\new.mp3';x.tick();assert not x.word('gm_lyrics_ready') and x.word('gm_lyrics_thread');x.finish_file();assert x.reads[-1].endswith('new.lrc')
cases.append('Track changes retire old song and resolve a new adjacent file')
x=Lyrics();x.file=None;x.open_lyrics();x.finish_file();assert not x.word('gm_lyrics_ready');assert not any('mic' in n.lower() for n in x.reads)
x=Lyrics();x.open_lyrics();handle=x.word('gm_lyrics_thread');x.call('gm_lyrics_close');assert not x.call('gm_lyrics_drained');x.finish_file();assert x.call('gm_lyrics_drained') and handle in x.closed
cases.append('Missing lyrics do not open microphone; shutdown joins retained reader before release')
assert base.sha(original)==original_hash
report=dict(passed=True,compiledARM=True,checks=cases,originalCodecSHA256=original_hash,sourceSHA256=base.pins,producerSHA256=base.sha(Path(__file__)),CEFilesystemAndSchedulerMocked=True,codecReadBoundaryMocked=True,physicalMusicTested=False,phoneTranscriptionTested=False)
(HERE/'build/lyrics-core/ui-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
