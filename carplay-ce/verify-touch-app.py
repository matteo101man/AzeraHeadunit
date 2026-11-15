"""Verify actual main-window contacts, pixel captures and input withdrawal."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
source=(HERE/'verify-frame-app.py').read_text().replace('build/frame-app-tests','build/touch-app-tests')
anchor='report=dict(passed=True,';assert source.count(anchor)==1
checks=r'''
assert proof['nativeMainWindowInputRouted'] and not proof['encryptedHIDInThisRun']
touch=list(struct.unpack('<32I',(share/'touch-app-info.bin').read_bytes()));assert touch==proof['touchResults']
assert touch[:3]==[0x54495a41,1,1] and touch[3]>0 and touch[4:7]==[1,1,1] and touch[7]>touch[3] and touch[8:12]==[1,1,1,1]
assert touch[12]>=4 and touch[13:15]==[9,1] and touch[15]>=4 and touch[16]>=1 and touch[17:21]==[1]*4 and touch[21]==1 and touch[22]>=400 and touch[23]==1 and touch[24]>=500 and touch[25]==1 and not any(touch[26:])
events=list(struct.iter_unpack('<6I',(share/'touch-app-events.bin').read_bytes()));assert len(events)==9
expected_contacts=[(1,150,100),(2,450,250),(2,790,470),(3,400,448),(1,200,120),(1,250,160),(1,300,180),(1,350,200),(1,360,210)]
assert [(e[2],e[3],e[4]) for e in events]==expected_contacts
assert [e[0] for e in events]==list(range(1,10)) and [e[1] for e in events[:6]]==[touch[3]]*6 and events[6][1]==touch[7] and events[7][1]>touch[7] and events[8][1]>events[7][1]
assert all(e[5]>0 for e in events) and [e[5] for e in events]==sorted(e[5] for e in events)
bound_path=HERE/'build/projection-bound-tests/validation.json';bound=json.loads(bound_path.read_text());assert bound['passed'] and bound['compiledARM'] and bound['groups']==4 and sha(bound_path.parent/'harness.elf')==bound['armSHA256']
for n,h in bound['sourceSHA256'].items():assert sha(ROOT/n)==h,n
ui_root=ROOT/'usb-sky-menu/source-replacement';ui_path=ui_root/'build/carplay-touch-tests/validation.json';ui_arm=json.loads(ui_path.read_text());assert ui_arm['passed'] and ui_arm['compiledARM'] and ui_arm['groups']==4
for n,h in ui_arm['source_sha256'].items():assert sha(ui_root/n)==h,n
assert sha(ui_root/'validate-carplay-touch.py')==ui_arm['producerSHA256'] and sha(ui_root/'validate-carplay-ui.py')==ui_arm['baseValidatorSHA256'] and sha(ui_root/'build/phone-ui-tests/collector.elf')==ui_arm['fixtureELFSHA256']
'''
source=source.replace(anchor,checks+'\n'+anchor)
anchor="(path.parent/'checkpoint.json').write_text";assert source.count(anchor)==1
source=source.replace(anchor,"report.update(nativeMainWindowInputRouted=True,rawInputEvents=9,stalledUIWatchdogReleasedContact=True,watchdogObservedMS=touch[24],dragOutsideViewportPreserved=True,footerReleaseDidNotNavigate=True,focusAndCaptureCancellation=True,pageLeaveReopenFreshClient=True,geometryMismatchRejected=True,receiverLeaseExpiredAfterMismatch=True,videoWithdrawalReleasedContact=True,inputMappingRetired=True,boundARMProofSHA256=sha(bound_path),UIQueueARMProofSHA256=sha(ui_path),encryptedHIDInThisRun=False,touchToHIDWired=False)\n"+anchor)
exec(compile(source,str(Path(__file__)),'exec'))
