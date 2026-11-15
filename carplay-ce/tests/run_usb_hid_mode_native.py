"""Native advertised USB display/touch with phone default-mode arming required."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
base=(HERE/'tests/run_usb_projection_native.py').read_text();exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
projection_driver=migrate_driver
def migrate_driver(here,expand,pin,helpers):
 s=projection_driver(here,expand,pin,helpers)
 s=s.replace('typedef uint32_t U32;',expand(here/'hid-input-mode.c')+'\ntypedef uint32_t U32;',1)
 prototype='static U32 phone_mode_request(void*,U32,const uint8_t*,const CP_EVENT_MESSAGE_VIEW*);static int phone_mode_start(void);static int phone_mode_permits(void);static void phone_mode_before_stop(void);static void phone_mode_after_stop(void);\n'
 anchor='static CP_EVENT_SERVICE event_service;';assert s.count(anchor)==1;s=s.replace(anchor,prototype+anchor)
 s=s.replace('CP_EVENT_SERVICE_CONFIG cfg={usb_service_request,usb_service_response,0}','CP_EVENT_SERVICE_CONFIG cfg={phone_mode_request,usb_service_response,0}')
 anchor='if(cp_event_service_begin(&event_service,&session.event,&cfg))return 0;';assert s.count(anchor)==1;s=s.replace(anchor,anchor+'if(!phone_mode_start())return 0;')
 anchor='static int main_touch_pump(void){';assert s.count(anchor)==1;s=s.replace(anchor,anchor+'if(!main_projection.active&&!phone_mode_permits())return 1;')
 helper=here/'tests/ce-usb-hid-mode-helper.c';pin(helper);anchor='static int screen_pump(void)';assert s.count(anchor)==1;s=s.replace(anchor,helper.read_text()+'\n'+anchor)
 s=s.replace('static void usb_service_before_stop(void){','static void usb_service_before_stop(void){phone_mode_before_stop();',1)
 s=s.replace('static void usb_service_after_stop(void){','static void usb_service_after_stop(void){phone_mode_after_stop();',1)
 return s
source=source.replace('usb-projection-tests','usb-hid-mode-tests').replace("('usb-projection-'+str(time.time_ns()))","('usb-hid-mode-'+str(time.time_ns()))").replace("'usb-projection-native-host'","'usb-hid-mode-native-host'").replace("tag='usb-projection'","tag='usb-hid-mode'").replace('azera-usb-projection-boot.log','azera-usb-hid-mode-boot.log')
source=source.replace('import projection_native_vectors as vectors','import hid_mode_native_vectors as vectors')
anchor="fixture=ROOT/'analysis/prototypes/usb-startup'/";assert source.count(anchor)==1;source=source.replace(anchor,"pin(HERE/'tests/run_usb_projection_native.py');mode_arm=checked(HERE/'build/hid-input-mode-tests/validation.json');assert mode_arm['groups']==7\n"+anchor)
anchor="shutil.copyfile(log,fixture/'boot.log');";assert source.count(anchor)==1
report="mode_records=[words(f'usb-hid-mode-state-{i}.bin') for i in [1,2,3]];mode_ok=True\nfor epoch,r in enumerate(mode_records,1):\n live=int(epoch==3);mode_ok=mode_ok and r[:8]==[0x49485a41,1,epoch,1,live,live,live,epoch*live] and (r[8]>0 if live else r[8]==0) and r[9:12]==[1,1,1] and r[12]>0 and r[13]>0 and r[14:16]==[1,live] and not any(r[16:])\npassed=passed and mode_ok\nreport.update(passed=bool(passed),nativeUSBHIDModeTested=bool(mode_ok),phoneModeRecords=mode_records,supportedHIDInputMode=0,scope=report['scope']+' Actual phone hidSetInputMode default command is parsed before any input publication; mode state is erased before backend retirement.')\n"
source=source.replace(anchor,report+anchor)
exec(compile(source,str(Path(__file__)),'exec'))
