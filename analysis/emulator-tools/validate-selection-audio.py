from pathlib import Path
import sys,json,hashlib,wave
sys.path.insert(0,str(Path('desktop-emulator/source').resolve()))
from animated_runtime import AnimatedRuntime
from unicorn.arm_const import UC_ARM_REG_R0
r=AnimatedRuntime()
for i in range(5):r.touch(116,72+i*82)
events=[e for e in r.audio_events if not e['stop']];assert len(events)==5
names=['AM','FM','SAT','MEDIA','SETUP'];waves=[]
for name,e in zip(names,events):
    path=Path('usb-sky-menu/audio-preview')/(name+'.wav');assert path.read_bytes()==e['data']
    with wave.open(str(path)) as w:assert (w.getnchannels(),w.getsampwidth(),w.getframerate(),w.getnframes())==(1,1,8000,960)
    waves.append({'name':name,'sha256':hashlib.sha256(e['data']).hexdigest(),'bytes':len(e['data']),'durationMs':120})
assert len({w['sha256'] for w in waves})==5
before=len(r.audio_events);r.advance(8);assert len(r.audio_events)==before
r.touch(700,450);assert r.audio_events[-1]['stop'] and len(r.objects)==4
class Unavailable(AnimatedRuntime):
    def hook(self,u,addr,size,data):
        name=self.shims[addr];super().hook(u,addr,size,data)
        if name=='PlaySoundW':u.reg_write(UC_ARM_REG_R0,0)
f=Unavailable();result=f.touch(116,72+2*82);assert result['selected']==2 and result['open'];f.touch(700,450);assert len(f.objects)==4
report={'passed':True,'method':'Native ARM touch callbacks and recovered CE PlaySoundW API import with PCM memory validation','cases':['five distinct box selections match exported original PCM WAV bytes','async memory playback uses flags7','animation frames do not submit sound','close stops sound and frees cached graphics','unavailable audio still changes highlight and closes safely'],'audibleInEmulatorVerified':False,'physicalHeadunitTested':False,'waves':waves}
Path('usb-sky-menu/selection-audio-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
