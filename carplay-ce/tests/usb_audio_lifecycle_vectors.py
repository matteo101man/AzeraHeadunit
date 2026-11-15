"""Long mono PCM packets exercise real queued-buffer retirement over USB."""
from pathlib import Path
import json,plistlib,subprocess
parent=Path(__file__).with_name('usb_audio_native_vectors.py');code=parent.read_text()
assert code.count('audioFormat=0x800,framesPerPacket=352')==1
code=code.replace('audioFormat=0x800,framesPerPacket=352','audioFormat=0x10,framesPerPacket=704')
scope={'__file__':str(parent)};exec(compile(code,str(parent),'exec'),scope);base_create=scope['create']

def create(share,rtsp_oracle,plist_oracle):
 meta=base_create(share,rtsp_oracle,plist_oracle)
 from event_service_vectors import command
 for epoch in [1,2]:
  value=dict(type='modesChanged',params=dict(resources=[dict(resourceID=2,entity=2,permanentEntity=1)]))
  q=command(plist_oracle,9100+epoch,value)
  r=subprocess.run([str(rtsp_oracle)],input=(q.hex()+' 200 -\n').encode(),capture_output=True);assert not r.returncode
  (share/f'usb-audio-loss-{epoch}.request').write_bytes(q);(share/f'usb-audio-loss-{epoch}.reply').write_bytes(bytes.fromhex(r.stdout.decode().split()[-1]))
 meta.update(audioRate=16000,audioChannels=1,audioFrames=704,lossNotifications=2,burstPacketsPerEpoch=4)
 (share/'enrollment-vectors.json').write_text(json.dumps(meta,indent=2)+'\n');return meta
