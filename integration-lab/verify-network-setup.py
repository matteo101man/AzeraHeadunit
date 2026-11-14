"""Verify current installer binaries against original-ROM backend/UI proofs."""
from pathlib import Path
import hashlib,json
ROOT=Path(__file__).resolve().parents[1];NET=ROOT/'phone-bridge/network'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
rom=sha(ROOT/'analysis/firmware/original-os.nb0');proofs={}
for filename in ['network-setup-native-validation.json','network-setup-ui-native-validation.json']:
 proof=json.loads((ROOT/'integration-lab'/filename).read_text());assert proof['passed'],filename
 assert proof['boot']['romSha256']==rom and proof['boot']['stoppedOnPrivateCompletion'] and not proof['boot']['fatalReported']
 for name,value in proof['sourceSHA256'].items():assert sha(ROOT/name)==value,(filename,name)
 share=Path(proof['run'])/'share'
 for name,value in proof['artifactSHA256'].items():
  folder={'AzeraBridgeNet.dll':'dist/usb-client','AzeraNetworkSetup.dll':'dist/setup','AzeraNetworkSetup.exe':'dist/setup','AzeraNetwork.dll':'dist/service','AzeraNetStream.dll':'dist'}[name]
  assert sha(share/name)==sha(NET/folder/name)==value,(filename,name)
 assert sha(share/'AzeraUsbStartupProbe.exe')==proof['probeSHA256'] and sha(Path(proof['run'])/'collector.c')==proof['compiledSourceSHA256']
 h=proof['results']
 if filename=='network-setup-native-validation.json':
  assert all(h[i]==1 for i in [2,3,4,5,6,8,11,13,16,18,20,21,22,23,24,25,28,29])
  assert h[7]==h[9]==h[12]==h[14]==0 and h[10]==h[15]==183 and h[17]==170 and h[19]!=0 and h[27]==13
 else:
  assert all(h[i]==1 for i in [2,3,4,5,6,8,9,11,13,14,15]) and h[7]==h[10]==h[12]==0
 proofs[filename]=sha(ROOT/'integration-lab'/filename)
visual=json.loads((ROOT/'integration-lab/network-setup-ui/visual-validation.json').read_text())
assert visual['executableSHA256']==sha(NET/'dist/setup/AzeraNetworkSetup.exe')
assert visual['proofSHA256']==proofs['network-setup-ui-native-validation.json']
for name,value in visual['images'].items():assert sha(ROOT/'integration-lab/network-setup-ui'/name)==value,name
report=dict(passed=True,producerSHA256=sha(Path(__file__)),proofSHA256=proofs,setupSHA256=sha(NET/'dist/setup/AzeraNetworkSetup.exe'),helperSHA256=sha(NET/'dist/setup/AzeraNetworkSetup.dll'),originalROMSetupOperationsVerified=True,originalROMTouchInstallerVerified=True,physicalUSBAttachmentTested=False,physicalCarTested=False,fullFactoryReplacementComplete=False)
(ROOT/'integration-lab/network-setup-checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
