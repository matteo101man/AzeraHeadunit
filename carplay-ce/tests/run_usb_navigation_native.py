"""Normal installed footer/hub navigation requests native CarPlay handoff."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
base=(HERE/'tests/run_usb_screen_control_native.py').read_text();exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
control_driver,control_probe=migrate_driver,migrate_probe
def migrate_driver(here,expand,pin,helpers):
 s=control_driver(here,expand,pin,helpers)
 s=s.replace('if(ordinal==7)ordinal=6;else if(ordinal==9)ordinal=7;','if(ordinal==9)ordinal=7;')
 a='r=cp_ce_screen_control_poll(&local_screen_bridge';assert s.count(a)==1;s=s.replace(a,'if(main_projection.active&&(main_projection.touch.down||main_projection.touch.count||main_work_pending)){r=cp_ce_screen_control_beat(&local_screen_bridge,&local_screen_owner,GetTickCount());return r==CP_SC_OK||r==CP_SC_WAIT;}'+a)
 a='(epoch-1)*10+8+i*2';assert s.count(a)==1;s=s.replace(a,'(epoch-1)*10+9+i');return s
def migrate_probe(s,here,expand):
 s=control_probe(s,here,expand)
 start=s.index('/* Guest UI worker exercises the public mailbox.');end=s.index('static int main_pen_stage(',start)
 # Existing focus probe calls are replaced entirely, including the former
 # mapping writer. The new helper reads only after ordinary UI actions finish.
 s=s[:start]+expand(here/'tests/ce-usb-navigation-ui.c')+'\n'+s[end:]
 a='if(!focus_ui_withdrawn(e))return 0;';assert s.count(a)==1;s=s.replace(a,'if(!navigation_cycle(e))return 0;')
 a='if(frame==5){SendMessageW(ui_app,8,0,0);if(!main_pen_wait(e,6)||ui_value(262))return 0;';assert s.count(a)==1;s=s.replace(a,'if(frame==5){SendMessageW(ui_app,8,0,0);if(ui_value(262))return 0;')
 # navigation_cycle is defined before main_pen_wait in some compositions.
 s=s.replace('/* Only normal window messages command navigation.', 'static int main_pen_wait(U32,U32);\n/* Only normal window messages command navigation.',1)
 assert 'screen_ui_request(' not in s and 'focus_ui_withdrawn(' not in s, '\n'.join(x for x in s.splitlines() if 'screen_ui_request(' in x or 'focus_ui_withdrawn(' in x);return s
source=source.replace('usb-screen-control-tests','usb-navigation-tests').replace("('usb-screen-control-'+str(time.time_ns()))","('usb-navigation-'+str(time.time_ns()))").replace("'usb-screen-control-native-host'","'usb-navigation-native-host'").replace("tag='usb-screen-control'","tag='usb-navigation'").replace('azera-usb-screen-control-boot.log','azera-usb-navigation-boot.log')
source=source.replace('import screen_transfer_native_vectors as vectors','import navigation_native_vectors as vectors').replace('transfer_peer(focus_peer(compose(linux_source.read_text())))','navigation_peer(transfer_peer(focus_peer(compose(linux_source.read_text()))))').replace('from screen_transfer_compose import peer as transfer_peer','from screen_transfer_compose import peer as transfer_peer\nfrom navigation_peer import peer as navigation_peer\npin(HERE/\'tests/navigation_peer.py\')')
source=source.replace('(epoch-1)*10+8,(epoch-1)*10+10','(epoch-1)*10+9,(epoch-1)*10+10')
source=source.replace('(e-1)*10+8,(e-1)*10+10','(e-1)*10+9,(e-1)*10+10')
start=source.index('mailbox_captures=[]');end=source.index("shutil.copyfile(log,fixture/'boot.log');",start)
source=source[:start]+'''navigation_captures=[]
for e in [1,2,3]:
 for op in [1,2]:
  r=words(f'usb-navigation-control-{e}-{op}.bin');assert r[:3]==[0x53505a41,1,128] and r[3] and r[4]==e and r[5] and r[7:11]==[1,1,3-op,1] and r[12:17]==[op,0,(e-1)*10+8+op,200,op] and not any(r[17:]);navigation_captures.append(r)
assert not list(share.glob('usb-screen-control-submit-*'))
report.update(normalAppNavigationTested=True,nativeUSBScreenMailboxTested=True,navigationCancellationAllUpVerified=True,screenOwnershipLossAllUpVerified=False,actualUIWithdrawnOnResourceLoss=False,actualUIWithdrawnForNavigation=True,navigationCaptures=navigation_captures,screenControlARMProofSHA256=sha(HERE/'build/screen-control-tests/validation.json'),scope=report['scope'].replace('actual installed navigation hooks remain separate','normal installed footer/hub navigation now requests borrow/return; public map reads only capture evidence').replace('ownership-loss all-up','navigation cancellation all-up').replace('releases a live contact','receives a screen already cleared by navigation cancellation'))
'''+source[end:]
anchor="fixture=ROOT/'analysis/prototypes/usb-startup'/";assert source.count(anchor)==1;source=source.replace(anchor,"pin(HERE/'tests/run_usb_screen_control_native.py');navigation_arm=checked(ROOT/'usb-sky-menu/source-replacement/build/carplay-navigation-tests/validation.json');assert navigation_arm['groups']==7\n"+anchor)
source=source.replace("for path in sorted(share.glob('usb-screen-control-*')):pin(path)","for path in sorted(share.glob('usb-navigation-*')):pin(path)")
exec(compile(source,str(Path(__file__)),'exec'))
