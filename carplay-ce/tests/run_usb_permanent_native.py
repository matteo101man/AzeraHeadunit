"""Normal UI permanently takes/releases the screen through real paired CE USB."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
base=(HERE/'tests/run_usb_startup_native.py').read_text();exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
startup_driver,startup_probe=migrate_driver,migrate_probe
def migrate_driver(here,expand,pin,helpers):
 s=startup_driver(here,expand,pin,helpers);s=s.replace('typedef uint32_t U32;',expand(here/'screen-permanent.c')+'\ntypedef uint32_t U32;',1)
 a='local_screen_owner.last_operation!=i+1';assert s.count(a)==1;s=s.replace(a,'local_screen_owner.last_operation!=i+3');return s
def migrate_probe(s,here,expand):
 s=startup_probe(s,here,expand);a='m->last_operation==op&&';assert s.count(a)==1;s=s.replace(a,'m->last_operation==op+2&&');return s
source=source.replace('usb-startup-tests','usb-permanent-tests').replace("('usb-startup-'+str(time.time_ns()))","('usb-permanent-'+str(time.time_ns()))").replace("'usb-startup-native-host'","'usb-permanent-native-host'").replace("tag='usb-startup'","tag='usb-permanent'").replace('azera-usb-startup-boot.log','azera-usb-permanent-boot.log')
source=source.replace('import startup_native_vectors as vectors','import permanent_native_vectors as vectors')
source=source.replace('r[7:11]==[1,1,3-op,1]','r[7:11]==[1,1,3-op,3-op]').replace('r[12:17]==[op,0,(e-1)*10+8+op,200,op]','r[12:17]==[op,0,(e-1)*10+8+op,200,op+2]')
anchor="fixture=ROOT/'analysis/prototypes/usb-startup'/";assert source.count(anchor)==1;source=source.replace(anchor,"pin(HERE/'tests/run_usb_startup_native.py');permanent_arm=checked(HERE/'build/screen-permanent-tests/validation.json');assert permanent_arm['groups']==7;oracle_build=checked(HERE/'build/resource-oracle/build.json');pin(HERE/'tests/resource_oracle.py')\n"+anchor)
anchor="for path in sorted(share.glob('usb-navigation-*')):pin(path)";assert source.count(anchor)==1;source=source.replace(anchor,anchor+"\npin(share/'permanent-model.json')")
anchor="shutil.copyfile(log,fixture/'boot.log');";assert source.count(anchor)==1;source=source.replace(anchor,"report.update(nativeUSBPermanentTested=True,independentPhoneResourceModel=True,phoneModelCommit=oracle_build['commit'],phoneOracleBuildSHA256=sha(HERE/'build/resource-oracle/build.json'),permanentARMProofSHA256=sha(HERE/'build/screen-permanent-tests/validation.json'),scope=report['scope'].replace('borrow/return','permanent Take/Untake').replace('borrow/unborrow','permanent Take/Untake')+' Phone current/permanent ownership notifications come from an unmodified MIT resource model, not an Apple iOS implementation. Temporary borrow behavior remains a separate ARM scenario.')\n"+anchor)
exec(compile(source,str(Path(__file__)),'exec'))
