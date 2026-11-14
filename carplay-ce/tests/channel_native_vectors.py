"""Deterministic lab pairing peer; unchanged Rust generates RTSP/plist wire bytes."""
import struct,subprocess
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import ed25519,x25519
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from info_native_vectors import PROFILE,tree
public=lambda k:k.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
tlv=lambda items:b''.join(bytes([k,len(v)])+v for k,v in items)
def request(method,path,seq,body=b''):
 p=f'{method} {path} RTSP/1.0\r\nCSeq: {seq}\r\n'.encode()
 if body:p+=f'Content-Length: {len(body)}\r\n'.encode()
 return p+b'\r\n'+body
def record(key,p,counter):h=struct.pack('<H',len(p));return h+ChaCha20Poly1305(key).encrypt(b'\0'*4+struct.pack('<Q',counter),p,h)
def create(share,rtsp_oracle,plist_oracle):
 phone=ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(33,65)));identity=ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(1,33)))
 r=subprocess.run([str(plist_oracle)],input=(tree(PROFILE).hex()+'\n').encode(),capture_output=True);assert not r.returncode;info=bytes.fromhex(r.stdout.decode().strip());(share/'info-expected-body.bin').write_bytes(info);(share/'channel-controller-key.bin').write_bytes(public(phone));(share/'channel-accessory-key.bin').write_bytes(public(identity));totals=[]
 for epoch in [1,2,3]:
  client=x25519.X25519PrivateKey.from_private_bytes(bytes(101+i+epoch for i in range(32)));own=x25519.X25519PrivateKey.from_private_bytes(bytes(71+i+epoch*7 for i in range(32)));shared=client.exchange(own.public_key());hkdf=lambda salt,info:HKDF(hashes.SHA512(),32,salt,info).derive(shared);key=hkdf(b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info')
  m1=tlv([(6,b'\1'),(3,public(client))]);sub=tlv([(1,b'AZERA-CIPHER'),(10,identity.sign(public(own)+b'AZERA-CIPHER'+public(client)))]);m2=tlv([(6,b'\2'),(3,public(own)),(5,ChaCha20Poly1305(key).encrypt(b'\0'*4+b'PV-Msg02',sub,b''))]);sig=phone.sign(public(client)+b'phone'+public(own));m3=tlv([(6,b'\3'),(5,ChaCha20Poly1305(key).encrypt(b'\0'*4+b'PV-Msg03',tlv([(1,b'phone'),(10,sig)]),b''))])
  requests=[request('OPTIONS','*',1),request('SETUP','rtsp://headunit/session',2,b'bplist00'),request('POST','/pair-verify',3,m1),request('POST','/pair-verify',4,m3),request('GET','/info',5),request('SETUP','rtsp://headunit/session',6,b'bplist00'),request('OPTIONS','*',7)]
  statuses=[200,470,200,200,200,500,200];bodies=[b'',b'',m2,b'\6\1\4',info,b'',b''];types=[None,None,'application/pairing+tlv8','application/pairing+tlv8','application/x-apple-binary-plist',None,None];commands=[]
  for p,status,body,ct in zip(requests,statuses,bodies,types):
   line=p.hex()+' '+str(status)+' '+(body.hex() if body else '-')
   if ct:line+=' '+b'Content-Type'.hex()+' '+ct.encode().hex()
   commands.append(line)
  r=subprocess.run([str(rtsp_oracle)],input=('\n'.join(commands)+'\n').encode(),capture_output=True);assert not r.returncode,r.stderr.decode();responses=[bytes.fromhex(line.split()[-1]) for line in r.stdout.decode().splitlines()];assert len(responses)==7
  read=hkdf(b'Control-Salt',b'Control-Write-Encryption-Key');write=hkdf(b'Control-Salt',b'Control-Read-Encryption-Key')
  wire_requests=requests[:4]+[record(read,requests[4],0),record(read,requests[5]+requests[6],1)];wire_responses=responses[:4]+[record(write,p,i) for i,p in enumerate(responses[4:])]
  for i,(p,q) in enumerate(zip(requests,responses),1):(share/f'channel-request-{epoch}-{i}.bin').write_bytes(p);(share/f'channel-expected-{epoch}-{i}.bin').write_bytes(q)
  for i,p in enumerate(wire_requests,1):(share/f'channel-send-{epoch}-{i}.bin').write_bytes(p)
  (share/f'channel-wire-expected-{epoch}.bin').write_bytes(b''.join(wire_responses));totals.append((sum(map(len,wire_requests)),sum(map(len,wire_responses))))
 assert totals[0]==totals[1]==totals[2]
 return dict(requestBytes=totals[0][0],responseBytes=totals[0][1],statuses=statuses,infoBodyBytes=len(info),requestsEach=7,encryptedRequestsEach=3)
