"""Production event service inside the resident CE USB reconnect/unplug test."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
base=(HERE/'tests/run_usb_session_native.py').read_text()
exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
session_driver=migrate_driver
def migrate_driver(here,expand,pin,helpers):
 from usb_event_service_compose import driver
 pin(here/'tests/usb_event_service_compose.py')
 return driver(session_driver(here,expand,pin,helpers),here,expand,pin)
source=source.replace('usb-session-native-tests','usb-event-service-native-tests').replace("('usb-session-'+str(time.time_ns()))","('usb-event-service-'+str(time.time_ns()))").replace("'usb-session-native-host'","'usb-event-service-native-host'").replace("tag='usb-session'","tag='usb-event-service'").replace('azera-usb-session-boot.log','azera-usb-event-service-boot.log')
source=source.replace('import usb_session_vectors as vectors','import usb_event_service_vectors as vectors').replace('from build_usb_session_peer import compose','from usb_event_service_compose import peer as compose')
anchor="pin(Path(vectors.__file__));";assert source.count(anchor)==1
source=source.replace(anchor,"pin(HERE/'tests/run_usb_session_native.py');pin(HERE/'tests/usb_event_service_report.py');pin(HERE/'tests/usb_event_service_compose.py');pin(HERE/'tests/event_service_vectors.py');pin(HERE/'tests/usb_session_vectors.py');service_arm=checked(HERE/'build/event-service-tests/validation.json');assert service_arm['groups']==13\n"+anchor)
anchor="pin(share/'initial-reply.expected');";assert source.count(anchor)==1
source=source.replace(anchor,"for path in sorted(share.glob('usb-service-*')):pin(path)\n"+anchor)
old=(HERE/'tests/usb_session_report.py').read_text();assert source.count(old)==1;source=source.replace(old,(HERE/'tests/usb_event_service_report.py').read_text())
exec(compile(source,str(Path(__file__)),'exec'))
