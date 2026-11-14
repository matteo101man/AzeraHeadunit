"""Independent phone fixtures: USB enrollment once, stored trust on reconnect."""
import hashlib,json,struct,subprocess
from pair_setup_vectors import vectors,N,public,tlv,hkdf
from channel_native_vectors import request,record
from info_native_vectors import PROFILE,tree
from cryptography.hazmat.primitives.asymmetric import ed25519,x25519
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
def create(share,rtsp_oracle,plist_oracle):
 v=vectors();phone=v['phone'];identity=ed25519.Ed25519PrivateKey.from_private_bytes(v['seed'])
 r=subprocess.run([str(plist_oracle)],input=(tree(PROFILE).hex()+'\n').encode(),capture_output=True);assert not r.returncode;info=bytes.fromhex(r.stdout.decode().strip());(share/'info-expected-body.bin').write_bytes(info)
 for name,p in {'channel-accessory-key.bin':public(identity),'enrollment-accessory-id.bin':v['identifier'],'enrollment-group.bin':N.to_bytes(384,'big')}.items():(share/name).write_bytes(p)
 epochs=[]
 for epoch in [1,2,3]:
  client=x25519.X25519PrivateKey.from_private_bytes(bytes(101+i+epoch for i in range(32)));own=x25519.X25519PrivateKey.from_private_bytes(bytes(71+i+epoch*7 for i in range(32)));shared=client.exchange(own.public_key());enc=hkdf(shared,b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info')
  pv1=tlv([(6,b'\1'),(3,public(client))]);sub=tlv([(1,v['identifier']),(10,identity.sign(public(own)+v['identifier']+public(client)))]);pv2=tlv([(6,b'\2'),(3,public(own)),(5,ChaCha20Poly1305(enc).encrypt(b'\0'*4+b'PV-Msg02',sub,b''))]);sig=phone.sign(public(client)+b'phone'+public(own));pv3=tlv([(6,b'\3'),(5,ChaCha20Poly1305(enc).encrypt(b'\0'*4+b'PV-Msg03',tlv([(1,b'phone'),(10,sig)]),b''))])
  requests=[request('OPTIONS','*',1),request('SETUP','rtsp://headunit/session',2,b'bplist00')];statuses=[200,470];bodies=[b'',b''];types=[None,None]
  if epoch==1:
   for phase in [1,3,5]:requests.append(request('POST','/pair-setup',len(requests)+1,v['M'+str(phase)]));statuses.append(200);bodies.append(v['M'+str(phase+1)]);types.append('application/pairing+tlv8')
  pv_start=len(requests)+1
  for body,reply in [(pv1,pv2),(pv3,b'\6\1\4')]:requests.append(request('POST','/pair-verify',len(requests)+1,body));statuses.append(200);bodies.append(reply);types.append('application/pairing+tlv8')
  info_seq=len(requests)+1
  for method,path,body,status,reply,ct in [('GET','/info',b'',200,info,'application/x-apple-binary-plist'),('SETUP','rtsp://headunit/session',b'bplist00',500,b'',None),('OPTIONS','*',b'',200,b'',None)]:requests.append(request(method,path,len(requests)+1,body));statuses.append(status);bodies.append(reply);types.append(ct)
  commands=[]
  for p,status,body,ct in zip(requests,statuses,bodies,types):
   line=p.hex()+' '+str(status)+' '+(body.hex() if body else '-')
   if ct:line+=' '+b'Content-Type'.hex()+' '+ct.encode().hex()
   commands.append(line)
  r=subprocess.run([str(rtsp_oracle)],input=('\n'.join(commands)+'\n').encode(),capture_output=True);assert not r.returncode,r.stderr.decode();responses=[bytes.fromhex(line.split()[-1]) for line in r.stdout.decode().splitlines()];assert len(responses)==len(requests)
  read=hkdf(shared,b'Control-Salt',b'Control-Write-Encryption-Key');write=hkdf(shared,b'Control-Salt',b'Control-Read-Encryption-Key');plain_count=info_seq-1
  incoming=requests[:plain_count]+[record(read,requests[plain_count],0),record(read,requests[plain_count+1]+requests[plain_count+2],1)];outgoing=responses[:plain_count]+[record(write,p,i) for i,p in enumerate(responses[plain_count:])]
  for i,(p,q) in enumerate(zip(requests,responses),1):(share/f'channel-request-{epoch}-{i}.bin').write_bytes(p);(share/f'channel-expected-{epoch}-{i}.bin').write_bytes(q)
  for i,p in enumerate(incoming,1):(share/f'channel-send-{epoch}-{i}.bin').write_bytes(p)
  (share/f'channel-wire-expected-{epoch}.bin').write_bytes(b''.join(outgoing));epochs.append(dict(epoch=epoch,requestBytes=sum(map(len,incoming)),responseBytes=sum(map(len,outgoing)),requests=len(requests),statuses=statuses,setupMessages=3 if epoch==1 else 0,pvStart=pv_start,infoSeq=info_seq))
 for slot,g,count in [('a',1,0),('b',2,1)]:
  p=bytearray(1280);p[:8]=b'AZCPDB01';struct.pack_into('<4I',p,8,1,g,count,len(v['identifier']));p[24:60]=v['identifier'];p[120:152]=v['seed']
  if count:struct.pack_into('<I',p,152,5);p[156:161]=b'phone';p[252:284]=public(phone)
  p[1216:]=hashlib.sha512(p[:1216]).digest();(share/f'enrollment-{slot}.expected').write_bytes(p)
 (share/'enrollment-phone-key.expected').write_bytes(public(phone));meta=dict(epochs=epochs,infoBodyBytes=len(info),requests=sum(e['requests'] for e in epochs),requestBytes=sum(e['requestBytes'] for e in epochs),responseBytes=sum(e['responseBytes'] for e in epochs),setupMessages=3,encryptedRequests=9)
 (share/'enrollment-vectors.json').write_text(json.dumps(meta,indent=2)+'\n');return meta
