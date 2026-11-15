"""Synthetic paired-event phone ownership assertions, same session as audio."""
import json,struct,subprocess
from audio_session_native_vectors import create as session_create,hkdf,public,request,record
from cryptography.hazmat.primitives.asymmetric import x25519
from info_native_vectors import tree
def create(share,rtsp_oracle,plist_oracle):
 meta=session_create(share,rtsp_oracle,plist_oracle);client=x25519.X25519PrivateKey.from_private_bytes(bytes(range(101,133)));shared=client.exchange(x25519.X25519PublicKey.from_public_bytes(bytes.fromhex(meta['accessoryPublic'])))
 read=hkdf(shared,b'Events-Salt',b'Events-Read-Encryption-Key');write=hkdf(shared,b'Events-Salt',b'Events-Write-Encryption-Key');records=[]
 for index,entity in enumerate([1,2]):
  value=dict(type='modesChanged',params=dict(resources=[dict(resourceID=1,entity=1,permanentEntity=1),dict(resourceID=2,entity=entity,permanentEntity=1)]))
  r=subprocess.run([str(plist_oracle)],input=(tree(value).hex()+'\n').encode(),capture_output=True,check=True);body=bytes.fromhex(r.stdout.decode().strip());q=request('POST','/command',901+index,body).replace(b'\r\nContent-Length:',b'\r\nContent-Type: application/x-apple-binary-plist\r\nContent-Length:')
  r=subprocess.run([str(rtsp_oracle)],input=(q.hex()+' 200 -\n').encode(),capture_output=True,check=True);answer=bytes.fromhex(r.stdout.decode().split()[-1]);incoming=record(read,q,index);outgoing=record(write,answer,index);records.append(struct.pack('<3I',index+1,len(incoming),len(outgoing))+incoming+outgoing)
 (share/'audio-resource-events.bin').write_bytes(b''.join(records));meta.update(resourceEventRequests=2,audioResourceEntities=[1,2],screenResourceEntities=[1,1]);(share/'audio-session-vectors.json').write_text(json.dumps(meta,indent=2)+'\n');return meta
