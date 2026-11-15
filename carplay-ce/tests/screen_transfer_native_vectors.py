"""Independent commands/response sequences for local UI borrow and return."""
from screen_focus_native_vectors import create as original
from usb_main_touch_vectors import contacts,report
from event_service_vectors import command
def value(borrow):
 r=dict(resourceID=1,transferType=3 if borrow else 4,borrowID='AzeraNativeUI')
 if borrow:r.update(transferPriority=500,unborrowConstraint=500)
 return dict(type='changeModes',params=dict(resources=[r]))
def hid_sequence(epoch,ordinal):return (epoch-1)*10+2+ordinal+(1 if ordinal==6 else 2 if ordinal==7 else 0)
def create(share,rtsp_oracle,plist_oracle):
 meta=original(share,rtsp_oracle,plist_oracle)
 for epoch in [1,2,3]:
  base=(epoch-1)*10
  for i,body in [(1,dict(type='hidSendReport',uuid='2a2a2a2a',hidReport=bytes(range(1,9)))),(2,dict(type='setNightMode',params=dict(nightMode=False)))]+([(3,dict(type='setNightMode',params=dict(nightMode=True)))] if epoch==3 else []):
   (share/f'usb-service-command-{epoch}-{i}.expected').write_bytes(command(plist_oracle,base+i if i<3 else 32,body))
  for i,status in [(1,b'RTSP/1.0 200 OK'),(2,b'HTTP/1.1 404 Not Found')]:
   (share/f'usb-service-reply-{epoch}-{i}.bin').write_bytes(status+b'\r\nCSeq: '+str(base+i).encode()+b'\r\nContent-Length: 0\r\n\r\n')
  for i,(x,y,down) in enumerate(contacts(epoch),1):
   seq=hid_sequence(epoch,i);(share/f'usb-touch-command-{epoch}-{i}.expected').write_bytes(command(plist_oracle,seq,dict(type='hidSendReport',uuid='2a2a2a2a',hidReport=report(x,y,down))))
   (share/f'usb-touch-reply-{epoch}-{i}.bin').write_bytes(f'RTSP/1.0 200 OK\r\nCSeq: {seq}\r\nContent-Length: 0\r\n\r\n'.encode())
  for name,seq,borrow in [('borrow',base+8,True),('unborrow',base+10,False)]:
   (share/f'usb-screen-transfer-{name}-{epoch}.expected').write_bytes(command(plist_oracle,seq,value(borrow)))
   (share/f'usb-screen-transfer-{name}-{epoch}.reply').write_bytes(f'RTSP/1.0 200 OK\r\nCSeq: {seq}\r\nContent-Length: 0\r\n\r\n'.encode())
 return meta
