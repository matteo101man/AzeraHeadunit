"""Take/Untake bytes and notifications from the unmodified phone resource model."""
import json,subprocess
from startup_native_vectors import create as original,profile
from event_service_vectors import command
import resource_oracle as oracle
def create(share,rtsp_oracle,plist_oracle):
 meta=original(share,rtsp_oracle,plist_oracle);take=oracle.permanent(True);untake=oracle.permanent(False)
 lines=[oracle.line(profile()['modes']['resources'][0],True),'claim',oracle.line(take['params']['resources'][0]),oracle.line(untake['params']['resources'][0])];states=oracle.run(lines)
 assert states[0]['params']['resources'][0]['permanentEntity']==2
 values=dict(initial=states[1],take=states[2],untake=states[3]);model=oracle.build()
 (share/'permanent-model.json').write_text(json.dumps(dict(commit=model['commit'],lines=lines,states=states,values=values),indent=2)+'\n')
 for name,seq,key in [('initial',1,'initial'),('loss',9001,'take'),('restore',9002,'untake')]:
  q=command(plist_oracle,seq,oracle.wire_value(values[key]));r=subprocess.run([str(rtsp_oracle)],input=(q.hex()+' 200 -\n').encode(),capture_output=True);assert not r.returncode;reply=bytes.fromhex(r.stdout.decode().split()[-1])
  if name=='initial':(share/'usb-event-request-1.bin').write_bytes(q);(share/'usb-event-response-1.expected').write_bytes(reply)
  else:(share/f'usb-focus-{name}.request').write_bytes(q);(share/f'usb-focus-{name}.reply').write_bytes(reply)
 for epoch in [1,2,3]:
  for name,seq,value in [('borrow',(epoch-1)*10+9,take),('unborrow',(epoch-1)*10+10,untake)]:
   (share/f'usb-screen-transfer-{name}-{epoch}.expected').write_bytes(command(plist_oracle,seq,value))
 return meta
