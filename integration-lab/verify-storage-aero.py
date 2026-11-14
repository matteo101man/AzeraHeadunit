"""Check the current ARM, CE filesystem, artwork and native screenshot evidence."""
from pathlib import Path
import hashlib,json
ROOT=Path(__file__).resolve().parents[1];SRC=ROOT/'usb-sky-menu/source-replacement';OUT=SRC.parent/'GMarket-replacement-v1-candidate'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
public=json.loads((OUT/'build-validation.json').read_text());app=sha(OUT/'GMarket.exe');assert app==public['sha256']
for relative,digest in public['sourceFilesSHA256'].items():assert sha(SRC/relative)==digest,relative
arm_paths=[SRC/'build/aero-ui-tests/validation.json',SRC/'build/touch-layout-tests/storage-validation.json']
for path,producer,count in zip(arm_paths,['validate-aero-ui.py','validate-storage-ui.py'],[6,7]):
 proof=json.loads(path.read_text());assert proof['passed'] and proof['compiledARM'] and len(proof['cases'])==count
 assert proof['producerSHA256']==sha(SRC/producer)
 for relative,digest in proof['source_sha256'].items():assert sha(SRC/relative)==digest,(path,relative)
folder=SRC/'assets/aero-v2';packing=json.loads((folder/'packing.json').read_text())
assert packing['premultipliedBGRA'] and packing['sizes']==[40,56] and packing['packedPixelBytes']==132608
assert packing['producerSHA256']==sha(SRC/'pack-aero-icons.py') and packing['packedSHA256']==sha(folder/'packed.h')
for name,record in packing['icons'].items():assert record['sourceSHA256']==sha(folder/(name+'.png')),name
native_path=ROOT/'integration-lab/storage-ui-native-validation.json';native=json.loads(native_path.read_text())
assert native['passed'] and native['realCEFilesystem'] and native['emulatedMount'] and native['iconStatusDetailsTested']
assert native['results'][:2]==[0x53535a41,1] and all(v==1 for v in native['results'][2:20])
assert native['executableSHA256']==app and not native['privateExceptions'] and not native['physicalSSDTested']
assert native['boot']['stoppedOnPrivateCompletion'] and not native['boot']['fatalReported']
assert native['boot']['romSha256']==sha(ROOT/'analysis/firmware/original-os.nb0')
assert native['bootLogSHA256']==sha(Path(native['run'])/'boot.log') and native['probeSHA256']==sha(Path(native['run'])/'share/AzeraUsbStartupProbe.exe')
for field in ['sourceSHA256','pinnedSHA256']:
 for relative,digest in native[field].items():assert sha(ROOT/relative)==digest,(field,relative)
visual_path=ROOT/'integration-lab/storage-ui/visual-validation.json';visual=json.loads(visual_path.read_text())
assert visual['executableSHA256']==app and visual['proofSHA256']==sha(native_path) and visual['nativeROM']
for name,digest in visual['images'].items():assert sha(visual_path.parent/name)==digest,name
report=dict(passed=True,producerSHA256=sha(Path(__file__)),executableSHA256=app,armProofSHA256={p.name+str(i):sha(p) for i,p in enumerate(arm_paths)},nativeProofSHA256=sha(native_path),visualProofSHA256=sha(visual_path),artworkPackingSHA256=sha(folder/'packing.json'),artworkPromptsSHA256=sha(folder/'generation.json'),boundedStorageBatchesARMVerified=True,storageBatchesOriginalROMVerified=True,iconOnlyCommonActionsImplemented=True,animatedStatusDetailsOriginalROMVerified=True,premultipliedIconCachingARMVerified=True,physicalSSDTested=False,fullMediaPlaybackImplemented=False,fullFactoryReplacementComplete=False)
(ROOT/'integration-lab/storage-aero-checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
