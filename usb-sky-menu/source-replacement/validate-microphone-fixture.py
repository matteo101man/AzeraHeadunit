"""Reuse the exact guarded ADC harness against the isolated square-wave method.
The original zero-fixture validator and its reports remain unchanged.
"""
from pathlib import Path
import hashlib,json
HERE=Path(__file__).resolve().parent
base=HERE/'validate-pcm-in-fixture.py';code=base.read_text()
changes={
 "cerf-source/cerf/socs/omap3530/omap3530_sdma_base.cpp":"microphone-source/cerf/socs/omap3530/omap3530_sdma_base.cpp",
 "BUILD = HERE / 'build/pcm-in-fixture-tests'":"BUILD = HERE / 'build/microphone-fixture-tests'",
 'int main(){Omap3530SdmaBase s;':'static unsigned pattern(unsigned i){return i%2 ? ((i%0x2080)/128)%2 ? 0xE0 : 0x20 : 0;}\nint main(){Omap3530SdmaBase s;',
 '(i<0x2080?0:0xA5)':'(i<0x2080?pattern(i):0xA5)',
 's.emu_.mem.bytes[32+i]==0);':'s.emu_.mem.bytes[32+i]==pattern(i));',
 "HERE.parent / 'GMarket-replacement-v1-candidate/pcm-in-fixture-guard-validation.json'":"BUILD / 'validation.json'",
 'Actual host ADC fixture method:':'Actual isolated square-wave ADC fixture method:',
}
for old,new in changes.items():
 assert code.count(old)==1,old
 code=code.replace(old,new)
exec(compile(code,str(base),'exec'),{'__file__':str(Path(__file__)),'__name__':'__main__'})
report=HERE/'build/microphone-fixture-tests/validation.json';value=json.loads(report.read_text())
value['baseHarnessSHA256']=hashlib.sha256(base.read_bytes()).hexdigest()
report.write_text(json.dumps(value,indent=2)+'\n')
