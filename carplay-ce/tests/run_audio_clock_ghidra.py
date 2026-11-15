"""Re-export clock metadata from the existing audio project without saving changes."""
from pathlib import Path
import hashlib,json,os,subprocess
ROOT=Path(__file__).resolve().parents[2];OUT=ROOT/'carplay-ce/build/audio-clock-tests';OUT.mkdir(parents=True,exist_ok=True)
tool=ROOT/'analysis/bluetooth-re/tools/ghidra_12.1.4_PUBLIC/support/analyzeHeadless.bat';driver=ROOT/'analysis/firmware/os-extracted/fs/Windows/saf7730wav.dll';script=ROOT/'carplay-ce/tests/InspectAudioClock.java';sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();before=sha(driver)
assert before=='ebbe4d73617c054eb06705bfcace52f4a4a4d3c09690093019ea6818b0cbd33a' and tool.exists()
env=os.environ.copy();env['JAVA_HOME']='C:/Program Files/Microsoft/jdk-21.0.12.101-hotspot';env['GHIDRA_HEADLESS_MAXMEM']='2G'
cmd=[str(tool),str(ROOT/'analysis/internal-audio/projects'),'AzeraInternalAudio','-process','saf7730wav.dll','-noanalysis','-readOnly','-scriptPath',str(script.parent),'-postScript',script.name,str(OUT/'ghidra-metadata.json'),str(driver),'-max-cpu','1']
(OUT/'ghidra-metadata.json').unlink(missing_ok=True)
with (OUT/'ghidra.log').open('wb') as log:r=subprocess.run(cmd,env=env,stdout=log,stderr=subprocess.STDOUT)
assert (OUT/'ghidra-metadata.json').is_file() and b'Read-only audio clock metadata exported' in (OUT/'ghidra.log').read_bytes()
metadata=json.loads((OUT/'ghidra-metadata.json').read_text());assert not r.returncode and sha(driver)==before==metadata['driverSHA256'] and metadata['readOnlyProject'] and all(f['decompileCompleted'] for f in metadata['functions'])
report=dict(passed=True,driverUnchanged=True,readOnlyProject=True,metadataSHA256=sha(OUT/'ghidra-metadata.json'),sourceSHA256={str(p.relative_to(ROOT)):sha(p) for p in [Path(__file__),script,driver,tool]},command=cmd)
(OUT/'ghidra-validation.json').write_text(json.dumps(report,indent=2)+'\n');print('Read-only Ghidra clock inspection passed')
