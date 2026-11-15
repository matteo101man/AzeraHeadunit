"""Withdraw paired audio ownership, then unplug with a final native queue."""
def peer(s):
 def change(a,b):
  nonlocal s
  assert s.count(a)==1,(a,s.count(a));s=s.replace(a,b)
 change('   def audio_send():','   def audio_send(wait=True):')
 change('audio_count*352','audio_count*704')
 change('    deadline=time.monotonic()+20\n    while not (share/f\'usb-audio-written-',"    if not wait:return\n    deadline=time.monotonic()+20\n    while not (share/f'usb-audio-written-")
 change("    if epoch!=3:\n     media.shutdown", """    if epoch!=3:
     for _ in range(4):audio_send(False)
     deadline=time.monotonic()+20
     while not (share/f'usb-audio-written-{epoch}-14.bin').exists():
      if endpoint_stop.wait(.001):return
      assert time.monotonic()<deadline
     loss=event_record((share/f'usb-audio-loss-{epoch}.request').read_bytes(),13);atomic(f'usb-audio-loss-incoming-{epoch}.wire',loss);event.sendall(loss)
     assert event_plain()==(share/f'usb-audio-loss-{epoch}.reply').read_bytes()
     while not (share/f'usb-audio-loss-retired-{epoch}.bin').exists():
      if endpoint_stop.wait(.001):return
      assert time.monotonic()<deadline
     media.shutdown""")
 anchor="endpoint_counts['heldEvents']+=1;endpoint_counts['heldFrames']+=1;atomic('usb-screen-unplug-ready-3.bin',b'held');atomic('projection-client-done-3.bin',struct.pack('<3I',0x53435a41,1,3))"
 change(anchor,anchor+"\n     for _ in range(4):audio_send(False)\n     deadline=time.monotonic()+60")
 return s
