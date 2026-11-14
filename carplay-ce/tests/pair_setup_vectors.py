"""Independent Python phone for standard persistent SRP/TLV enrollment."""
import hashlib,re,uuid
from pathlib import Path
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import ed25519
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
ROOT=Path(__file__).resolve().parents[2]
REFERENCE=ROOT/'analysis/carplay-research/projection-reference/native/crates/livi-cp/src/srp.rs'
N=int(''.join(re.findall(r'[0-9A-F]{20,}',REFERENCE.read_text().split('const N_BYTES')[0])),16)
H=lambda *p:hashlib.sha512(b''.join(p)).digest()
pad=lambda n:n.to_bytes(384,'big')
minimal=lambda n:n.to_bytes(max(1,(n.bit_length()+7)//8),'big')
integer=lambda p:int.from_bytes(p,'big')
public=lambda k:k.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
hkdf=lambda k,s,i:HKDF(hashes.SHA512(),32,s,i).derive(k)
def tlv(items):
 out=b'';last=None
 for k,p in items:
  if k==last:out+=b'\xff\0'
  for start in range(0,max(1,len(p)),255):chunk=p[start:start+255];out+=bytes([k,len(chunk)])+chunk
  last=k
 return out
def decode(p):
 fields={};offset=0;previous=None
 while offset<len(p):
  assert offset+2<=len(p);k,n=p[offset:offset+2];offset+=2;assert offset+n<=len(p);chunk=p[offset:offset+n];offset+=n
  fields[k]=fields.get(k,b'')+chunk if previous==(k,255) else chunk;previous=(k,n)
 return fields
def fixture_identity():
 entropy=bytes(range(1,49));identifier=bytearray(entropy[32:]);identifier[6]=(identifier[6]&15)|64;identifier[8]=(identifier[8]&63)|128
 return str(uuid.UUID(bytes=bytes(identifier))).encode(),entropy[:32]
def vectors(entropy=bytes(range(48)),code=b'3939',controller=b'phone',phone_seed=bytes(range(33,65)),accessory=None):
 identifier,seed=accessory or fixture_identity();identity=ed25519.Ed25519PrivateKey.from_private_bytes(seed);phone=ed25519.Ed25519PrivateKey.from_private_bytes(phone_seed)
 salt,b=entropy[:16],integer(entropy[16:]);a=integer(b'\x42'*32);g=5;k=integer(H(pad(N),pad(g)));x=integer(H(salt,H(b'Pair-Setup',b':',code)));v=pow(g,x,N);B=(k*v+pow(g,b,N))%N;A=pow(g,a,N);u=integer(H(pad(A),pad(B)));S=pow((B-k*pow(g,x,N))%N,a+u*x,N);key=H(minimal(S));xor=bytes(x^y for x,y in zip(H(pad(N)),H(minimal(g))));proof=H(xor,H(b'Pair-Setup'),salt,pad(A),pad(B),key);server=H(pad(A),proof,key)
 encrypt=hkdf(key,b'Pair-Setup-Encrypt-Salt',b'Pair-Setup-Encrypt-Info');csign=hkdf(key,b'Pair-Setup-Controller-Sign-Salt',b'Pair-Setup-Controller-Sign-Info');asign=hkdf(key,b'Pair-Setup-Accessory-Sign-Salt',b'Pair-Setup-Accessory-Sign-Info')
 sub=tlv([(1,controller),(3,public(phone)),(10,phone.sign(csign+controller+public(phone)))])
 reply=tlv([(1,identifier),(3,public(identity)),(10,identity.sign(asign+identifier+public(identity)))])
 return dict(M1=tlv([(6,b'\1'),(0,b'\0')]),M2=tlv([(6,b'\2'),(3,pad(B)),(2,salt)]),M3=tlv([(6,b'\3'),(3,pad(A)),(4,proof)]),M4=tlv([(6,b'\4'),(4,server)]),M5=tlv([(6,b'\5'),(5,ChaCha20Poly1305(encrypt).encrypt(b'\0'*4+b'PS-Msg05',sub,b''))]),M6=tlv([(6,b'\6'),(5,ChaCha20Poly1305(encrypt).encrypt(b'\0'*4+b'PS-Msg06',reply,b''))]),key=key,encrypt=encrypt,phone=phone,controller=controller,identifier=identifier,seed=seed,entropy=entropy)
