"""Actual main window -> named input owner -> paired USB event HID reports."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
base=(HERE/'tests/run_usb_main_video_native.py').read_text();exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
video_driver,video_probe=migrate_driver,migrate_probe
def migrate_driver(here,expand,pin,helpers):
 from usb_main_touch_compose import driver
 pin(here/'tests/usb_main_touch_compose.py');return driver(video_driver(here,expand,pin,helpers),here,expand,pin)
def migrate_probe(s,here,expand):
 from usb_main_touch_compose import probe
 return probe(video_probe(s,here,expand),here,expand)
source=source.replace('usb-main-video-tests','usb-main-touch-tests').replace("('usb-main-video-'+str(time.time_ns()))","('usb-main-touch-'+str(time.time_ns()))").replace("'usb-main-video-native-host'","'usb-main-touch-native-host'").replace("tag='usb-main-video'","tag='usb-main-touch'").replace('azera-usb-main-video-boot.log','azera-usb-main-touch-boot.log')
source=source.replace('import usb_event_service_vectors as vectors','import usb_main_touch_vectors as vectors')
anchor="fixture=ROOT/'analysis/prototypes/usb-startup'/";assert source.count(anchor)==1
source=source.replace(anchor,"pin(HERE/'tests/run_usb_main_video_native.py');pin(HERE/'tests/usb_main_touch_report.py');touch_arm=checked(HERE/'build/touch-input-tests/validation.json');assert touch_arm['groups']==8;input_arm=checked(HERE/'build/projection-input-tests/validation.json');assert input_arm['groups']==10;bound_arm=checked(HERE/'build/projection-bound-tests/validation.json');assert bound_arm['groups']==4\n"+anchor)
source=source.replace('def compose(text):return pace_peer(event_peer(text))','from usb_main_touch_compose import peer as touch_peer\ndef compose(text):return touch_peer(pace_peer(event_peer(text)))')
anchor="for path in sorted(share.glob('usb-service-*')):pin(path)";assert source.count(anchor)==1;source=source.replace(anchor,anchor+"\nfor path in sorted(share.glob('usb-touch-*')):pin(path)")
old=(HERE/'tests/usb_event_service_report.py').read_text();assert source.count(old)==1
new=old.replace('r[10]==4+live','r[10]==10+2*live').replace('[5*live,live]','[12*live,live]').replace('[21*live,live,2+live,2+live,2,2,1]','[21*live,live,8+2*live,8+2*live,2,2,1]').replace('[epoch*2,epoch*2-1,404,200,1,1,259432,70792]','[(epoch-1)*8+2,(epoch-1)*8+1,404,200,1,1,259432,70792]').replace('[live,live,21*live,0,epoch*2+live]','[live,live,21*live,0,epoch*8+2*live]')
source=source.replace(old,new)
anchor="shutil.copyfile(log,fixture/'boot.log');";assert source.count(anchor)==1;source=source.replace(anchor,(HERE/'tests/usb_main_touch_report.py').read_text()+'\n'+anchor)
source=source.replace('build/mfi-tests/reference-build.json','build/mfi-long-tests/reference-build.json').replace("build/mfi-tests/mfi-reference.exe","build/mfi-long-tests/mfi-reference.exe")
exec(compile(source,str(Path(__file__)),'exec'))
