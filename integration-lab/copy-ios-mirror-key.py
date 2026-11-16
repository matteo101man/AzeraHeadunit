"""Private VM test setup after visually checking the active app's Copy button.
The masked key is copied by that explicit app action, never printed or logged.
"""
from pathlib import Path
import json,os,re,subprocess,sys,time
os.umask(0o077);sys.path.insert(0,'/mnt/d/iOS-research/native-mint')
from vphone_guest import Guest
g=Guest()
def clipboard():return g.http('POST','/v1/rpc',json.dumps(dict(id=1,method='clipboard.get',params={})).encode(),timeout=8).get('result',{})
before=clipboard().get('change_count')
subprocess.run(['python3','/opt/vphone/src/vphone-linux/tools/qmp.py','/opt/vphone/work/devices/iphone16-dozen-shadow-test/control.qmp','tap','432','1341'],check=True,timeout=10)
for _ in range(12):
 r=clipboard();text=r.get('text','')
 if r.get('change_count')!=before and re.fullmatch('[0-9a-f]{64}',text):
  p=Path('/mnt/d/AzeraEmulators/ios-runtime/mirror-session.key');p.write_bytes(bytes.fromhex(text));print('Copied fresh private app-session key; value not printed',flush=True);break
 time.sleep(1)
else:raise RuntimeError('Copy action did not publish a fresh key; inspect active app layout')
