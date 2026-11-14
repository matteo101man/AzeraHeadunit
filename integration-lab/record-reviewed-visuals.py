"""Copy explicitly reviewed frames from the current proof, preserving old reviews."""
from pathlib import Path
import hashlib,json,shutil,sys,time
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'usb-sky-menu/GMarket-replacement-v1-candidate'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
proofs={'storage-ui':ROOT/'integration-lab/storage-ui-native-validation.json','sound-ui':ROOT/'integration-lab/sound-ui-native-validation.json','radio-controls-ui':OUT/'radio-ui-native-validation.json','network-ui':ROOT/'integration-lab/network-ui-native-validation.json','wifi-ui':OUT/'wifi-native-validation.json','microphone-ui':ROOT/'integration-lab/microphone-ui-native-validation.json'}
selections=json.loads(Path(sys.argv[1]).read_text());app=sha(OUT/'GMarket.exe')
for name,images in selections.items():
 proof_path=proofs[name];proof=json.loads(proof_path.read_text());assert proof['passed'];folder=ROOT/'integration-lab'/name;folder.mkdir(exist_ok=True);record_path=folder/'visual-validation.json'
 if record_path.exists():
  previous=json.loads(record_path.read_text());history=folder/'history'/str(time.time_ns());history.mkdir(parents=True);shutil.copyfile(record_path,history/'visual-validation.json')
  for old in previous['images']:shutil.copyfile(folder/old,history/old)
 frames=Path(proof['boot']['capturedFrames']).resolve();record=dict(observedBy='assistant visual inspection',nativeROM=True,images={},sourceFrames={},currentProofSHA256=sha(proof_path))
 for destination,number in images.items():
  assert Path(destination).name==destination and destination.endswith('.png')
  source=frames/('frame-'+str(number)+'.png');assert source.is_file();shutil.copyfile(source,folder/destination);record['images'][destination]=sha(source);record['sourceFrames'][destination]=str(source)
 if name in ('sound-ui','radio-controls-ui'):
  record['normalExecutableSHA256']=app;record['privateExecutableSHA256']=proof['privateExecutableSHA256'] if name=='sound-ui' else proof['executableSHA256'];record['proofSHA256']=sha(proof_path)
  if name=='sound-ui':assert proof['normalExecutableSHA256']==app;record['syntheticAmplifierPeer']=True
  else:record['syntheticRadioPeer']=True
 else:
  record['executableSHA256']=proof['artifactSHA256']['GMarket.exe'] if name=='network-ui' else proof['executableSHA256'];assert record['executableSHA256']==app
  if name=='network-ui':record['reportSHA256']=sha(proof_path)
  if name in ('storage-ui','microphone-ui'):record['proofSHA256']=sha(proof_path)
  if name=='microphone-ui':record.update(syntheticADC=True,physicalMicrophoneTested=False,phoneStreamingValidated=False)
  if name=='wifi-ui':record.update(syntheticWiFiPeer=True,optionalNetworkDLLAbsent=True)
 record_path.write_text(json.dumps(record,indent=2)+'\n');print(name+': saved '+str(len(images))+' reviewed current frames')
