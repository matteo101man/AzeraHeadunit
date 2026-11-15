"""Retain control/session vectors; add independently encoded real touch commands."""
import struct
from usb_event_service_vectors import create as original
from event_service_vectors import command
def contacts(epoch):
 values=[(150,100,1),(450,250,1),(790,470,1),(400,448,0),(300,180,1),(300,180,0)]
 if epoch==3:values.append((350,200,1))
 return values
def report(x,y,down):
 def axis(p,origin,extent,maximum):return 0 if p<=origin else maximum if p>=origin+extent-1 else ((p-origin)*maximum+(extent-1)//2)//(extent-1)
 return bytes([0,down])+struct.pack('<HH',axis(x,100,600,800),axis(y,60,360,480))+bytes([1,0,0,0,0,0])
def create(share,rtsp_oracle,plist_oracle):
 meta=original(share,rtsp_oracle,plist_oracle)
 for epoch in [1,2,3]:
  base=(epoch-1)*8;values=[dict(type='hidSendReport',uuid='2a2a2a2a',hidReport=bytes(range(1,9))),dict(type='setNightMode',params=dict(nightMode=False))]
  if epoch==3:values.append(dict(type='setNightMode',params=dict(nightMode=True)))
  for i,value in enumerate(values,1):(share/f'usb-service-command-{epoch}-{i}.expected').write_bytes(command(plist_oracle,base+i if i<3 else 26,value))
  for i,status in [(1,b'RTSP/1.0 200 OK'),(2,b'HTTP/1.1 404 Not Found')]:
   (share/f'usb-service-reply-{epoch}-{i}.bin').write_bytes(status+b'\r\nCSeq: '+str(base+i).encode()+b'\r\nContent-Length: 0\r\n\r\n')
  for i,(x,y,down) in enumerate(contacts(epoch),1):
   seq=base+2+i;p=report(x,y,down);(share/f'usb-touch-command-{epoch}-{i}.expected').write_bytes(command(plist_oracle,seq,dict(type='hidSendReport',uuid='2a2a2a2a',hidReport=p)))
   (share/f'usb-touch-reply-{epoch}-{i}.bin').write_bytes(b'RTSP/1.0 200 OK\r\nCSeq: '+str(seq).encode()+b'\r\nContent-Length: 0\r\n\r\n')
 return meta
