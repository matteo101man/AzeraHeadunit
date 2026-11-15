"""Full native USB/UI touch-video run with explicit /info display/HID policy."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
base=(HERE/'tests/run_usb_main_touch_native.py').read_text();exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
touch_driver=migrate_driver

def migrate_driver(here,expand,pin,helpers):
 s=touch_driver(here,expand,pin,helpers)
 production='\n'.join(expand(here/n) for n in ['projection-info.c','projection-channel.c'])
 s=s.replace('typedef uint32_t U32;',production+'\nstatic const CP_PROJECTION_INFO advertised_projection={3,15,800,480,154,86,15,"b7e6c5a0-1111-4000-8000-000000000001"};\ntypedef uint32_t U32;',1)
 anchor='if(!screen_record[3])return CP_CSM_INVALID;}'
 assert s.count(anchor)==1;s=s.replace(anchor,anchor+'if(cp_channel_projection_bind(&rtsp.protocol,&advertised_projection))return CP_CSM_INVALID;')
 return s

source=source.replace('usb-main-touch-tests','usb-projection-tests').replace("('usb-main-touch-'+str(time.time_ns()))","('usb-projection-'+str(time.time_ns()))").replace("'usb-main-touch-native-host'","'usb-projection-native-host'").replace("tag='usb-main-touch'","tag='usb-projection'").replace('azera-usb-main-touch-boot.log','azera-usb-projection-boot.log')
source=source.replace('import usb_main_touch_vectors as vectors','import projection_native_vectors as vectors').replace("vector_meta['infoBodyBytes']==281","vector_meta['infoBodyBytes']==888")
anchor='linux_text=compose(linux_source.read_text());';assert source.count(anchor)==1
replacement="assert info==dict(sourceVersion='0.1-lab',features=0,statusFlags=4,model='AzeraCE',manufacturer='Community',deviceID='AZERA-LAB-ONLY',name='Azera Headunit',bluetoothIDs=[],nightMode=False,rightHandDrive=False,displays=[],hidDevices=[]);"
source=source.replace(anchor,anchor+"linux_text=linux_text.replace("+repr(replacement)+",\"assert info==plistlib.loads((share/'info-expected-body.bin').read_bytes());assert len(info['displays'])==len(info['hidDevices'])==1 and info['displays'][0]['uuid']==info['hidDevices'][0]['displayUUID'];\");")
anchor="fixture=ROOT/'analysis/prototypes/usb-startup'/";assert source.count(anchor)==1
source=source.replace(anchor,"pin(HERE/'tests/run_usb_main_touch_native.py');checked(HERE/'build/projection-info-tests/validation.json');checked(HERE/'build/projection-channel-tests/validation.json')\n"+anchor)
anchor="shutil.copyfile(log,fixture/'boot.log');";assert source.count(anchor)==1
source=source.replace(anchor,"report.update(nativeUSBProjectionInfoTested=bool(passed),explicitLabDisplayAndHIDAdvertised=True,productionHIDAdvertised=False,physicalDimensionsAreSynthetic=True,profileMaxFPS=15,scope=report['scope']+' Explicit synthetic /info display/HID profile is bound before control input; no shipping advertisement or physical dimensions/performance claim.')\n"+anchor)
exec(compile(source,str(Path(__file__)),'exec'))
