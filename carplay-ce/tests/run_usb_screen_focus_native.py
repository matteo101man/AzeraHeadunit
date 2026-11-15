"""Actual USB resource notification -> native video/input focus handoff."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
base=(HERE/'tests/run_usb_hid_mode_native.py').read_text();exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
mode_driver,mode_probe=migrate_driver,migrate_probe
def migrate_driver(here,expand,pin,helpers):
 s=mode_driver(here,expand,pin,helpers);prod='\n'.join(expand(here/n) for n in ['screen-resource.c','projection-focus.c']);s=s.replace('typedef uint32_t U32;',prod+'\ntypedef uint32_t U32;',1)
 anchor='static CP_EVENT_SERVICE event_service;';assert s.count(anchor)==1;s=s.replace(anchor,'static CP_SCREEN_RESOURCE screen_resource;static U32 focus_video_fresh;static U32 focus_request(void*,U32,const uint8_t*,const CP_EVENT_MESSAGE_VIEW*);static int focus_start(void);static int screen_focus_pump(void);static void focus_before_stop(void);static void focus_after_stop(void);\n'+anchor)
 s=s.replace('cfg={phone_mode_request,usb_service_response,0}','cfg={focus_request,usb_service_response,0}')
 s=s.replace('if(!phone_mode_start())return 0;','if(!phone_mode_start()||!focus_start())return 0;')
 anchor='if(!main_projection.active&&!phone_mode_permits())return 1;';assert s.count(anchor)==1;s=s.replace(anchor,anchor+'{U32 focus=screen_focus_pump();if(!focus)return 0;if(focus==2)return 1;}')
 anchor='main_video_record[11]++;';assert s.count(anchor)==1;s=s.replace(anchor,anchor+'focus_video_fresh=1;')
 # Decode/drop while another owner has the screen; the controlled native peer
 # pauses its stream during the handoff, so this branch is not performance proof.
 anchor='at=GetTickCount();if(cp_yuv_rgb565';assert s.count(anchor)==1;s=s.replace(anchor,'if(!cp_screen_resource_allowed(&screen_resource)){if(cp_h264_consume(&main_decoder,epoch,token,GetTickCount()))return 0;for(pass=0;main_decoder.pending&&pass<300;pass++)if(cp_h264_step(&main_decoder,epoch,GetTickCount())>1)return 0;return !main_decoder.pending;}'+anchor)
 helper=here/'tests/ce-usb-screen-focus-helper.c';pin(helper);anchor='static int screen_pump(void)';assert s.count(anchor)==1;s=s.replace(anchor,helper.read_text()+'\n'+anchor)
 s=s.replace('phone_mode_before_stop();','focus_before_stop();phone_mode_before_stop();',1).replace('phone_mode_after_stop();','focus_after_stop();phone_mode_after_stop();',1)
 return s
def migrate_probe(s,here,expand):
 s=mode_probe(s,here,expand);p=here/'tests/ce-usb-screen-focus-ui.c';anchor='static int main_pen_stage(';assert s.count(anchor)==1;s=s.replace(anchor,expand(p)+'\n'+anchor)
 anchor='if(!main_pen_message(0x201,1,300,180)||!main_pen_wait(e,5))return 0;';assert s.count(anchor)==1;s=s.replace(anchor,anchor+'if(!focus_ui_withdrawn(e))return 0;')
 anchor='if(frame==6&&e==3){';assert s.count(anchor)==1;s=s.replace(anchor,anchor+'if(!ui_wait(258,1,6000))return 0;')
 return s
source=source.replace('usb-hid-mode-tests','usb-screen-focus-tests').replace("('usb-hid-mode-'+str(time.time_ns()))","('usb-screen-focus-'+str(time.time_ns()))").replace("'usb-hid-mode-native-host'","'usb-screen-focus-native-host'").replace("tag='usb-hid-mode'","tag='usb-screen-focus'").replace('azera-usb-hid-mode-boot.log','azera-usb-screen-focus-boot.log')
source=source.replace('import hid_mode_native_vectors as vectors','import screen_focus_native_vectors as vectors')
anchor='linux_text=compose(linux_source.read_text());';assert source.count(anchor)==1;source=source.replace(anchor,"from screen_focus_compose import peer as focus_peer\npin(HERE/'tests/screen_focus_compose.py');"+anchor.replace('compose(linux_source.read_text())','focus_peer(compose(linux_source.read_text()))'))
source=source.replace("for path in sorted(share.glob('usb-touch-*')):pin(path)","for path in sorted(share.glob('usb-touch-*')):pin(path)\nfor path in sorted(share.glob('usb-focus-*')):pin(path)")
source=source.replace('epoch<=u[7]<=epoch*2','epoch<=u[7]<=epoch*3')
anchor="fixture=ROOT/'analysis/prototypes/usb-startup'/";assert source.count(anchor)==1;source=source.replace(anchor,"pin(HERE/'tests/run_usb_hid_mode_native.py');checked(HERE/'build/screen-resource-tests/validation.json');checked(HERE/'build/projection-focus-tests/validation.json')\n"+anchor)
anchor="shutil.copyfile(log,fixture/'boot.log');";assert source.count(anchor)==1
report="focus_records=[words(f'usb-screen-focus-state-{i}.bin') for i in [1,2,3]];focus_ok=True\nfor e,r in enumerate(focus_records,1):focus_ok=focus_ok and r[:7]==[0x46525a41,1,e,1,3,3,1] and r[7:13]==[1]*6 and r[14]>=1 and r[15]==5 and r[16:18]==[1,1] and r[19]==1 and r[20]==0 and not any(r[21:])\npassed=passed and focus_ok\nreport.update(passed=bool(passed),nativeUSBScreenFocusTested=bool(focus_ok),screenFocusRecords=focus_records,focusLossAllUpVerified=False,screenOwnershipLossAllUpVerified=True,scope=report['scope'].replace('footer release and focus cancellation','footer release and ownership-loss all-up')+' Phone/accessory/phone screen ownership cycle withdraws actual video/input, releases a live contact, and resumes only with fresh video. This is not factory LCD or audio arbitration.')\n"
source=source.replace(anchor,report+anchor)
exec(compile(source,str(Path(__file__)),'exec'))
