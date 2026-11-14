"""Unauthenticated control traffic; reference Rust generates expected responses."""
REQUESTS=[
 b'OPTIONS * RTSP/1.0\r\nCSeq: 1\r\n\r\n',
 b'SETUP rtsp://headunit/session RTSP/1.0\r\nCSeq: 2\r\nContent-Type: application/x-apple-binary-plist\r\nContent-Length: 8\r\n\r\nbplist00',
 b'OPTIONS * RTSP/1.0\r\nCSeq: 3\r\n\r\n',
]
STATUSES=[200,470,200]
def create(share,oracle):
 import subprocess
 commands=[p.hex()+' '+str(s)+' -' for p,s in zip(REQUESTS,STATUSES)]
 r=subprocess.run([str(oracle)],input=('\n'.join(commands)+'\n').encode(),capture_output=True);assert r.returncode==0,r.stderr.decode()
 responses=[bytes.fromhex(line.split()[-1]) for line in r.stdout.decode().splitlines()];assert len(responses)==3
 for i,(request,response) in enumerate(zip(REQUESTS,responses),1):
  (share/f'rtsp-request-{i}.bin').write_bytes(request);(share/f'rtsp-expected-{i}.bin').write_bytes(response)
 return dict(requestBytes=sum(map(len,REQUESTS)),responseBytes=sum(map(len,responses)),statuses=STATUSES)
