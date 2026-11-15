"""Bounded UI-start observation for the task's currently launched iPhone app."""
from pathlib import Path
import sys,time
sys.path.insert(0,'/opt/vphone/src/vphone-linux/tools')
from qmp import Qmp,at,btn
import qmp
from PIL import Image
qmp.W,qmp.H=448,932
out=Path('/mnt/d/AzeraEmulators/ios-runtime/mirror-current-ui.png')
q=Qmp('/opt/vphone/work/devices/iphone16-dozen-shadow-test/control.qmp');q.s.settimeout(8)
start=time.monotonic()
while time.monotonic()-start<90:
 q.cmd('screendump',filename=str(out),format='png')
 im=Image.open(out).convert('RGB');sample=im.crop((10,80,438,850)).resize((80,120))
 nonwhite=sum(1 for r,g,b in sample.getdata() if min(r,g,b)<235)/9600
 if im.size==(448,932) and nonwhite>.05:
  print('Display content ready; inspect '+str(out),flush=True);break
 # White launch screen only: a neutral tap keeps this task VM awake.
 q.events(*at(224,500),btn(True));time.sleep(.08);q.events(btn(False));time.sleep(5)
else:print('Launch-screen observation timed out; inspect '+str(out),flush=True)
q.f.close();q.s.close()
