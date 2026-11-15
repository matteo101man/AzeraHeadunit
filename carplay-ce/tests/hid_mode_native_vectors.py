"""Replace the second lab request with the actual phone's default-mode command."""
from projection_native_vectors import create as original
from event_service_vectors import command
import subprocess
def create(share,rtsp_oracle,plist_oracle):
 meta=original(share,rtsp_oracle,plist_oracle)
 q=command(plist_oracle,2,dict(type='hidSetInputMode',params=dict(hidInputMode=0,uuid='2a2a2a2a')))
 (share/'usb-event-request-2.bin').write_bytes(q)
 r=subprocess.run([str(rtsp_oracle)],input=(q.hex()+' 200 -\n').encode(),capture_output=True);assert not r.returncode
 (share/'usb-event-response-2.expected').write_bytes(bytes.fromhex(r.stdout.decode().split()[-1]))
 return meta
