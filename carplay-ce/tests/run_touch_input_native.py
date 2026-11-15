"""Actual CE window messages -> touch input -> paired encrypted TCP commands."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
base=(HERE/'tests/run_event_service_native.py').read_text()
exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
source=source.replace('build/event-service-native-tests','build/touch-input-native-tests').replace("('event-service-'+str(time.time_ns()))","('touch-input-'+str(time.time_ns()))").replace("'event-service-native-host'","'touch-input-native-host'").replace("tag='event-service'","tag='touch-input'").replace('azera-event-service-boot.log','azera-touch-input-boot.log')
source=source.replace('from event_service_native_compose import native as compose_native','from touch_native_compose import native as compose_native')
anchor="from event_service_vectors import command";assert source.count(anchor)==1
source=source.replace(anchor,"pin(HERE/'tests/run_event_service_native.py');pin(HERE/'tests/touch_native_compose.py');touch_arm=checked(HERE/'build/touch-input-tests/validation.json');assert touch_arm['groups']==8\n"+anchor)
old="[dict(type='hidSendReport',uuid='2a2a2a2a',hidReport=bytes(range(1,9))),dict(type='setNightMode',params=dict(nightMode=False)),dict(type='setNightMode',params=dict(nightMode=True))]";assert source.count(old)==1
source=source.replace(old,"[dict(type='hidSendReport',uuid='2a2a2a2a',hidReport=bytes([0,down])+struct.pack('<HH',x,y)+bytes([1,0,0,0,0,0])) for x,y,down in [(0,0,1),(800,480,0),(401,241,0)]]")
old="production=expand(HERE/'event-message.c')+'\\n'+expand(HERE/'event-service.c');helper=(HERE/'tests/ce-event-service-helper.c').read_text()";assert source.count(old)==1
source=source.replace(old,"production='\\n'.join(expand(HERE/n) for n in ['event-message.c','event-service.c','hid-touch.c','touch-input.c']);pin(HERE/'tests/ce-touch-window-helper.c');helper=(HERE/'tests/ce-touch-window-helper.c').read_text()+'\\n'+(HERE/'tests/ce-event-service-helper.c').read_text()")
anchor="shutil.copyfile(log,fixture/'boot.log');";assert source.count(anchor)==1
source=source.replace(anchor,"touch_values=list(struct.unpack('<16I',(share/'touch-window-info.bin').read_bytes()));touch_ok=touch_values[:3]==[0x54575a41,1,1] and touch_values[3]>=4 and touch_values[4:13]==[3,3,3,0,0,344,1,1,1] and not any(touch_values[13:]);passed=passed and touch_ok;report.update(passed=bool(passed),touchResults=touch_values,nativeCEWindowMessagesTested=bool(touch_ok),nativeUIInputRouted=False,scope=report['scope'].replace('typed HID/night-mode commands','three touch HID commands')+' Actual CE hidden test HWND/SendMessage pen down, pen up and focus loss route through the production touch adapter into three HID reports. Factory/app projection WndProc and capability advertisement remain unwired.')\n"+anchor)
exec(compile(source,str(Path(__file__)),'exec'))
