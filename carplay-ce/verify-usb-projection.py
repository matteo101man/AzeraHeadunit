"""Retain the full USB touch/video audit and verify advertised /info policy."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
base=(HERE/'verify-usb-main-touch.py').read_text();exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
source=source.replace('build/usb-main-touch-tests','build/usb-projection-tests')
source=source.replace('from info_native_vectors import PROFILE','from projection_native_vectors import profile\nPROFILE=profile()')
source=source.replace('len(expected_body)==281','len(expected_body)==888')
old="assert PROFILE['features']==0 and PROFILE['displays']==PROFILE['hidDevices']==PROFILE['bluetoothIDs']==[]"
new="assert PROFILE['features']==(1<<7)|(1<<32)|(1<<37)|(1<<38) and len(PROFILE['displays'])==len(PROFILE['hidDevices'])==1 and PROFILE['bluetoothIDs']==[]"
assert source.count(old)==1;source=source.replace(old,new)
checks=r'''
assert proof['nativeUSBProjectionInfoTested'] and proof['explicitLabDisplayAndHIDAdvertised'] and proof['physicalDimensionsAreSynthetic'] and proof['profileMaxFPS']==15 and not proof['productionHIDAdvertised']
for name in ['projection-info','projection-channel']:
 p=HERE/'build'/f'{name}-tests/validation.json';j=json.loads(p.read_text());assert j['passed'] and j['compiledARM'] and j['groups']==5
 for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n
 assert sha(p.parent/'harness.elf')==j['armSHA256']
assert 'cp_channel_projection_bind(&rtsp.protocol,&advertised_projection)' in receiver_source
display=PROFILE['displays'][0];hid=PROFILE['hidDevices'][0]
assert display['uuid']==hid['displayUUID'] and display['type']==110 and (display['widthPixels'],display['heightPixels'],display['maxFPS'])==(800,480,15)
assert hid['uuid']=='2a2a2a2a' and not PROFILE['keepAliveLowPower'] and not PROFILE['keepAliveSendStatsAsBody']
assert not any(k in PROFILE for k in ['audioFormats','audioLatencies','hevcInfo','modes','extendedFeatures'])
for epoch in [1,2,3]:assert hid['hidDescriptor']==(share/f'usb-main-hid-descriptor-{epoch}.bin').read_bytes()
'''
anchor='report=dict(passed=True,';assert source.count(anchor)==1;source=source.replace(anchor,checks+'\n'+anchor)
source=source.replace("(BUILD/'checkpoint.json').write_text", "report.update(nativeUSBProjectionInfoTested=True,explicitLabDisplayAndHIDAdvertised=True,physicalDimensionsAreSynthetic=True,profileMaxFPS=15,profileARMProofSHA256=sha(HERE/'build/projection-info-tests/validation.json'),channelProfileARMProofSHA256=sha(HERE/'build/projection-channel-tests/validation.json'))\n(BUILD/'checkpoint.json').write_text")
exec(compile(source,str(Path(__file__)),'exec'))
