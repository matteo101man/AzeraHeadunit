"""Coordinate actual resource release/restore with the independent phone/UI."""
def peer(text):
 anchor='      plain=event_plain();assert plain=='
 assert text.count(anchor)==1;text=text.replace(anchor,"      if ordinal==6:assert event_plain()==(share/'usb-focus-loss.reply').read_bytes()\n"+anchor)
 old="ack=(share/f'usb-touch-reply-{epoch}-{ordinal}.bin').read_bytes();wire=event_record(ack,ordinal+3);"
 new="""ack=(share/f'usb-touch-reply-{epoch}-{ordinal}.bin').read_bytes()
      if ordinal==5:ack+=(share/'usb-focus-loss.request').read_bytes()
      if ordinal==6:
       deadline=time.monotonic()+20
       while not (share/f'usb-focus-withdrawn-{epoch}.bin').exists():
        if endpoint_stop.wait(.01):return
        assert time.monotonic()<deadline
       ack+=(share/'usb-focus-restore.request').read_bytes()
      wire=event_record(ack,ordinal+3);"""
 assert text.count(old)==1;text=text.replace(old,new)
 anchor="    except Exception as exc:touch_errors.append"
 assert text.count(anchor)==1;text=text.replace(anchor,"      if ordinal==6:\n       assert event_plain()==(share/'usb-focus-restore.reply').read_bytes();atomic(f'usb-focus-restored-{epoch}.bin',b'restored')\n"+anchor)
 anchor='    for number,part in enumerate(parts):\n     pos=0'
 assert text.count(anchor)==1;text=text.replace(anchor,"""    for number,part in enumerate(parts):
     if number==5:
      deadline=time.monotonic()+30
      while not (share/f'usb-focus-restored-{epoch}.bin').exists():
       if endpoint_stop.wait(.01):return
       assert time.monotonic()<deadline
     pos=0""")
 return text
