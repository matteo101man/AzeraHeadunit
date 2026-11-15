"""Extend independent enrollment/control vectors with screen setup and teardown."""
from pathlib import Path
import json,plistlib,struct,subprocess
import enrollment_native_vectors as original
from channel_native_vectors import request,record
from info_native_vectors import tree
from pair_setup_vectors import hkdf
from screen_native_vectors import create as create_video
from cryptography.hazmat.primitives.asymmetric import x25519
def create(share,rtsp_oracle,plist_oracle):
 meta=original.create(share,rtsp_oracle,plist_oracle);assets=share/'screen-fixture';assets.mkdir();video=create_video(assets)
 r=subprocess.run([str(plist_oracle)],input=(tree(dict(streams=[dict(type=110,dataPort=45400)])).hex()+'\n').encode(),capture_output=True);assert r.returncode==0;reply=bytes.fromhex(r.stdout.decode().strip());(share/'screen-reply.expected').write_bytes(reply)
 for epoch,item in enumerate(meta['epochs'],1):
  old=item['requests'];info=item['infoSeq'];requests=[(share/f'channel-request-{epoch}-{i}.bin').read_bytes() for i in range(1,old+1)];responses=[(share/f'channel-expected-{epoch}-{i}.bin').read_bytes() for i in range(1,old+1)]
  # The explicitly installed media backend validates this old negative request.
  updates=[(info+1,requests[info],400,b'',None)]
  offer=plistlib.dumps(dict(streams=[dict(type=110,streamConnectionID=70+epoch)]),fmt=plistlib.FMT_BINARY,sort_keys=False);q=request('SETUP','rtsp://headunit/session',old+1,offer);requests.append(q);updates.append((old+1,q,200,reply,'application/x-apple-binary-plist'))
  if epoch!=3:
   q=request('TEARDOWN','rtsp://headunit/session',old+2,plistlib.dumps(dict(streams=[dict(type=110)]),fmt=plistlib.FMT_BINARY));requests.append(q);updates.append((old+2,q,200,b'',None))
  commands=[]
  for seq,q,status,body,ct in updates:
   line=q.hex()+' '+str(status)+' '+(body.hex() if body else '-')
   if ct:line+=' '+b'Content-Type'.hex()+' '+ct.encode().hex()
   commands.append(line)
  r=subprocess.run([str(rtsp_oracle)],input=('\n'.join(commands)+'\n').encode(),capture_output=True);assert r.returncode==0;updated=[bytes.fromhex(line.split()[-1]) for line in r.stdout.decode().splitlines()]
  for (seq,_,status,_,_),p in zip(updates,updated):
   if seq<=len(responses):responses[seq-1]=p;item['statuses'][seq-1]=status
   else:responses.append(p);item['statuses'].append(status)
  client=x25519.X25519PrivateKey.from_private_bytes(bytes(101+i+epoch for i in range(32)));server=x25519.X25519PrivateKey.from_private_bytes(bytes(71+i+epoch*7 for i in range(32)));shared=client.exchange(server.public_key());read=hkdf(shared,b'Control-Salt',b'Control-Write-Encryption-Key');write=hkdf(shared,b'Control-Salt',b'Control-Read-Encryption-Key');plain_count=info-1
  incoming=requests[:plain_count]+[record(read,requests[plain_count],0),record(read,requests[plain_count+1]+requests[plain_count+2],1)]+[record(read,q,2+i) for i,q in enumerate(requests[old:])]
  outgoing=responses[:plain_count]+[record(write,p,i) for i,p in enumerate(responses[plain_count:])]
  for i,(q,p) in enumerate(zip(requests,responses),1):(share/f'channel-request-{epoch}-{i}.bin').write_bytes(q);(share/f'channel-expected-{epoch}-{i}.bin').write_bytes(p)
  for i,p in enumerate(incoming,1):(share/f'channel-send-{epoch}-{i}.bin').write_bytes(p)
  (share/f'channel-wire-expected-{epoch}.bin').write_bytes(b''.join(outgoing));item.update(requests=len(requests),requestBytes=sum(map(len,incoming)),responseBytes=sum(map(len,outgoing)),screenSetupSeq=old+1,screenTeardownSeq=old+2 if epoch!=3 else 0)
 meta.update(requests=sum(i['requests'] for i in meta['epochs']),requestBytes=sum(i['requestBytes'] for i in meta['epochs']),responseBytes=sum(i['responseBytes'] for i in meta['epochs']),encryptedRequests=14,screenSetups=3,screenTeardowns=2,video=video)
 (share/'enrollment-vectors.json').write_text(json.dumps(meta,indent=2)+'\n');return meta
