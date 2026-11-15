"""Replay archived synthetic handshakes, encrypted RTSP and reply-commit traces."""
from pathlib import Path
import hashlib,json,plistlib,struct
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import ed25519,x25519
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
ROOT=Path(__file__).resolve().parents[1];HERE=ROOT/'carplay-ce';sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def hkdf(shared,salt,label):return HKDF(hashes.SHA512(),32,salt,label).derive(shared)
def rtsp(raw):
 head,body=raw.split(b'\r\n\r\n',1);lines=head.split(b'\r\n');fields={}
 for line in lines[1:]:
  key,value=line.split(b':',1);assert key.lower() not in fields;fields[key.lower()]=value.strip()
 assert int(fields.get(b'content-length',b'0'))==len(body);return lines[0],body
def tlv(raw):
 out={};at=0
 while at<len(raw):
  assert len(raw)-at>=2;k,n=raw[at:at+2];at+=2;assert n<=len(raw)-at;out[k]=out.get(k,b'')+raw[at:at+n];at+=n
 return out
def public(key):return key.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
def opened(key,raw,counter):
 n=int.from_bytes(raw[:2],'little');assert len(raw)==n+18
 return ChaCha20Poly1305(key).decrypt(bytes(4)+struct.pack('<Q',counter),raw[2:],raw[:2])
