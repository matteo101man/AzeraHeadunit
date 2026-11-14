"""Run existing full engine probe with opt-in, separate read-only diagnostic host.
This preserves normal host and normal native report names. No pass is inferred
from a trace hit; the underlying probe retains its original completion gate.
"""
from pathlib import Path
import hashlib,json,os,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(HERE));import native_host
original_prepare=native_host.prepare
trace_host=ROOT/'analysis/emulator-tools/speech-trace-host'
def diagnostic_prepare(boot,name):
 info=original_prepare(boot,name)
 boot.HOST=trace_host;boot.DEVICE=trace_host/'devices/azera-test'
 info.update(host=str(trace_host),speechTraceOptIn=True,diagnosticWrapperSHA256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest())
 return info
native_host.prepare=diagnostic_prepare
normal_host=ROOT/'analysis/emulator-tools/cerf-source/build/Release/Win32/cerf.exe'
digest=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
normal_hash=digest(normal_host)
trace_source=ROOT/'analysis/emulator-tools/cerf-source/cerf/socs/omap3530/azera_speech_trace.h'
trace_source_hash=digest(trace_source)
prior_flag=os.environ.get('CERF_AZERA_SPEECH_TRACE')
os.environ['CERF_AZERA_SPEECH_TRACE']='1'
source=HERE/'run-speech-engine-native.py';code=source.read_text()
code=code.replace("'speech-engine-native-validation.json'","'speech-engine-trace-validation.json'").replace("'speech-engine-native-console.txt'","'speech-engine-trace-console.txt'").replace("'speech-engine-native-runs'","'speech-engine-trace-runs'")
exit_code=0
try:
 exec(compile(code,str(source),'exec'),{'__file__':str(source),'__name__':'__main__'})
except SystemExit as error:
 exit_code=error.code
finally:
 if prior_flag is None:os.environ.pop('CERF_AZERA_SPEECH_TRACE',None)
 else:os.environ['CERF_AZERA_SPEECH_TRACE']=prior_flag
report_file=HERE.parent/'GMarket-replacement-v1-candidate/speech-engine-trace-validation.json'
report=json.loads(report_file.read_text())
report['diagnosticSourceSHA256']=trace_source_hash
report['traceRegistrationSHA256']=digest(trace_source.with_name('azera_controller_trace.h'))
report['diagnosticBuildScriptSHA256']=digest(ROOT/'analysis/emulator-tools/build-speech-trace-cerf.ps1')
report['diagnosticWrapperSHA256']=digest(Path(__file__))
report['diagnosticSourceStable']=digest(trace_source)==trace_source_hash
report['normalHostUnchanged']=digest(normal_host)==normal_hash
log=HERE.parent/'GMarket-replacement-v1-candidate/speech-engine-trace-console.txt'
report['boundedSpeechTraceLines']=[line for line in log.read_text(errors='replace').splitlines() if 'Azera speech error-site' in line]
from elftools.elf.elffile import ELFFile
import re
with (HERE/'build/speech-engine-test/collector.elf').open('rb') as f:
 symbols=ELFFile(f).get_section_by_name('.symtab')
 addresses={symbol['st_value']:symbol.name for symbol in symbols.iter_symbols() if symbol.name=='gm_speech_input_open'}
matched=[]
for line in report['boundedSpeechTraceLines']:
 match=re.search(r'offset=00021590 .*r0=00000001 .*r10=([0-9A-F]+)',line)
 if match and int(match.group(1),16) in addresses:matched.append(addresses[int(match.group(1),16)])
report['attributedCallback']=matched[0] if matched else None
report['probeElfSHA256']=digest(HERE/'build/speech-engine-test/collector.elf')
report_file.write_text(json.dumps(report,indent=2)+'\n')
assert report['normalHostUnchanged'] and report['diagnosticSourceStable']
print(json.dumps({'traceHits':len(report['boundedSpeechTraceLines']),'normalHostUnchanged':True},indent=2))
raise SystemExit(exit_code)
