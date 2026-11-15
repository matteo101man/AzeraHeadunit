"""Actual screen-owner notifications within the existing paired USB vectors."""
from hid_mode_native_vectors import create as original
from event_service_vectors import command
import subprocess
def value(entity):return dict(type='modesChanged',params=dict(resources=[dict(resourceID=1,entity=entity,permanentEntity=1)]))
def create(share,rtsp_oracle,plist_oracle):
 meta=original(share,rtsp_oracle,plist_oracle)
 for name,seq,entity in [('initial',1,1),('loss',9001,2),('restore',9002,1)]:
  q=command(plist_oracle,seq,value(entity));r=subprocess.run([str(rtsp_oracle)],input=(q.hex()+' 200 -\n').encode(),capture_output=True);assert not r.returncode
  reply=bytes.fromhex(r.stdout.decode().split()[-1])
  if name=='initial':(share/'usb-event-request-1.bin').write_bytes(q);(share/'usb-event-response-1.expected').write_bytes(reply)
  else:(share/f'usb-focus-{name}.request').write_bytes(q);(share/f'usb-focus-{name}.reply').write_bytes(reply)
 return meta
