"""Independent PCM SETUP added to the complete paired USB/screen scenario."""
import json,plistlib,subprocess
from admission_native_vectors import create as original
from startup_native_vectors import cseq
from channel_native_vectors import request,record
from pair_setup_vectors import hkdf
from info_native_vectors import tree
from cryptography.hazmat.primitives.asymmetric import x25519

def create(share,rtsp_oracle,plist_oracle):
 meta=original(share,rtsp_oracle,plist_oracle)
 def plist(value):
  r=subprocess.run([str(plist_oracle)],input=(tree(value).hex()+'\n').encode(),capture_output=True);assert not r.returncode;return bytes.fromhex(r.stdout.decode().strip())
 for epoch,item in enumerate(meta['epochs'],1):
  count=item['requests'];pos=item['screenSetupSeq'];pc=item['infoSeq']-1;old=item['initialSetupSeq']-1
  qs=[(share/f'channel-request-{epoch}-{i}.bin').read_bytes() for i in range(1,count+1)]
  rs=[(share/f'channel-expected-{epoch}-{i}.bin').read_bytes() for i in range(1,count+1)]
  offer=dict(streams=[dict(type=100,streamConnectionID=800+epoch,audioFormat=0x800,framesPerPacket=352,audioType='media')])
  reply=plist(dict(streams=[dict(type=100,dataPort=45500,controlPort=45501,streamConnectionID=800+epoch)]))
  q=request('SETUP','rtsp://headunit/session',pos+1,plistlib.dumps(offer,fmt=plistlib.FMT_BINARY,sort_keys=False))
  line=q.hex()+' 200 '+reply.hex()+' '+b'Content-Type'.hex()+' '+b'application/x-apple-binary-plist'.hex()
  r=subprocess.run([str(rtsp_oracle)],input=(line+'\n').encode(),capture_output=True);assert not r.returncode
  qs.insert(pos,q);rs.insert(pos,bytes.fromhex(r.stdout.decode().split()[-1]));item['statuses'].insert(pos,200)
  qs=[cseq(p,i) for i,p in enumerate(qs,1)];rs=[cseq(p,i) for i,p in enumerate(rs,1)]
  client=x25519.X25519PrivateKey.from_private_bytes(bytes(101+i+epoch for i in range(32)));server=x25519.X25519PrivateKey.from_private_bytes(bytes(71+i+epoch*7 for i in range(32)))
  shared=client.exchange(server.public_key());read=hkdf(shared,b'Control-Salt',b'Control-Write-Encryption-Key');write=hkdf(shared,b'Control-Salt',b'Control-Read-Encryption-Key')
  incoming=qs[:pc]+[record(read,qs[pc],0),record(read,qs[pc+1]+qs[pc+2],1)]+[record(read,q,2+i) for i,q in enumerate(qs[old:])]
  outgoing=rs[:pc]+[record(write,p,i) for i,p in enumerate(rs[pc:])]
  for i,(q,p) in enumerate(zip(qs,rs),1):(share/f'channel-request-{epoch}-{i}.bin').write_bytes(q);(share/f'channel-expected-{epoch}-{i}.bin').write_bytes(p)
  for i,p in enumerate(incoming,1):(share/f'channel-send-{epoch}-{i}.bin').write_bytes(p)
  (share/f'channel-wire-expected-{epoch}.bin').write_bytes(b''.join(outgoing))
  item.update(requests=len(qs),requestBytes=sum(map(len,incoming)),responseBytes=sum(map(len,outgoing)),audioSetupSeq=pos+1,audioStreamID=800+epoch,screenTeardownSeq=item['screenTeardownSeq']+1 if epoch!=3 else 0,fullTeardownSeq=item['fullTeardownSeq']+1 if epoch!=3 else 0)
 # The unmodified phone-model activation already includes main-audio ownership.
 value=plistlib.loads((share/'usb-focus-activate.request').read_bytes().split(b'\r\n\r\n',1)[1]);assert [r for r in value['params']['resources'] if r['resourceID']==2]==[dict(resourceID=2,entity=1,permanentEntity=1)]
 meta.update(requests=40,encryptedRequests=25,requestBytes=sum(i['requestBytes'] for i in meta['epochs']),responseBytes=sum(i['responseBytes'] for i in meta['epochs']),audioSetups=3)
 (share/'enrollment-vectors.json').write_text(json.dumps(meta,indent=2)+'\n');return meta
