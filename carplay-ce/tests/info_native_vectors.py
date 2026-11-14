"""Reference-generated /info response and unpaired RTSP request fixtures."""
import struct,subprocess
PROFILE=dict(sourceVersion='0.1-lab',features=0,statusFlags=4,model='AzeraCE',manufacturer='Community',deviceID='AZERA-LAB-ONLY',name='Azera Headunit',bluetoothIDs=[],nightMode=False,rightHandDrive=False,displays=[],hidDevices=[])
def tree(value):
 if isinstance(value,bool):return bytes([0,int(value)])
 if isinstance(value,int):return b'\1'+struct.pack('>Q',value)
 if isinstance(value,str):p=value.encode();return b'\3'+struct.pack('>I',len(p))+p
 if isinstance(value,list):return b'\5'+struct.pack('>I',len(value))+b''.join(tree(v) for v in value)
 return b'\6'+struct.pack('>I',len(value))+b''.join(struct.pack('>I',len(k.encode()))+k.encode()+tree(v) for k,v in value.items())
def create(share,rtsp_oracle,plist_oracle):
 r=subprocess.run([str(plist_oracle)],input=(tree(PROFILE).hex()+'\n').encode(),capture_output=True);assert r.returncode==0,r.stderr.decode();body=bytes.fromhex(r.stdout.decode().strip());(share/'info-expected-body.bin').write_bytes(body)
 requests=[b'OPTIONS * RTSP/1.0\r\nCSeq: 1\r\n\r\n',b'GET /info RTSP/1.0\r\nCSeq: 2\r\n\r\n',b'SETUP rtsp://headunit/session RTSP/1.0\r\nCSeq: 3\r\nContent-Type: application/x-apple-binary-plist\r\nContent-Length: 8\r\n\r\nbplist00',b'OPTIONS * RTSP/1.0\r\nCSeq: 4\r\n\r\n']
 statuses=[200,200,470,200];commands=[]
 for i,(p,status) in enumerate(zip(requests,statuses)):
  line=p.hex()+' '+str(status)+' '+(body.hex() if i==1 else '-')
  if i==1:line+=' '+b'Content-Type'.hex()+' '+b'application/x-apple-binary-plist'.hex()
  commands.append(line)
 r=subprocess.run([str(rtsp_oracle)],input=('\n'.join(commands)+'\n').encode(),capture_output=True);assert r.returncode==0,r.stderr.decode();responses=[bytes.fromhex(line.split()[-1]) for line in r.stdout.decode().splitlines()];assert len(responses)==4
 for i,(request,response) in enumerate(zip(requests,responses),1):(share/f'rtsp-request-{i}.bin').write_bytes(request);(share/f'rtsp-expected-{i}.bin').write_bytes(response)
 return dict(requestBytes=sum(map(len,requests)),responseBytes=sum(map(len,responses)),statuses=statuses,infoBodyBytes=len(body))
