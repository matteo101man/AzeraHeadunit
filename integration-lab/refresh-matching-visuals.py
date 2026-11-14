"""Rebind reviewed screenshots only when the current ROM capture is identical."""
from pathlib import Path
import hashlib,json,shutil,sys,time
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'usb-sky-menu/GMarket-replacement-v1-candidate'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
definitions={
 'radio-controls-ui':(OUT/'radio-ui-native-validation.json','proofSHA256'),
 'network-ui':(ROOT/'integration-lab/network-ui-native-validation.json','reportSHA256'),
 'wifi-ui':(OUT/'wifi-native-validation.json',None),
}
for name in sys.argv[1:]:
 proof_path,proof_key=definitions[name];proof=json.loads(proof_path.read_text());assert proof['passed']
 app=sha(OUT/'GMarket.exe');normal=proof.get('normalExecutableSHA256',proof.get('artifactSHA256',{}).get('GMarket.exe',proof.get('executableSHA256')))
 if name=='radio-controls-ui':
  private=ROOT/'usb-sky-menu/source-replacement/build/vehicle-ui-app/build-validation.json';meta=json.loads(private.read_text())
  assert sha(private)==proof['pinnedFilesSHA256'][str(private.relative_to(ROOT))]
  assert meta['sha256']==proof['executableSHA256'];normal=meta['normalApplicationSHA256']
 assert normal==app,'Wait for the current native app run: '+name
 folder=ROOT/'integration-lab'/name;record_path=folder/'visual-validation.json';record=json.loads(record_path.read_text())
 frames=Path(proof['boot']['capturedFrames']);index={sha(p):p for p in frames.glob('*.png')}
 matches={image:index[digest] for image,digest in record['images'].items()}
 history=folder/'history'/str(time.time_ns());history.mkdir(parents=True)
 shutil.copyfile(record_path,history/'visual-validation.json')
 for image,source in matches.items():
  assert sha(folder/image)==record['images'][image],image
  shutil.copyfile(folder/image,history/image);shutil.copyfile(source,folder/image)
 if name=='radio-controls-ui':record.update(privateExecutableSHA256=proof['executableSHA256'],normalExecutableSHA256=app)
 else:record['executableSHA256']=app
 if proof_key:record[proof_key]=sha(proof_path)
 record.update(observedBy='assistant visual inspection; byte-identical current original-ROM capture',sourceFrames={image:str(source) for image,source in matches.items()},currentProofSHA256=sha(proof_path))
 record_path.write_text(json.dumps(record,indent=2)+'\n');print(name+': reviewed pixels found in current capture')
