"""Independent screen startup policy plus authenticated control RECORD vectors."""
from pathlib import Path
import re,json,subprocess,plistlib
from navigation_native_vectors import create as original
from enrollment_native_vectors import request,record
from pair_setup_vectors import hkdf
from cryptography.hazmat.primitives.asymmetric import x25519
import projection_native_vectors
old_profile=projection_native_vectors.profile
def profile():
 p=old_profile();p['modes']=dict(resources=[dict(resourceID=1,transferType=1,transferPriority=100,takeConstraint=100,borrowConstraint=100,unborrowConstraint=100)]);return p
def cseq(p,seq):
 head,body=p.split(b'\r\n\r\n',1);head,count=re.subn(rb'(?im)^CSeq: [0-9]+',b'CSeq: '+str(seq).encode(),head);assert count==1;return head+b'\r\n\r\n'+body
def create(share,rtsp_oracle,plist_oracle):
 try:projection_native_vectors.profile=profile;meta=original(share,rtsp_oracle,plist_oracle)
 finally:projection_native_vectors.profile=old_profile
 for epoch,item in enumerate(meta['epochs'],1):
  total=item['requests'];old=item['initialSetupSeq']-1;pos=item['initialSetupSeq'];pc=item['infoSeq']-1
  qs=[(share/f'channel-request-{epoch}-{i}.bin').read_bytes() for i in range(1,total+1)];rs=[(share/f'channel-expected-{epoch}-{i}.bin').read_bytes() for i in range(1,total+1)]
  q=request('RECORD','rtsp://headunit/session',pos+1,b'');r=subprocess.run([str(rtsp_oracle)],input=(q.hex()+' 200 -\n').encode(),capture_output=True);assert not r.returncode
  qs.insert(pos,q);rs.insert(pos,bytes.fromhex(r.stdout.decode().split()[-1]));item['statuses'].insert(pos,200)
  qs=[cseq(p,i) for i,p in enumerate(qs,1)];rs=[cseq(p,i) for i,p in enumerate(rs,1)]
  client=x25519.X25519PrivateKey.from_private_bytes(bytes(101+i+epoch for i in range(32)));server=x25519.X25519PrivateKey.from_private_bytes(bytes(71+i+epoch*7 for i in range(32)));shared=client.exchange(server.public_key())
  read=hkdf(shared,b'Control-Salt',b'Control-Write-Encryption-Key');write=hkdf(shared,b'Control-Salt',b'Control-Read-Encryption-Key')
  incoming=qs[:pc]+[record(read,qs[pc],0),record(read,qs[pc+1]+qs[pc+2],1)]+[record(read,q,2+i) for i,q in enumerate(qs[old:])]
  outgoing=rs[:pc]+[record(write,p,i) for i,p in enumerate(rs[pc:])]
  for i,(q,p) in enumerate(zip(qs,rs),1):(share/f'channel-request-{epoch}-{i}.bin').write_bytes(q);(share/f'channel-expected-{epoch}-{i}.bin').write_bytes(p)
  for i,p in enumerate(incoming,1):(share/f'channel-send-{epoch}-{i}.bin').write_bytes(p)
  (share/f'channel-wire-expected-{epoch}.bin').write_bytes(b''.join(outgoing))
  item.update(requests=len(qs),requestBytes=sum(map(len,incoming)),responseBytes=sum(map(len,outgoing)),recordSeq=pos+1,screenSetupSeq=item['screenSetupSeq']+1,screenTeardownSeq=item['screenTeardownSeq']+1 if item['screenTeardownSeq'] else 0,fullTeardownSeq=item['fullTeardownSeq']+1 if item['fullTeardownSeq'] else 0)
 meta.update(requests=sum(i['requests'] for i in meta['epochs']),requestBytes=sum(i['requestBytes'] for i in meta['epochs']),responseBytes=sum(i['responseBytes'] for i in meta['epochs']),encryptedRequests=22,recordRequests=3)
 (share/'enrollment-vectors.json').write_text(json.dumps(meta,indent=2)+'\n');return meta
