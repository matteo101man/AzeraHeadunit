"""Full USB session vectors plus reference typed commands and mixed replies."""
import json
from usb_session_vectors import create as session_vectors
from event_service_vectors import command
def create(share,rtsp_oracle,plist_oracle):
 meta=session_vectors(share,rtsp_oracle,plist_oracle)
 for epoch in [1,2,3]:
  values=[dict(type='hidSendReport',uuid='2a2a2a2a',hidReport=bytes(range(1,9))),dict(type='setNightMode',params=dict(nightMode=False))]
  if epoch==3:values.append(dict(type='setNightMode',params=dict(nightMode=True)))
  for i,value in enumerate(values,1):(share/f'usb-service-command-{epoch}-{i}.expected').write_bytes(command(plist_oracle,(epoch-1)*2+i,value))
  for i,status in [(1,b'RTSP/1.0 200 OK'),(2,b'HTTP/1.1 404 Not Found')]:
   (share/f'usb-service-reply-{epoch}-{i}.bin').write_bytes(status+b'\r\nCSeq: '+str((epoch-1)*2+i).encode()+b'\r\nContent-Length: 0\r\n\r\n')
 (share/'usb-service-unsolicited.bin').write_bytes(b'HTTP/1.1 200 OK\r\nCSeq: 999\r\nContent-Length: 0\r\n\r\n')
 return meta
