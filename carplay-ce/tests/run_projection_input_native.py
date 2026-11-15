"""Real CE named mapping/mutex separates WndProc submission and backend apply."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
base=(HERE/'tests/run_touch_input_native.py').read_text()
exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
source=source.replace('build/touch-input-native-tests','build/projection-input-native-tests').replace("('touch-input-'+str(time.time_ns()))","('projection-input-'+str(time.time_ns()))").replace("'touch-input-native-host'","'projection-input-native-host'").replace("tag='touch-input'","tag='projection-input'").replace('azera-touch-input-boot.log','azera-projection-input-boot.log')
source=source.replace("'hid-touch.c','touch-input.c'","'hid-touch.c','touch-input.c','projection-input.c','projection-input-owner.c'")
source=source.replace('ce-touch-window-helper.c','ce-projection-input-helper.c')
anchor="touch_arm=checked(HERE/'build/touch-input-tests/validation.json');";assert source.count(anchor)==1
source=source.replace(anchor,"pin(HERE/'tests/run_touch_input_native.py');projection_arm=checked(HERE/'build/projection-input-tests/validation.json');assert projection_arm['groups']==10\n"+anchor)
anchor="shutil.copyfile(log,fixture/'boot.log');";assert source.count(anchor)==1
source=source.replace(anchor,"projection_values=list(struct.unpack('<16I',(share/'projection-input-info.bin').read_bytes()));projection_ok=projection_values==[0x49575a41,1,1,1,4,480,376,52,3,1,1,1,1,1,1,0];passed=passed and projection_ok;report.update(passed=bool(passed),projectionResults=projection_values,nativeNamedInputMappingTested=bool(projection_ok),actualCrossProcessMappingTested=False,scope=report['scope']+' Input now crosses two independently acquired CE views (same CE address) of the named 480-byte input mapping under its named mutex. UI only enqueues; backend applies after unlock. Same-process test views; normal GMarket/cross-process wiring remains open.')\n"+anchor)
exec(compile(source,str(Path(__file__)),'exec'))
