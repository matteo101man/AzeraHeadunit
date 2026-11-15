"""Independent enrollment/control vectors for complete initial USB sessions."""
from pathlib import Path
import json,plistlib,subprocess
import enrollment_native_vectors as original
from channel_native_vectors import request,record
from info_native_vectors import tree
from pair_setup_vectors import hkdf
from screen_native_vectors import create as create_video
from cryptography.hazmat.primitives.asymmetric import x25519
def create(share,rtsp_oracle,plist_oracle):
 meta=original.create(share,rtsp_oracle,plist_oracle);assets=share/'screen-fixture';assets.mkdir();video=create_video(assets)
 def plist_reply(value):
  r=subprocess.run([str(plist_oracle)],input=(tree(value).hex()+'\n').encode(),capture_output=True);assert not r.returncode;return bytes.fromhex(r.stdout.decode().strip())
 screen_reply=plist_reply(dict(streams=[dict(type=110,dataPort=45400)]));initial_reply=plist_reply(dict(timingPort=45401,eventPort=45403,enabledFeatures=[]))
 (share/'screen-reply.expected').write_bytes(screen_reply);(share/'initial-reply.expected').write_bytes(initial_reply)
 for i in [1,2,3]:
  q=request('POST','/command',i,plistlib.dumps(dict(type='labEvent',value=i),fmt=plistlib.FMT_BINARY));(share/f'usb-event-request-{i}.bin').write_bytes(q)
  r=subprocess.run([str(rtsp_oracle)],input=(q.hex()+' 200 -\n').encode(),capture_output=True);assert not r.returncode;(share/f'usb-event-response-{i}.expected').write_bytes(bytes.fromhex(r.stdout.decode().split()[-1]))
 for epoch,item in enumerate(meta['epochs'],1):
  old=item['requests'];info=item['infoSeq'];requests=[(share/f'channel-request-{epoch}-{i}.bin').read_bytes() for i in range(1,old+1)];responses=[(share/f'channel-expected-{epoch}-{i}.bin').read_bytes() for i in range(1,old+1)];updates=[(info+1,requests[info],400,b'',None)]
  additions=[('SETUP',dict(timingPort=45402,timingProtocol='NTP'),initial_reply),('SETUP',dict(streams=[dict(type=110,streamConnectionID=70+epoch)]),screen_reply)]
  if epoch!=3:additions += [('TEARDOWN',dict(streams=[dict(type=110)]),b''),('TEARDOWN',None,b'')]
  for method,value,reply in additions:
   seq=len(requests)+1;q=request(method,'rtsp://headunit/session',seq,plistlib.dumps(value,fmt=plistlib.FMT_BINARY,sort_keys=False) if value is not None else b'');requests.append(q);updates.append((seq,q,200,reply,'application/x-apple-binary-plist' if reply else None))
  commands=[]
  for seq,q,status,body,ct in updates:
   line=q.hex()+' '+str(status)+' '+(body.hex() if body else '-')
   if ct:line+=' '+b'Content-Type'.hex()+' '+ct.encode().hex()
   commands.append(line)
  r=subprocess.run([str(rtsp_oracle)],input=('\n'.join(commands)+'\n').encode(),capture_output=True);assert not r.returncode;updated=[bytes.fromhex(line.split()[-1]) for line in r.stdout.decode().splitlines()];assert len(updated)==len(updates)
  for (seq,_,status,_,_),p in zip(updates,updated):
   if seq<=len(responses):responses[seq-1]=p;item['statuses'][seq-1]=status
   else:responses.append(p);item['statuses'].append(status)
  client=x25519.X25519PrivateKey.from_private_bytes(bytes(101+i+epoch for i in range(32)));server=x25519.X25519PrivateKey.from_private_bytes(bytes(71+i+epoch*7 for i in range(32)));shared=client.exchange(server.public_key());read=hkdf(shared,b'Control-Salt',b'Control-Write-Encryption-Key');write=hkdf(shared,b'Control-Salt',b'Control-Read-Encryption-Key');plain_count=info-1
  incoming=requests[:plain_count]+[record(read,requests[plain_count],0),record(read,requests[plain_count+1]+requests[plain_count+2],1)]+[record(read,q,2+i) for i,q in enumerate(requests[old:])];outgoing=responses[:plain_count]+[record(write,p,i) for i,p in enumerate(responses[plain_count:])]
  for i,(q,p) in enumerate(zip(requests,responses),1):(share/f'channel-request-{epoch}-{i}.bin').write_bytes(q);(share/f'channel-expected-{epoch}-{i}.bin').write_bytes(p)
  for i,p in enumerate(incoming,1):(share/f'channel-send-{epoch}-{i}.bin').write_bytes(p)
  (share/f'channel-wire-expected-{epoch}.bin').write_bytes(b''.join(outgoing));item.update(requests=len(requests),requestBytes=sum(map(len,incoming)),responseBytes=sum(map(len,outgoing)),initialSetupSeq=old+1,screenSetupSeq=old+2,screenTeardownSeq=old+3 if epoch!=3 else 0,fullTeardownSeq=old+4 if epoch!=3 else 0)
 meta.update(requests=sum(i['requests'] for i in meta['epochs']),requestBytes=sum(i['requestBytes'] for i in meta['epochs']),responseBytes=sum(i['responseBytes'] for i in meta['epochs']),encryptedRequests=19,initialSetups=3,screenSetups=3,screenTeardowns=2,fullTeardowns=2,video=video)
 (share/'enrollment-vectors.json').write_text(json.dumps(meta,indent=2)+'\n');return meta
