"""The independent phone starts native-owned and awaits the real UI request."""
import re,json,subprocess
from permanent_native_vectors import create as original,profile
from event_service_vectors import command
import resource_oracle as oracle

def create(share,rtsp_oracle,plist_oracle):
 meta=original(share,rtsp_oracle,plist_oracle)
 # Only event CSeq values change. Control-channel sequence numbers do not.
 for epoch in [1,2,3]:
  patterns=[f'usb-service-command-{epoch}-*.expected',f'usb-service-reply-{epoch}-*.bin',f'usb-touch-command-{epoch}-*.expected',f'usb-touch-reply-{epoch}-*.bin',f'usb-screen-transfer-*-{epoch}.expected',f'usb-screen-transfer-*-{epoch}.reply']
  for pattern in patterns:
   for p in share.glob(pattern):
    raw=p.read_bytes();old=int(re.search(rb'\r\nCSeq: (\d+)\r\n',raw)[1]);new=old+epoch-1+int(old>(epoch-1)*10+2)
    p.write_bytes(re.sub(rb'(\r\nCSeq: )\d+(\r\n)',lambda m:m[1]+str(new).encode()+m[2],raw,count=1))
 untake=oracle.permanent(False);take=oracle.permanent(True)
 lines=[oracle.line(profile()['modes']['resources'][0],True),oracle.line(untake['params']['resources'][0]),oracle.line(take['params']['resources'][0]),oracle.line(untake['params']['resources'][0])]
 states=oracle.run(lines);values=dict(initial=states[0],activate=states[1],take=states[2],untake=states[3])
 (share/'permanent-model.json').write_text(json.dumps(dict(commit=oracle.build()['commit'],lines=lines,states=states,values=values),indent=2)+'\n')
 for name,seq,key in [('initial',1,'initial'),('activate',9000,'activate'),('loss',9001,'take'),('restore',9002,'untake')]:
  q=command(plist_oracle,seq,oracle.wire_value(values[key]));r=subprocess.run([str(rtsp_oracle)],input=(q.hex()+' 200 -\n').encode(),capture_output=True);assert not r.returncode;reply=bytes.fromhex(r.stdout.decode().split()[-1])
  if name=='initial':(share/'usb-event-request-1.bin').write_bytes(q);(share/'usb-event-response-1.expected').write_bytes(reply)
  else:(share/f'usb-focus-{name}.request').write_bytes(q);(share/f'usb-focus-{name}.reply').write_bytes(reply)
 for epoch in [1,2,3]:
  seq=(epoch-1)*11+3;(share/f'usb-admission-command-{epoch}.expected').write_bytes(command(plist_oracle,seq,untake))
  (share/f'usb-admission-reply-{epoch}.bin').write_bytes(f'RTSP/1.0 200 OK\r\nCSeq: {seq}\r\nContent-Length: 0\r\n\r\n'.encode())
 return meta
