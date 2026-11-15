"""Private lab stdio adapter to the actual iOS app over isolated USBmuxd."""
from pathlib import Path
import importlib.util,json,os,sys
meta=json.loads(Path('/mnt/d/AzeraEmulators/ios-pairing/session.json').read_text())
assert Path('/proc/'+str(meta['pid'])+'/stat').read_text().split()[21]==meta['startTicks']
os.environ['USBMUXD_SOCKET_ADDRESS']='UNIX:'+meta['socket'];os.environ['USBMUXD_SOCKET']=meta['socket']
spec=importlib.util.spec_from_file_location('mux','/opt/vphone/src/vphone-linux/tools/usbmux-connect.py');mux=importlib.util.module_from_spec(spec);spec.loader.exec_module(mux)
devices=mux._list_with_library();assert len(devices)==1 and devices[0][2]==meta['udid']
sock=mux.connect(devices[0][0],32414);sock.settimeout(30)
print(json.dumps(dict(ready=True,actualIOSVM=True,port=32414)),flush=True)
try:
 for index,line in enumerate(sys.stdin):
  try:
   assert index<512
   request=json.loads(line);op=request['op']
   if op=='close':break
   if op=='write':
    data=bytes.fromhex(request['data']);assert 0<len(data)<=32796;sock.sendall(data);reply=dict(written=len(data))
   elif op=='read':
    n=request['length'];assert 0<n<=32796;data=sock.recv(n);reply=dict(data=data.hex())
   else:raise ValueError('Unknown operation')
   print(json.dumps(reply),flush=True)
  except Exception as e:print(json.dumps(dict(error=type(e).__name__+': '+str(e))),flush=True);break
finally:sock.close()
