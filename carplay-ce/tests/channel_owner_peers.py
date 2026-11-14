"""Owned reference processes for three USB epochs; no protocol emulation here."""
from pathlib import Path
import json,struct,subprocess,sys,time
share=Path(sys.argv[1]).resolve();settings=json.loads(Path(sys.argv[2]).read_text());assert share.name=='share';logs=share.parent
processes=[];opened=[];sessions=[];cutovers=[];iap=None;linux=None;mfi=None;error=None;next_epoch=1
def atomic(name,data):
 p=share/(name+'.tmp');p.write_bytes(data);p.replace(share/name)
def spawn(args,name):
 f=(logs/name).open('wb');opened.append(f);p=subprocess.Popen(args,stdout=f,stderr=f);processes.append(p);return p
def wait_ready(path,p,timeout=15):
 deadline=time.monotonic()+timeout
 while not path.exists():
  if p.poll() is not None or time.monotonic()>deadline:raise RuntimeError('Peer did not start: '+str(path))
  time.sleep(.02)
def stop(p,marker):
 if p is None:return
 (share/marker).touch()
 try:p.wait(timeout=10)
 except subprocess.TimeoutExpired:p.terminate();p.wait(timeout=5);raise RuntimeError('Peer ignored stop: '+marker)
 if p.returncode!=0:raise RuntimeError('Peer failed: '+marker)
def json_file(name):return json.loads((share/name).read_text()) if (share/name).is_file() else None
def finish_iap():
 global iap
 if iap is None:return None
 stop(iap,'iap-peer-stop');result=json_file('iap-peer-result.json');assert result is not None
 sessions.append(result);atomic('receiver-reference-session-'+str(len(sessions))+'.json',json.dumps(result,indent=2).encode());iap=None;return result
try:
 mfi=spawn([settings['mfi'],str(share)],'owner-mfi.log');wait_ready(share/'mfi-peer-ready.json',mfi)
 linux=spawn(['wsl','-d','VPhoneLab','--','unshare','-n',settings['linuxPython'],settings['linuxWSL'],settings['shareWSL']],'owner-linux.log');wait_ready(share/'linux-mfi-ready.json',linux)
 atomic('receiver-peers-ready.json',b'{"ready":true}')
 start=time.monotonic();tx_start=rx_start=0
 while time.monotonic()-start<340 and not (share/'receiver-peers-stop').exists():
  for p in [mfi,linux]:
   if p.poll() is not None:raise RuntimeError('Persistent peer exited')
  request=share/f'receiver-peer-request-{next_epoch}.bin'
  if next_epoch<=3 and request.is_file():
   try:data=request.read_bytes()
   except OSError:time.sleep(.02);continue
   if len(data)!=12:time.sleep(.02);continue
   assert struct.unpack('<3I',data)==(0x50575a41,1,next_epoch)
   prior=finish_iap()
   if prior is not None:
    # A physical disconnect discards old FIFO data. The file transport also
    # discards only its old suffix; the unchanged host counters keep advancing.
    pending_tx=sorted(share.glob('iap-tx-*.bin'));pending_rx=sorted(share.glob('iap-rx-*.bin'))
    tx_start=max([prior['txPacketsFromCE']]+[int(p.stem[7:],16)+1 for p in pending_tx]);rx_start=min([int(p.stem[7:],16) for p in pending_rx],default=prior['rxFragmentsToCE'])
    cutovers.append(dict(epoch=next_epoch,txStart=tx_start,rxStart=rx_start,oldTxDiscarded=len(pending_tx),oldRxDiscarded=len(pending_rx)))
    for p in pending_tx+pending_rx:p.unlink()
   for n in ['iap-peer-stop','iap-peer-ready.json','iap-peer-result.json']:(share/n).unlink(missing_ok=True)
   iap=spawn([settings['iap'],str(share),str(tx_start),str(rx_start),str(next_epoch)],f'owner-iap-{next_epoch}.log');wait_ready(share/'iap-peer-ready.json',iap)
   atomic(f'receiver-peer-ready-{next_epoch}.bin',struct.pack('<3I',0x50575a41,1,next_epoch));next_epoch+=1
  time.sleep(.01)
 finish_iap()
except Exception as exc:error=repr(exc)
finally:
 for p,marker in [(iap,'iap-peer-stop'),(linux,'linux-mfi-stop'),(mfi,'mfi-peer-stop')]:
  try:stop(p,marker)
  except Exception as exc:error=error or repr(exc)
 for f in opened:f.close()
 report=dict(passed=error is None and len(sessions)==3,error=error,sessions=sessions,cutovers=cutovers,linux=json_file('linux-mfi-result.json'),provider=json_file('mfi-peer-result.json'),processesClosed=all(p.poll() is not None for p in processes),fixtureOnly=True,upstreamProtocolEnginesUnmodified=True)
 atomic('receiver-peers-result.json',json.dumps(report,indent=2).encode())
 if not report['passed']:raise SystemExit(1)
