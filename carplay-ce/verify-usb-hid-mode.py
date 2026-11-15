"""Full paired USB display/touch audit plus authenticated default input mode."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
base=(HERE/'verify-usb-projection.py').read_text();exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
source=source.replace('build/usb-projection-tests','build/usb-hid-mode-tests')
old="plistlib.loads(message(request)[2])==dict(type='labEvent',value=i)"
new="plistlib.loads(message(request)[2])==(dict(type='labEvent',value=1) if i==1 else dict(type='hidSetInputMode',params=dict(hidInputMode=0,uuid='2a2a2a2a')))"
assert source.count(old)==1;source=source.replace(old,new)
checks=r'''
assert proof['nativeUSBHIDModeTested'] and proof['supportedHIDInputMode']==0
p=HERE/'build/hid-input-mode-tests/validation.json';j=json.loads(p.read_text());assert j['passed'] and j['compiledARM'] and j['groups']==7 and j['contextBytes']==28 and j['pairedEventRequestsTested'] and not j['unsupportedModesAreDisableCommands']
for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n
assert sha(p.parent/'harness.elf')==j['armSHA256']
for epoch in [1,2,3]:
 r=raw(f'usb-hid-mode-state-{epoch}.bin');assert r==proof['phoneModeRecords'][epoch-1]
 live=int(epoch==3)
 assert r[:8]==[0x49485a41,1,epoch,1,live,live,live,epoch*live] and (r[8]>0 if live else r[8]==0)
 assert r[9:12]==[1,1,1] and r[12]>0 and r[13]>0 and r[14:16]==[1,live] and not any(r[16:])
assert 'CP_EVENT_SERVICE_CONFIG cfg={phone_mode_request,usb_service_response,0}' in receiver_source
assert 'if(!main_projection.active&&!phone_mode_permits())return 1;' in receiver_source
assert 'cp_hid_mode_request(&phone_mode,&usb_event_parser,p,v)' in receiver_source and 'cp_hid_mode_stop(&phone_mode)' in receiver_source
'''
anchor='report=dict(passed=True,';assert source.count(anchor)==1;source=source.replace(anchor,checks+'\n'+anchor)
source=source.replace("(BUILD/'checkpoint.json').write_text", "report.update(nativeUSBHIDModeTested=True,supportedHIDInputMode=0,phoneModeCommandsVerified=3,inputWaitedForPhoneMode=True,modeStateErasedAtSessionOrUSBStop=True,hidModeARMProofSHA256=sha(HERE/'build/hid-input-mode-tests/validation.json'))\n(BUILD/'checkpoint.json').write_text")
exec(compile(source,str(Path(__file__)),'exec'))
