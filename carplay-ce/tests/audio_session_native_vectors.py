"""Independent deterministic phone session and per-stream audio keys; lab only."""
import json,struct,subprocess
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import ed25519,x25519
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
from info_native_vectors import tree
def public(k):return k.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
def hkdf(shared,salt,label):return HKDF(hashes.SHA512(),32,salt,label).derive(shared)
def tlv(items):return b''.join(bytes([k,len(v)])+v for k,v in items)
def request(method,path,seq,body=b''):
 head=f'{method} {path} RTSP/1.0\r\nCSeq: {seq}\r\n'.encode()
 if body:head+=f'Content-Length: {len(body)}\r\n'.encode()
 return head+b'\r\n'+body
def record(key,p,n):head=struct.pack('<H',len(p));return head+ChaCha20Poly1305(key).encrypt(bytes(4)+struct.pack('<Q',n),p,head)
def create(share,rtsp_oracle,plist_oracle):
 def bp(value):
  r=subprocess.run([str(plist_oracle)],input=(tree(value).hex()+'\n').encode(),capture_output=True,check=True);return bytes.fromhex(r.stdout.decode().strip())
 def response(q,body=b'',ct=None):
  line=q.hex()+' 200 '+(body.hex() if body else '-')
  if ct:line+=' '+b'Content-Type'.hex()+' '+ct.encode().hex()
  r=subprocess.run([str(rtsp_oracle)],input=(line+'\n').encode(),capture_output=True,check=True);return bytes.fromhex(r.stdout.decode().split()[-1])
 client=x25519.X25519PrivateKey.from_private_bytes(bytes(range(101,133)));accessory=x25519.X25519PrivateKey.from_private_bytes(bytes(range(71,103)));identity=ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(1,33)));phone=ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(151,183)))
 shared=client.exchange(accessory.public_key());enc=hkdf(shared,b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info');read=hkdf(shared,b'Control-Salt',b'Control-Write-Encryption-Key');write=hkdf(shared,b'Control-Salt',b'Control-Read-Encryption-Key')
 m1=tlv([(6,b'\1'),(3,public(client))]);sub=tlv([(1,b'AZERA-CIPHER'),(10,identity.sign(public(accessory)+b'AZERA-CIPHER'+public(client)))])
 m2=tlv([(6,b'\2'),(3,public(accessory)),(5,ChaCha20Poly1305(enc).encrypt(bytes(4)+b'PV-Msg02',sub,b''))]);sub=tlv([(1,b'phone'),(10,phone.sign(public(client)+b'phone'+public(accessory)))])
 m3=tlv([(6,b'\3'),(5,ChaCha20Poly1305(enc).encrypt(bytes(4)+b'PV-Msg03',sub,b''))]);items=[];keys=[]
 for kind,body,answer in [(1,m1,m2),(2,m3,b'\6\1\4')]:
  q=request('POST','/pair-verify',len(items)+1,body);items.append((kind,q,response(q,answer,'application/pairing+tlv8')))
 commands=[(3,'SETUP',dict(timingPort=0,timingProtocol='NTP'),dict(timingPort=45401,eventPort=45405,enabledFeatures=[])),(4,'RECORD',None,None)]
 for i,(fmt,frames) in enumerate([(0x10,320),(0x800,352),(0x8000,352)]):
  identifier=800+i;salt=b'DataStream-Salt'+str(identifier).encode();keys.append(hkdf(shared,salt,b'DataStream-Output-Encryption-Key')+hkdf(shared,salt,b'DataStream-Input-Encryption-Key'))
  commands.append((10+i,'SETUP',dict(streams=[dict(type=100,audioFormat=fmt,streamConnectionID=identifier,framesPerPacket=frames,audioType='media')]),dict(streams=[dict(type=100,dataPort=45403,controlPort=45404,streamConnectionID=identifier)])))
  commands.append((20+i,'TEARDOWN',dict(streams=[dict(type=100,streamConnectionID=identifier)]) if i<2 else None,None))
 for counter,(kind,method,body,answer) in enumerate(commands):
  q=request(method,'rtsp://headunit/session',len(items)+1,bp(body) if body is not None else b'');r=response(q,bp(answer) if answer is not None else b'','application/x-apple-binary-plist' if answer is not None else None);items.append((kind,record(read,q,counter),record(write,r,counter)))
 wire=b''.join(struct.pack('<3I',kind,len(q),len(r))+q+r for kind,q,r in items);(share/'audio-session-control.bin').write_bytes(wire);(share/'audio-session-phone.bin').write_bytes(public(phone))
 meta=dict(scope='Synthetic phone credentials and local control delivery only.',messages=len(items),kinds=[kind for kind,_,_ in items],requestBytes=sum(len(q) for _,q,_ in items),replyBytes=sum(len(r) for _,_,r in items),clientPrivate=bytes(range(101,133)).hex(),phonePublic=public(phone).hex(),accessoryPublic=public(accessory).hex(),streamIDs=[800,801,802],audioKeys=b''.join(keys).hex())
 (share/'audio-session-vectors.json').write_text(json.dumps(meta,indent=2)+'\n');return meta
