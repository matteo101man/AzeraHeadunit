"""Independent navigation wire order: all-up, borrow, return, new contact."""
from screen_transfer_native_vectors import create as original,value
from event_service_vectors import command
from usb_main_touch_vectors import report
def create(share,rtsp_oracle,plist_oracle):
 meta=original(share,rtsp_oracle,plist_oracle)
 for e in [1,2,3]:
  base=(e-1)*10;seq=base+8
  (share/f'usb-touch-command-{e}-6.expected').write_bytes(command(plist_oracle,seq,dict(type='hidSendReport',uuid='2a2a2a2a',hidReport=report(300,180,0))))
  (share/f'usb-touch-reply-{e}-6.bin').write_bytes(f'RTSP/1.0 200 OK\r\nCSeq: {seq}\r\nContent-Length: 0\r\n\r\n'.encode())
  seq=base+9;(share/f'usb-screen-transfer-borrow-{e}.expected').write_bytes(command(plist_oracle,seq,value(True)))
  (share/f'usb-screen-transfer-borrow-{e}.reply').write_bytes(f'RTSP/1.0 200 OK\r\nCSeq: {seq}\r\nContent-Length: 0\r\n\r\n'.encode())
 return meta