results=[]
for folder,groups,wire in [('audio-session-tests',14,False),('audio-session-wire-tests',4,True)]:
 directory=HERE/'build'/folder;proof_path=directory/'validation.json';p=json.loads(proof_path.read_text());assert p['passed'] and p['groups']==groups
 assert p['actualPairVerify'] and p['actualEncryptedAudioSETUP'] and p['lastReplyByteCommitVerified'] and p['UDPBoundaryMocked']==(not wire)
 if wire:assert p['realLwIP'] and p['TCPBoundaryMocked'] and len(p['fixtureTCPExportDefines'])==8
 else:assert p['underlyingSessionBytes']==203744
 for name,h in p['sourceSHA256'].items():assert sha(ROOT/name)==h,name
 assert sha(directory/'harness.elf')==p['armSHA256'];assert sha(directory/'protocol-trace.json')==p['protocolTraceSHA256']
 trace=json.loads((directory/'protocol-trace.json').read_text());keys=[]
 for h in trace['handshakes']:
  request1,response2,request3,response4=[bytes.fromhex(h[n]) for n in ['request1','response2','request3','response4']]
  m1=tlv(rtsp(request1)[1]);m2=tlv(rtsp(response2)[1]);m3=tlv(rtsp(request3)[1]);m4=tlv(rtsp(response4)[1]);assert m1[6]==b'\1' and m2[6]==b'\2' and m3[6]==b'\3' and m4=={6:b'\4'}
  client=x25519.X25519PrivateKey.from_private_bytes(bytes.fromhex(h['clientPrivate']));assert public(client)==m1[3]
  shared=client.exchange(x25519.X25519PublicKey.from_public_bytes(m2[3]));key=hkdf(shared,b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info')
  sub2=tlv(ChaCha20Poly1305(key).decrypt(bytes(4)+b'PV-Msg02',m2[5],b''));assert sub2[1]==b'AZERA-CIPHER'
  ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(1,33))).public_key().verify(sub2[10],m2[3]+sub2[1]+m1[3])
  sub3=tlv(ChaCha20Poly1305(key).decrypt(bytes(4)+b'PV-Msg03',m3[5],b''));assert sub3[1]==b'phone'
  ed25519.Ed25519PublicKey.from_public_bytes(bytes.fromhex(h['phonePublic'])).verify(sub3[10],m1[3]+sub3[1]+m2[3])
  keys.append((hkdf(shared,b'Control-Salt',b'Control-Write-Encryption-Key'),hkdf(shared,b'Control-Salt',b'Control-Read-Encryption-Key'),shared))
 messages={};audio_replies=0;audio_ids={}
 for msg in trace['messages']:
  read,write,shared=keys[msg['handshake']];q=opened(read,bytes.fromhex(msg['request']),msg['counter']);answer=opened(write,bytes.fromhex(msg['response']),msg['counter']);method,body=rtsp(q);status,response=rtsp(answer);assert int(status.split()[1])==msg['status']
  role='other'
  if method.startswith(b'RECORD '):role='record'
  if msg['status']==200 and method.startswith(b'SETUP ') and body:
   request=plistlib.loads(body);streams=request.get('streams',[])
   if len(streams)==1 and streams[0]['type'] in [100,101,102]:
    offer=streams[0];reply=plistlib.loads(response);assert set(reply)=={'streams'} and len(reply['streams'])==1;actual=reply['streams'][0];identifier=actual.pop('streamConnectionID');assert actual==dict(type=offer['type'],dataPort=45500,controlPort=45501)
    # plistlib treats eight-byte high-bit integers as signed; the C/Rust
    # protocol model uses their exact uint64 bits. Strings stay exact.
    wanted=offer['streamConnectionID'];assert (isinstance(identifier,int) and (identifier&0xffffffffffffffff)==wanted) if isinstance(wanted,int) else identifier==wanted
    role='audio';audio_replies+=1
    canonical=str(offer['streamConnectionID']).encode();audio_ids.setdefault(msg['handshake'],set()).add(canonical)
  messages[msg['handshake'],msg['token']]=dict(remaining=len(bytes.fromhex(msg['response'])),role=role,status=msg['status'])
 partial=final_audio=final_record=0;partial_roles=set()
 for e in trace['advances']:
  msg=messages[e['handshake'],e['token']]
  if e['result']!=0:continue
  assert 0<e['bytes']<=msg['remaining'];msg['remaining']-=e['bytes'];before=e['before'];after=e['after']
  if msg['remaining']:
   assert [before[i] for i in [5,6,9,11,12]]==[after[i] for i in [5,6,9,11,12]];partial+=1;partial_roles.add(msg['role'])
  elif msg['status']==200:
   if msg['role']=='audio':assert after[5]==1 and after[6]==int(bool(before[12]&2));final_audio+=1
   if msg['role']=='record':assert after[12]&2;assert not after[3] or after[6];final_record+=1
 assert {'audio','record'}<=partial_roles and final_audio>=1 and final_record>=1 and audio_replies>=1
 if wire:
  def verify_frame(path,identifier):
   frame=path.read_bytes();assert frame[:14]==bytes.fromhex('02a0b0c0d0e002123456789a86dd');udp=frame[54:];assert struct.unpack('!HHH',udp[:6])==(7001,45500,len(udp));data=frame[22:54]+struct.pack('!I3xB',len(udp),17)+udp
   if len(data)&1:data+=b'\0'
   total=sum(struct.unpack('!'+str(len(data)//2)+'H',data))
   while total>>16:total=(total&65535)+(total>>16)
   assert total==65535;p=udp[8:];shared=keys[0][2];key=hkdf(shared,b'DataStream-Salt'+str(identifier).encode(),b'DataStream-Output-Encryption-Key')
   pcm=ChaCha20Poly1305(key).decrypt(bytes(4)+p[-8:],p[12:-8],p[4:12]);assert pcm==struct.pack('>320h',*[i-160 for i in range(320)])
  for name,field,identifier in [('negotiated-downlink.bin','negotiatedDownlinkSHA256',72),('fresh-downlink.bin','freshDownlinkSHA256',73)]:assert sha(directory/name)==p[field];verify_frame(directory/name,identifier)
 results.append(dict(realUDP=wire,groups=groups,handshakes=len(keys),encryptedMessages=len(trace['messages']),audioSetupReplies=audio_replies,partialReplyAdvances=partial,committedAudioReplies=final_audio,committedRecordReplies=final_record,proofSHA256=sha(proof_path)))
report=dict(passed=True,producerSHA256=sha(Path(__file__)),runs=results,physicalPhoneTested=False,nativeCETested=False,capabilityAdvertisementEnabled=False,scope='Independent replay of synthetic pair signatures/shared secrets, all encrypted RTSP records, exact audio plist replies, final-byte admission traces and negotiated-key Ethernet PCM. Actual ARM UDP composition is separate from its mocked TCP boundary and from prior native waveOut proof; no combined native session/playback or physical CarPlay claim.')
out=HERE/'build/audio-session-tests/checkpoint.json';out.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
