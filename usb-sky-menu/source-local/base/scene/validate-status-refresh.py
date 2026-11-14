"""Released ARM callbacks with explicit OEM-dispatch boundary; OS/physical I/O are fixtures."""
from pathlib import Path
import struct,json,hashlib
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
p=ROOT/'analysis/tests/validate-released-status-observer.py';ns={'__file__':str(p)};s=p.read_text();exec(compile(s[:s.index('\ncases=[]')],str(p),'exec'),ns)
api=ns['api']
class RefreshUI(ns['StatusUI']):
 def __init__(self):self.repositions=[];super().__init__()
 def hook(self,u,address,size,data):
  if self.shims[address]=='SetWindowPos':
   a=[u.reg_read(r) for r in api['REGS']];self.repositions.append(tuple(a));u.reg_write(api['UC_ARM_REG_R0'],1);u.reg_write(api['UC_ARM_REG_PC'],u.reg_read(api['UC_ARM_REG_LR']));return
  return super().hook(u,address,size,data)
 def deliver(self):
  # Execute only after the original OEM dispatch boundary, never in the callback.
  msg=self.posted_messages.pop(0);self.call(self.address('appproc'),*msg)
 def timer(self):self.call(self.address('appproc'),self.word('app'),0x113,7,0)
cases=[]
x=RefreshUI();x.posted_messages.clear();x.fixture_api_calls.clear();before=x.word('controller_volume')
x.packet(0xd0,0xb1,[13]);assert x.word('controller_volume')==before and x.word('status_queued')==1
assert x.posted_messages==[(x.word('app'),0x8053,0,0)]
x.clock_ms+=10;x.deliver();assert x.word('controller_volume')==13 and x.lights()[3]>x.clock_ms and not x.word('status_queued')
assert not set(x.fixture_api_calls)&{'CreateFileW','ReadFile','WriteFile','FlushFileBuffers'}
cases.append(dict(case='Original callback queues refresh; explicit post-OEM dispatch updates volume and lights within10ms without filesystem I/O',passed=True))
x=RefreshUI();x.posted_messages.clear();x.packet(0xd0,0xb1,[13]);first=x.word('status_event_at');x.clock_ms+=8;x.packet(0xd0,0xb1,[14]);x.packet(0xd0,0xb1,[15]);assert len(x.posted_messages)==1 and x.word('status_events')==3 and x.word('status_event_at')==first
x.deliver();assert x.word('controller_volume')==15
cases.append(dict(case='Multiple OEM packets coalesce to one queued refresh retaining newest observed value',passed=True))
x=RefreshUI();x.posted_messages.clear();x.post_ok=False;x.packet(0xd0,0xb1,[13]);assert not x.word('status_queued')
last=x.word('status_polled');x.clock_ms=last+119;x.timer();assert x.word('controller_volume')==12
x.clock_ms=last+120;x.timer();assert x.word('controller_volume')==13
cases.append(dict(case='PostMessage failure leaves polling fallback that updates at120ms',passed=True))
x=RefreshUI();x.posted_messages.clear();x.packet(0x81,0x59,[0x81,56,0x40,2]+[0]*11);x.deliver();assert x.word('controller_seek_active')==1 and all(t>x.clock_ms for t in x.lights()[:2])
x.packet(0x81,0x59,[0x81,56,0,2]+[0]*11);x.deliver();assert not x.word('controller_seek_active')
cases.append(dict(case='Queued seek start/completion apply busy state and icon lighting immediately',passed=True))
for title in ('IDC_SHOT_HMIRADIO','IDC_SHOT_HMISOUND','IDC_SHOT_CHMICLOCKSETUP'):
 x=RefreshUI();x.windows[9000]=dict(title=title,**{'class':'DMCONTAINER'},pid=111,visible=True,rect=[0,0,800,480]);x.foreground=9000;x.repositions.clear();x.call(x.address('homebrew_foreground_sync'));assert len(x.repositions)==1
cases.append(dict(case='Only verified same-process radio/sound/clock foreground shots restore Homebrew',passed=True))
for title,pid,visible,rect in [('CAU_000',111,True,[0,0,800,480]),('MAP_000',111,True,[0,0,800,480]),('IDC_SHOT_HMICAMERA',111,True,[0,0,800,480]),('IDC_SHOT_HMIRADIO',222,True,[0,0,800,480]),('IDC_SHOT_HMISOUND',111,False,[0,0,800,480]),('IDC_SHOT_HMIRADIO',111,True,[0,0,100,100])]:
 x=RefreshUI();x.windows[9000]=dict(title=title,**{'class':'DMCONTAINER'},pid=pid,visible=visible,rect=rect);x.foreground=9000;x.repositions.clear();x.call(x.address('homebrew_foreground_sync'));assert not x.repositions,(title,pid,visible,rect,x.repositions)
cases.append(dict(case='Navigation, camera, foreign PID, hidden and undersized windows preserve foreground',passed=True))
x=RefreshUI();x.windows[9000]=dict(title='IDC_SHOT_HMIRADIO',**{'class':'DMCONTAINER'},pid=111,visible=True,rect=[0,0,800,480]);x.foreground=9000;x.repositions.clear();x.clock_ms=x.word('status_polled')+40;x.timer();assert x.repositions
cases.append(dict(case='Foreground restoration executes on40ms scene timer independently of120ms status polling',passed=True))
x=RefreshUI();x.posted_messages.clear();x.put(x.address('app'),0);x.packet(0xd0,0xb1,[13]);assert not x.posted_messages
cases.append(dict(case='Closed Homebrew does not queue UI refresh',passed=True))
dll=api['animated_runtime'].DLL
report=dict(method=__doc__,sceneSha256=hashlib.sha256(dll.read_bytes()).hexdigest(),physicalHeadunitTested=False,cases=cases)
(HERE.parent/'safe-status-refresh-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
