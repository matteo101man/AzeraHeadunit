"""Actual main window pen/capture/focus routing through the bounded input worker."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
source=(HERE/'tests/run_frame_app_native.py').read_text()
source=source.replace("build/frame-app-tests","build/touch-app-tests").replace("('frame-app-'+str(time.time_ns()))","('touch-app-'+str(time.time_ns()))").replace("'frame-app-native-host'","'touch-app-native-host'").replace("tag='frame-app'","tag='touch-app'").replace('azera-frame-app-boot.log','azera-touch-app-boot.log')
def touch_ui(text):
 text=text.replace('static U32 ui_get(U32 field)','static void touch_ui_beat(void);\nstatic U32 ui_get(U32 field)',1)
 text=text.replace('static void ui_beat(void){','static void ui_beat(void){touch_ui_beat();',1)
 text=text.replace('static int ui_control_begin(void)',expand(HERE/'tests/ce-touch-app-helper.c')+'\nstatic int ui_control_begin(void)',1)
 text=text.replace('ui_info[2]=1;return 1;','ui_info[2]=1;return touch_input_begin();',1)
 text=text.replace('ui_info[5]++;','if(!touch_ui_cases(frame))return 0;ui_info[5]++;',1)
 return text
anchor="expand(HERE/'tests/ce-frame-app-ui.c')";assert source.count(anchor)==1;source=source.replace(anchor,'touch_ui('+anchor+')')
anchor="(fixture/'collector.c').write_text(text,encoding='utf-8')";assert source.count(anchor)==1
source=source.replace(anchor,"text=text.replace('if(shared)record[16]=','touch_input_finish();if(shared)record[16]=');text=text.replace('if(!ui_begin())goto finish;','touch_ui_thread=child[1];if(!ui_begin())goto finish;')\npin(HERE/'tests/run_frame_app_native.py');bound=HERE/'build/projection-bound-tests/validation.json';bj=json.loads(bound.read_text());assert bj['passed'] and bj['groups']==4;pin(bound)\nfor n,h in bj['sourceSHA256'].items():assert sha(ROOT/n)==h,n;pins[n]=h\n"+anchor)
anchor="shutil.copyfile(log,fixture/'boot.log');";assert source.count(anchor)==1
report="""touch=list(struct.unpack('<32I',(share/'touch-app-info.bin').read_bytes()));touch_ok=touch[:3]==[0x54495a41,1,1] and touch[3]>0 and touch[4:7]==[1,1,1] and touch[7]>touch[3] and touch[8:12]==[1,1,1,1] and touch[12]>=4 and touch[13:15]==[9,1] and touch[15]>=4 and touch[16]>=1 and touch[17:21]==[1]*4 and touch[21]==1 and touch[22]>=400 and touch[23]==1 and touch[24]>=500 and touch[25]==1 and not any(touch[26:]);passed=passed and touch_ok;report.update(passed=bool(passed),touchResults=touch,nativeMainWindowInputRouted=bool(touch_ok),encryptedHIDInThisRun=False,scope='Actual GMarket video page plus native input worker and named CE input mapping. Real WndProc pen drag/up, footer exclusion, focus/cancel/capture release, page leave/reopen with fresh token, geometry mismatch rejection UI-thread suspension watchdog and video withdrawal with held contact. Fixture receiver status/H264 access units and manually inspected raw IPC; no encrypted HID/event backend, USB, real phone, audio or capability advertising.')
"""
source=source.replace(anchor,report+anchor)
exec(compile(source,str(Path(__file__)),'exec'))
