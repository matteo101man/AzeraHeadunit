"""Public named CE screen mailbox drives actual paired USB screen handoff."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
base=(HERE/'tests/run_usb_screen_transfer_native.py').read_text();exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
transfer_driver,transfer_probe=migrate_driver,migrate_probe
def migrate_driver(here,expand,pin,helpers):
 s=transfer_driver(here,expand,pin,helpers)
 modules=['screen-control.c','screen-control-owner.c','ce-screen-control.c'];s=s.replace('typedef uint32_t U32;','\n'.join(expand(here/n) for n in modules)+'\ntypedef uint32_t U32;',1)
 old=here/'tests/ce-usb-screen-transfer-helper.c';new=here/'tests/ce-usb-screen-control-helper.c';pin(new);assert s.count(old.read_text())==1;s=s.replace(old.read_text(),new.read_text())
 # A shared-memory return can arrive sooner than the old file marker. Drain
 # ownership-loss cancellation before permitting another screen request.
 a='if(!transfer_pump())return 0;{U32 focus=screen_focus_pump();if(!focus)return 0;if(focus==2)return 1;}'
 assert s.count(a)==1;s=s.replace(a,'{U32 focus=screen_focus_pump();if(!focus)return 0;if(!transfer_pump())return 0;if(focus==2)return 1;}');return s
def migrate_probe(s,here,expand):
 s=transfer_probe(s,here,expand);anchor='static int focus_ui_withdrawn';assert s.count(anchor)==1
 s=s.replace(anchor,expand(here/'screen-control.c')+'\n'+expand(here/'tests/ce-usb-screen-control-ui.c')+'\n'+anchor)
 a='main_ui_name(path,L("\\\\DiskB\\\\usb-local-borrow-"),e,0);if(!write(path,&e,4))return 0;';assert s.count(a)==1;s=s.replace(a,'if(!screen_ui_request(e,CP_SC_BORROW))return 0;')
 a='main_ui_name(path,L("\\\\DiskB\\\\usb-local-unborrow-"),e,0);return write(path,&e,4);';assert s.count(a)==1;s=s.replace(a,'return screen_ui_request(e,CP_SC_RETURN);');return s
source=source.replace('usb-screen-transfer-tests','usb-screen-control-tests').replace("('usb-screen-transfer-'+str(time.time_ns()))","('usb-screen-control-'+str(time.time_ns()))").replace("'usb-screen-transfer-native-host'","'usb-screen-control-native-host'").replace("tag='usb-screen-transfer'","tag='usb-screen-control'").replace('azera-usb-screen-transfer-boot.log','azera-usb-screen-control-boot.log')
source=source.replace('and not any(r[17:])','and r[17:19]==[1,1] and not any(r[19:])')
anchor="fixture=ROOT/'analysis/prototypes/usb-startup'/";assert source.count(anchor)==1;source=source.replace(anchor,"pin(HERE/'tests/run_usb_screen_transfer_native.py');control_arm=checked(HERE/'build/screen-control-tests/validation.json');assert control_arm['groups']==10\n"+anchor)
anchor="for path in sorted(share.glob('usb-screen-transfer-*')):pin(path)";assert source.count(anchor)==1;source=source.replace(anchor,anchor+"\nfor path in sorted(share.glob('usb-screen-control-*')):pin(path)")
anchor="shutil.copyfile(log,fixture/'boot.log');";assert source.count(anchor)==1
extra="""mailbox_captures=[]
for e in [1,2,3]:
 for op in [1,2]:
  r=words(f'usb-screen-control-submit-{e}-{op}.bin');assert r[:3]==[0x53505a41,1,128] and r[3] and r[4]==e and r[5] and r[7]==1 and r[17:22]==[op,op,r[3],e,r[5]] and not any(r[23:]);mailbox_captures.append(r)
assert not list(share.glob('usb-local-borrow-*')) and not list(share.glob('usb-local-unborrow-*'))
report.update(nativeUSBScreenMailboxTested=True,screenMailboxCaptures=mailbox_captures,screenControlARMProofSHA256=sha(HERE/'build/screen-control-tests/validation.json'),scope=report['scope']+' Local requests use production named CE mailbox/owner bridge, not command marker files; actual installed navigation hooks remain separate.')
"""
source=source.replace(anchor,extra+anchor)
exec(compile(source,str(Path(__file__)),'exec'))
