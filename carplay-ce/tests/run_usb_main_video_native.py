"""Resident USB/timing/events plus native decoder and actual GMarket video page."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
base=(HERE/'tests/run_usb_event_service_native.py').read_text()
exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
event_driver,event_probe=migrate_driver,migrate_probe
def migrate_driver(here,expand,pin,helpers):
 from usb_main_video_compose import driver
 pin(here/'tests/usb_main_video_compose.py');return driver(event_driver(here,expand,pin,helpers),here,expand,pin)
def migrate_probe(s,here,expand):
 from usb_main_video_compose import probe
 return probe(event_probe(s,here,expand),here,expand)
source=source.replace('usb-event-service-native-tests','usb-main-video-tests').replace("('usb-event-service-'+str(time.time_ns()))","('usb-main-video-'+str(time.time_ns()))").replace("'usb-event-service-native-host'","'usb-main-video-native-host'").replace("tag='usb-event-service'","tag='usb-main-video'").replace('azera-usb-event-service-boot.log','azera-usb-main-video-boot.log')
anchor="fixture=ROOT/'analysis/prototypes/usb-startup'/";assert source.count(anchor)==1
source=source.replace(anchor,"pin(HERE/'tests/run_usb_event_service_native.py');pin(HERE/'tests/usb_main_video_report.py');writer_arm=checked(HERE/'build/frame-writer-tests/validation.json');assert writer_arm['groups']==6;h264_arm=checked(HERE/'build/h264-tests/validation.json');assert h264_arm['groups']==6;h264_build=checked(HERE/'build/h264/build.json');h264_archive=Path(h264_build['archive']);assert sha(h264_archive)==h264_build['archiveSHA256'];pin(h264_archive)\n"+anchor)
anchor='repr(str(crypto_archive))+",\'-target\'"';assert source.count(anchor)==1;source=source.replace(anchor,'repr(str(crypto_archive))+","+repr(str(h264_archive))+",\'-target\'"')
anchor='from usb_event_service_compose import peer as compose';assert source.count(anchor)==1
source=source.replace(anchor,'from usb_main_video_compose import pace_peer\nfrom usb_event_service_compose import peer as event_peer\ndef compose(text):return pace_peer(event_peer(text))')
anchor="shutil.copyfile(log,fixture/'boot.log');";assert source.count(anchor)==1;source=source.replace(anchor,(HERE/'tests/usb_main_video_report.py').read_text()+'\n'+anchor)
exec(compile(source,str(Path(__file__)),'exec'))
