"""Original-ROM bidirectional event service with timing and video together."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
base=(HERE/'tests/run_session_setup_native.py').read_text()
exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
source=source.replace('build/session-setup-native-tests','build/event-service-native-tests').replace("('session-setup-'+str(time.time_ns()))","('event-service-'+str(time.time_ns()))").replace("'session-setup-native-host'","'event-service-native-host'").replace("tag='session-setup'","tag='event-service'")
anchor="(fixture/'collector.c').write_text(expand(HERE/'tests/ce-session-setup-native.c').replace('/* @NETWORK_HELPERS@ */',helpers),encoding='utf-8')";assert source.count(anchor)==1
replacement="""from event_service_native_compose import native as compose_native
service_arm=checked(HERE/'build/event-service-tests/validation.json');assert service_arm['groups']==13
pin(HERE/'tests/run_session_setup_native.py');pin(HERE/'tests/run_screen_setup_native.py');pin(HERE/'tests/event_service_native_compose.py');pin(HERE/'tests/ce-event-service-helper.c');pin(HERE/'tests/event_service_vectors.py');pin(HERE/'tests/event_service_native_report.py')
from event_service_vectors import command
for i,value in enumerate([dict(type='hidSendReport',uuid='2a2a2a2a',hidReport=bytes(range(1,9))),dict(type='setNightMode',params=dict(nightMode=False)),dict(type='setNightMode',params=dict(nightMode=True))],1):(share/f'service-command-{i}.expected').write_bytes(command(plist_oracle,i,value))
for i in [1,2]:
 q=request('POST','/command',100+i,plistlib.dumps(dict(type='labEvent',value=i),fmt=plistlib.FMT_BINARY));(share/f'service-phone-request-{i}.bin').write_bytes(q);r=subprocess.run([str(oracle)],input=(q.hex()+' 200 -'+chr(10)).encode(),capture_output=True);assert not r.returncode;(share/f'service-phone-ack-{i}.expected').write_bytes(bytes.fromhex(r.stdout.decode().split()[-1]))
(share/'service-phone-response-1.bin').write_bytes(b'RTSP/1.0 200 OK'+bytes.fromhex('0d0a')+b'CSeq: 1'+bytes.fromhex('0d0a')+b'Content-Length: 0'+bytes.fromhex('0d0a0d0a'))
(share/'service-phone-response-2.bin').write_bytes(b'HTTP/1.1 404 Not Found'+bytes.fromhex('0d0a')+b'CSeq: 2'+bytes.fromhex('0d0a')+b'Content-Length: 0'+bytes.fromhex('0d0a0d0a'))
(share/'service-unsolicited.bin').write_bytes(b'HTTP/1.1 200 OK'+bytes.fromhex('0d0a')+b'CSeq: 999'+bytes.fromhex('0d0a')+b'Content-Length: 0'+bytes.fromhex('0d0a0d0a'))
(share/'service-partial-request.bin').write_bytes(request('POST','/command',103,plistlib.dumps(dict(type='labEvent',value=3),fmt=plistlib.FMT_BINARY)))
production=expand(HERE/'event-message.c')+'\\n'+expand(HERE/'event-service.c');helper=(HERE/'tests/ce-event-service-helper.c').read_text()
(fixture/'collector.c').write_text(compose_native(expand(HERE/'tests/ce-session-setup-native.c'),production,helper).replace('/* @NETWORK_HELPERS@ */',helpers),encoding='utf-8')"""
source=source.replace(anchor,replacement)
source=source.replace('from session_native_peer import compose','from event_service_native_compose import peer as compose')
source=source.replace("log=TOOLS/'azera-session-setup-boot.log'","log=TOOLS/'azera-event-service-boot.log'")
anchor="shutil.copyfile(log,fixture/'boot.log');";assert source.count(anchor)==1
source=source.replace(anchor,(HERE/'tests/event_service_native_report.py').read_text()+'\n'+anchor)
exec(compile(source,str(Path(__file__)),'exec'))
