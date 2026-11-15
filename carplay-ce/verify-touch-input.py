"""Independent verification of CE window messages and paired touch ciphertext."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
source=(HERE/'verify-event-service.py').read_text().replace('build/event-service-native-tests','build/touch-input-native-tests')
old="[dict(type='hidSendReport',uuid='2a2a2a2a',hidReport=bytes(range(1,9))),dict(type='setNightMode',params=dict(nightMode=False)),dict(type='setNightMode',params=dict(nightMode=True))]";assert source.count(old)==1
source=source.replace(old,"[dict(type='hidSendReport',uuid='2a2a2a2a',hidReport=bytes([0,down])+struct.pack('<HH',x,y)+bytes([1,0,0,0,0,0])) for x,y,down in [(0,0,1),(800,480,0),(401,241,0)]]")
anchor='report=dict(passed=True,';assert source.count(anchor)==1
checks="""touch_arm=HERE/'build/touch-input-tests/validation.json';tj=json.loads(touch_arm.read_text());assert tj['passed'] and tj['compiledARM'] and tj['groups']==8 and tj['contextBytes']==344
for n,h in tj['sourceSHA256'].items():assert sha(ROOT/n)==h,n
assert sha(touch_arm.parent/'harness.elf')==tj['armSHA256'];arms['touch-input']=sha(touch_arm)
touch=list(struct.unpack('<16I',(share/'touch-window-info.bin').read_bytes()));assert touch==proof['touchResults']==[0x54575a41,1,1,4,3,3,3,0,0,344,1,1,1,0,0,0] and proof['nativeCEWindowMessagesTested']
hid_manifest=HERE/'tests/reference/hid-source.json';hm=json.loads(hid_manifest.read_text())
for n,j in hm['files'].items():assert sha(hid_manifest.parent/n)==j['sha256'],n
"""
source=source.replace(anchor,checks+'\n'+anchor).replace('typedHIDAndNightCommands=3','typedTouchCommands=3')
source=source.replace("(path.parent/'checkpoint.json').write_text","report.update(nativeCEWindowMessagesTested=True,testWindowCreatedAndDestroyed=True,penDownAndUpWireBytesVerified=True,focusLossReleaseVerified=True,inputStateErased=True,inputContextBytes=344,HIDReferenceManifestSHA256=sha(hid_manifest),nativeWndProcWired=False,receiverInfoAdvertised=False)\n(path.parent/'checkpoint.json').write_text")
exec(compile(source,str(Path(__file__)),'exec'))
