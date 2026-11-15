"""Audit native packet/cleanup evidence and replay both read-only DMA captures."""
from pathlib import Path
import json,sys
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE/'tests'))
base=HERE/'verify-audio-clock.py';source=base.read_text()
# Reuse the packet decryption and original-ROM audit against the separate DMA run.
source=source[:source.index('report=dict(passed=True,')]
source=source.replace('build/audio-clock-native-tests','build/audio-dma-native-tests').replace('build/audio-clock-host','build/audio-dma-host')
exec(compile(source,str(base),'exec'))
from audio_dma_capture import verify
contract=checked(HERE/'build/audio-dma-contract-tests/validation.json')
assert len(contract['device0Cases'])==len(contract['device1Cases'])==5
assert host['originalDriverHalfFramesModeled'] and host['readOnlyCaptureOptIn']
assert proof['nativeDriverProbePassed'] and proof['postDriverDMACapturePassed'] and not proof['negativeControl']
results=[]
for folder,control in [('audio-dma-native-tests',False),('audio-dma-control-tests',True)]:
 directory=HERE/'build'/folder
 p=json.loads((directory/'native-validation.json').read_text())
 for name,digest in p['sourceSHA256'].items():assert sha(ROOT/name)==digest,name
 assert p['clockHostBuildSHA256']==sha(host_path) and p['clockHostSHA256']==sha(Path(host['privateHost']))
 capture_path=Path(p['run'])/'share/audio-dma-capture.bin'
 fresh=verify(capture_path,control)
 saved=directory/'capture-validation.json'
 assert fresh==json.loads(saved.read_text())
 assert sha(saved)==p['captureProofSHA256'] and sha(capture_path)==p['captureSHA256']
 assert p['nativeDriverProbePassed'] and p['negativeControl']==control
 assert fresh['passed']==p['postDriverDMACapturePassed']==p['passed']==(not control)
 assert p['boot']['stoppedOnPrivateCompletion'] and not p['boot']['fatalReported'] and not p['boot']['stoppedAfterDeadline']
 assert p['boot']['romSha256']==proof['boot']['romSha256']
 if control:
  assert p['controlValidationPassed'] and p['negativeControlDetected']
  reasons={e['reason'] for e in fresh['errors']}
  assert {'wrong half/frame interrupt','DMA reused half without native refill'}<=reasons
 results.append(dict(control=control,playbackPassed=fresh['passed'],nativeRenders=fresh['nativeRenders'],dmaReads=fresh['dmaReads'],nonzeroReads=fresh['nonzeroReads'],records=fresh['records'],captureSHA256=fresh['captureSHA256'],nativeProofSHA256=sha(directory/'native-validation.json')))
report=dict(passed=True,producerSHA256=sha(Path(__file__)),originalROMUnchanged=True,otherHostsUnchanged=True,originalARMInterruptCases=10,encryptedPacketsVerified=36,signedSamplesVerified=sample_count,productionDeadlinesChanged=False,postDriverMemoryHandoffVerified=True,negativeControlDetected=True,runs=results,physicalPhoneTested=False,physicalCarTested=False,RTSPAudioNegotiated=False,audioFullFeatureComplete=False,scope='Every DMA snapshot equals the latest original-driver rendered half; each reused half has a fresh native render. Wrong-IRQ control fails despite successful wave callbacks. Does not establish physical DAC output, resampler waveform accuracy, negotiated RTSP/UDP audio, MFi acceptance or factory audio ownership.')
(BUILD/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
