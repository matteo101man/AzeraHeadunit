"""No video or phone ownership until the installed UI asks for the screen."""
def peer(text):
 a='   touch_errors=[]';assert text.count(a)==1;text=text.replace(a,a+';activation_done=threading.Event()',1)
 a='    try:\n     for ordinal in range';assert text.count(a)==1
 text=text.replace(a,"""    try:
     assert event_plain()==(share/f'usb-admission-command-{epoch}.expected').read_bytes()
     p=(share/f'usb-admission-reply-{epoch}.bin').read_bytes()+(share/'usb-focus-activate.request').read_bytes();wire=event_record(p,4);atomic(f'usb-admission-incoming-{epoch}.wire',wire);event.sendall(wire)
     assert event_plain()==(share/'usb-focus-activate.reply').read_bytes();activation_done.set()
     for ordinal in range""",1)
 text=text.replace('nonce=ordinal+3+', 'nonce=ordinal+4+').replace('seq=(epoch-1)*10+2+ordinal','seq=(epoch-1)*11+3+ordinal').replace('event_record(p,10)','event_record(p,11)').replace('event_record(p,11);atomic(f\'usb-screen-transfer-incoming-unborrow', 'event_record(p,12);atomic(f\'usb-screen-transfer-incoming-unborrow')
 text=text.replace("[:21],13)","[:21],14)")
 a='   media=socket.socket';assert text.count(a)==1;text=text.replace(a,"   assert activation_done.wait(30), 'UI failed to activate the native-owned screen before video'\n"+a,1)
 return text
