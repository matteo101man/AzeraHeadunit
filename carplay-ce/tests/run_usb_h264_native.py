"""Actual CE USB native decode/display, reconnect and held-picture unplug."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
base=(HERE/'tests/run_usb_event_service_native.py').read_text()
exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
event_driver=migrate_driver
def migrate_driver(here,expand,pin,helpers):
 from usb_h264_compose import driver
 pin(here/'tests/usb_h264_compose.py')
 return driver(event_driver(here,expand,pin,helpers),here,expand,pin)
source=source.replace('usb-event-service-native-tests','usb-h264-native-tests').replace("('usb-event-service-'+str(time.time_ns()))","('usb-h264-'+str(time.time_ns()))").replace("'usb-event-service-native-host'","'usb-h264-native-host'").replace("tag='usb-event-service'","tag='usb-h264'").replace('azera-usb-event-service-boot.log','azera-usb-h264-boot.log')
anchor="fixture=ROOT/'analysis/prototypes/usb-startup'/";assert source.count(anchor)==1
source=source.replace(anchor,"pin(HERE/'tests/run_usb_event_service_native.py');pin(HERE/'tests/usb_h264_report.py');h264_arm=checked(HERE/'build/h264-tests/validation.json');assert h264_arm['groups']==6;h264_build=checked(HERE/'build/h264/build.json');h264_archive=Path(h264_build['archive']);assert sha(h264_archive)==h264_build['archiveSHA256'];pin(h264_archive)\n"+anchor)
anchor='repr(str(crypto_archive))+",\'-target\'"';assert source.count(anchor)==1
source=source.replace(anchor,'repr(str(crypto_archive))+","+repr(str(h264_archive))+",\'-target\'"')
anchor="shutil.copyfile(log,fixture/'boot.log');";assert source.count(anchor)==1
source=source.replace(anchor,(HERE/'tests/usb_h264_report.py').read_text()+'\n'+anchor)
exec(compile(source,str(Path(__file__)),'exec'))
