"""Verify the actual touch UI/USB receiver run and its independent phone evidence."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
source=(HERE/'verify-enrollment-owner.py').read_text()
source=source.replace("BUILD=HERE/'build/enrollment-owner-tests'","BUILD=HERE/'build/app-receiver-tests'")
source=source.replace("and not proof['normalAppUIAndUSBTogetherTested']","and proof['normalAppUIAndUSBTogetherTested']")
source=source.replace('record[5:12]==[1,2 if epoch==1 else 0,0,1,1,1,1]',"record[5]==1 and (record[6]>1 if epoch==1 else record[6]==0) and record[7:12]==[0,1,1,1,1]")
source=source.replace('normalAppUIAndUSBTogetherTested=False','normalAppUIAndUSBTogetherTested=True')
anchor='report=dict(passed=True,'
assert source.count(anchor)==1
checks=r'''
assert proof['nativeAppUIAndUSBReceiverTested']
assert proof['baseRunnerSHA256']==sha(HERE/'tests/run_enrollment_owner_native.py')
ui_values=list(struct.unpack('<32I',(share/'ui-receiver-info.bin').read_bytes()))
assert ui_values==proof['UIResults'] and ui_values[:2]==[0x55505a41,1]
assert ui_values[2:16]==[1]*14 and not any(ui_values[16:])
app_root=ROOT/'usb-sky-menu/source-replacement';app_out=app_root.parent/'GMarket-replacement-v1-candidate'
build=json.loads((app_out/'build-validation.json').read_text())
assert build['originalROMImportsVerified'] and not build['takeoverEnabled']
assert proof['appExecutableSHA256']==build['sha256']==sha(share/'GMarket.exe')==sha(app_out/'GMarket.exe')
for name,digest in build['sourceFilesSHA256'].items():assert sha(app_root/name)==digest,name
ui_arm_path=app_root/'build/carplay-ui-tests/validation.json';ui_arm=json.loads(ui_arm_path.read_text())
assert ui_arm['passed'] and ui_arm['compiledARM'] and ui_arm['groups']==11
for name,digest in ui_arm['source_sha256'].items():assert sha(app_root/name)==digest,name
assert sha(app_root/'validate-carplay-ui.py')==ui_arm['producerSHA256']
assert sha(app_root/'build/phone-ui-tests/collector.elf')==ui_arm['fixtureELFSHA256']
guest=(fixture/'exe/collector.c').read_text()
assert 'ui_tap(210,330)' in guest and 'info[19]=ui_pair()' in guest
assert 'cp_app_submit(m,72,m->revision,2,CP_APP_OPEN' not in guest
assert 'm->command_operation=99' in guest and 'ui_stop();write' in guest
receiver_source=(fixture/'dll/collector.c').read_text()
assert 'cp_app_channel_bind(&app_binding' in receiver_source
assert 'cp_channel_ip6_enroll(&rtsp,' not in receiver_source
assert 'epoch==1&&app_policy.last_sequence<2' in receiver_source
phone_source=(fixture/'linux-enrollment-peer.py').read_text()
assert 'ui-phone-release-{epoch}' in phone_source and 'UI did not observe verified receiver' in phone_source
for epoch in [1,2,3]:
 assert (share/f'ui-phone-release-{epoch}.bin').read_bytes()==struct.pack('<3I',0x56555a41,1,epoch)
assert Path(boot['capturedFrames']).is_dir()
'''
source=source.replace(anchor,checks+'\n'+anchor)
source=source.replace("(BUILD/'checkpoint.json').write_text", "report.update(nativeAppUIAndUSBReceiverTested=True,appExecutableSHA256=build['sha256'],UIARMProofSHA256=sha(ui_arm_path),baseVerifierSHA256=sha(HERE/'verify-enrollment-owner.py'),touchPairVerified=True,verifiedAndDisconnectedUIAcrossThreeEpochs=True,appCooperativeShutdownVerified=True,productionStartupIntegrated=False)\n(BUILD/'checkpoint.json').write_text")
exec(compile(source,str(Path(__file__)),'exec'))
