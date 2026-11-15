"""Independent real USB/cipher/video audit driven by ordinary page navigation."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
base=(HERE/'verify-usb-screen-control.py').read_text();exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
source=source.replace('build/usb-screen-control-tests','build/usb-navigation-tests')
source=source.replace('record=ordinal+4+(2 if ordinal==6 else 4 if ordinal==7 else 0);','record=ordinal+4+(4 if ordinal==7 else 0);').replace('(1 if ordinal==6 else 2 if ordinal==7 else 0)','(2 if ordinal==7 else 0)')
source=source.replace("[('loss',11),('restore',14)]","[('loss',12),('restore',14)]").replace("('borrow',10,9,(epoch-1)*10+8,'loss')","('borrow',11,10,(epoch-1)*10+9,'loss')")
source=source.replace('(epoch-1)*10+8,(epoch-1)*10+10','(epoch-1)*10+9,(epoch-1)*10+10').replace("struct.pack('<7I',0x46555a41,1,epoch,0,0,0,20)","struct.pack('<7I',0x46555a41,1,epoch,0,0,0,0)")
source=source.replace("assert proof['nativeUSBScreenFocusTested'] and proof['screenOwnershipLossAllUpVerified'] and not proof['focusLossAllUpVerified']","assert proof['nativeUSBScreenFocusTested'] and proof['navigationCancellationAllUpVerified'] and not proof['screenOwnershipLossAllUpVerified'] and not proof['focusLossAllUpVerified']")
source=source.replace("'focus_ui_withdrawn(e)' in guest","'navigation_cycle(e)' in guest")
old="assert 'cp_screen_control_submit(m,m->session,m->epoch,m->generation,operation,operation' in guest and 'screen_ui_request(e,CP_SC_BORROW)' in guest and 'screen_ui_request(e,CP_SC_RETURN)' in guest";assert source.count(old)==1
source=source.replace(old,"assert 'screen_ui_request(' not in guest and 'cp_screen_control_submit(m,' not in guest and 'ui_tap(95,448)' in guest and 'ui_tap(585,273)' in guest")
start=source.index('captures=[]');end=source.index("assert '{U32 focus=screen_focus_pump();",start);end=source.index('\n',end)
extra=r'''
captures=[]
for epoch in [1,2,3]:
 for op in [1,2]:
  m=raw(f'usb-navigation-control-{epoch}-{op}.bin');captures.append(m)
  assert m[:3]==[0x53505a41,1,128] and m[3] and m[4]==epoch and m[5] and m[7:11]==[1,1,3-op,1] and m[11]==op+1
  assert m[12:17]==[op,0,(epoch-1)*10+8+op,200,op] and not any(m[17:])
assert captures==proof['navigationCaptures'] and not list(share.glob('usb-screen-control-submit-*')) and not list(share.glob('usb-local-borrow-*')) and not list(share.glob('usb-local-unborrow-*'))
assert 'if(main_projection.active&&(main_projection.touch.down||main_projection.touch.count||main_work_pending)){r=cp_ce_screen_control_beat(&local_screen_bridge,&local_screen_owner,GetTickCount());return r==CP_SC_OK||r==CP_SC_WAIT;}' in receiver_source
assert '{U32 focus=screen_focus_pump();if(!focus)return 0;if(!transfer_pump())return 0;if(focus==2)return 1;}' in receiver_source
ui=ROOT/'usb-sky-menu/source-replacement';j=json.loads((ui/'build/carplay-navigation-tests/validation.json').read_text());assert j['passed'] and j['groups']==7 and j['normalNavigationImplemented']
for n,h in j['source_sha256'].items():assert sha(ui/n)==h,n
assert sha(ui/'validate-carplay-navigation.py')==j['producerSHA256'] and sha(ui/'validate-carplay-ui.py')==j['baseValidatorSHA256']
assert sha(ui/'build/phone-ui-tests/collector.elf')==j['fixtureELFSHA256']
assert (ui/'runtime/carplay/screen-control.c').read_bytes()==(HERE/'screen-control.c').read_bytes() and (ui/'runtime/carplay/screen-control.h').read_bytes()==(HERE/'screen-control.h').read_bytes()
page=(ui/'ui/carplay.c').read_text();worker=(ui/'ui/carplay-screen.c').read_text()
assert 'gm_carplay_screen_request(CP_SC_BORROW)' in page and 'gm_carplay_screen_request(CP_SC_RETURN)' in page and 'gm_carplay_screen_poll();' in page and 'gm_carplay_screen_drained()' in page
assert 'cp_screen_control_submit(m,j->session,j->epoch,j->generation,j->sequence,j->operation,now)' in worker
'''
source=source[:start]+extra+source[end:]
source=source.replace('normalAppNavigationTested=False','normalAppNavigationTested=True')
source=source.replace("(BUILD/'checkpoint.json').write_text","report.update(normalAppNavigationTested=True,navigationActionsVerified=6,navigationCancellationAllUpVerified=True,screenOwnershipLossAllUpVerified=False,actualUIWithdrawnOnResourceLoss=False,actualUIWithdrawnForNavigation=True,navigationARMProofSHA256=sha(ROOT/'usb-sky-menu/source-replacement/build/carplay-navigation-tests/validation.json'))\n(BUILD/'checkpoint.json').write_text")
exec(compile(source,str(Path(__file__)),'exec'))
