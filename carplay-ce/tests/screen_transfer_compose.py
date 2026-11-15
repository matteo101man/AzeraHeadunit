"""Phone waits for actual headunit requests before notifying ownership changes."""
def peer(text):
 start=text.index('   touch_errors=[]');end=text.index('   media=socket.socket',start)
 text=text[:start]+'''   touch_errors=[]
   def touch_phone():
    try:
     for ordinal in range(1,8 if epoch==3 else 7):
      if ordinal==6:
       assert event_plain()==(share/f'usb-screen-transfer-borrow-{epoch}.expected').read_bytes()
       p=(share/f'usb-screen-transfer-borrow-{epoch}.reply').read_bytes()+(share/'usb-focus-loss.request').read_bytes();wire=event_record(p,9);atomic(f'usb-screen-transfer-incoming-borrow-{epoch}.wire',wire);event.sendall(wire)
       assert event_plain()==(share/'usb-focus-loss.reply').read_bytes()
      plain=event_plain();assert plain==(share/f'usb-touch-command-{epoch}-{ordinal}.expected').read_bytes()
      if ordinal==6:
       deadline=time.monotonic()+20
       while not (share/f'usb-focus-withdrawn-{epoch}.bin').exists():
        if endpoint_stop.wait(.01):return
        assert time.monotonic()<deadline
      nonce=ordinal+3+(1 if ordinal==6 else 2 if ordinal==7 else 0)
      ack=(share/f'usb-touch-reply-{epoch}-{ordinal}.bin').read_bytes();wire=event_record(ack,nonce);atomic(f'usb-touch-phone-reply-{epoch}-{ordinal}.wire',wire);event.sendall(wire)
      seq=(epoch-1)*10+2+ordinal+(1 if ordinal==6 else 2 if ordinal==7 else 0);atomic(f'usb-touch-phone-ack-{epoch}-{ordinal}.bin',struct.pack('<I',seq))
      if ordinal==6:
       assert event_plain()==(share/f'usb-screen-transfer-unborrow-{epoch}.expected').read_bytes()
       p=(share/f'usb-screen-transfer-unborrow-{epoch}.reply').read_bytes()+(share/'usb-focus-restore.request').read_bytes();wire=event_record(p,11);atomic(f'usb-screen-transfer-incoming-unborrow-{epoch}.wire',wire);event.sendall(wire)
       assert event_plain()==(share/'usb-focus-restore.reply').read_bytes();atomic(f'usb-focus-restored-{epoch}.bin',b'restored')
    except Exception as exc:touch_errors.append(repr(exc));atomic(f'usb-touch-error-{epoch}.txt',repr(exc).encode())
   touch_thread=threading.Thread(target=touch_phone);touch_thread.start()
''' +text[end:]
 return text.replace("held=event_record((share/'usb-event-request-3.bin').read_bytes()[:21],11);","held=event_record((share/'usb-event-request-3.bin').read_bytes()[:21],13);")
