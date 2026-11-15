"""Retain touch wire/window verification and verify the CE named input mapping."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
base=(HERE/'verify-touch-input.py').read_text()
exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
source=source.replace('build/touch-input-native-tests','build/projection-input-native-tests')
anchor='report=dict(passed=True,';assert source.count(anchor)==1
checks="""pi_arm=HERE/'build/projection-input-tests/validation.json';pj=json.loads(pi_arm.read_text());assert pj['passed'] and pj['compiledARM'] and pj['groups']==10 and pj['sharedBytes']==480 and pj['ownerBytes']==376 and pj['workBytes']==52
for n,h in pj['sourceSHA256'].items():assert sha(ROOT/n)==h,n
assert sha(pi_arm.parent/'harness.elf')==pj['armSHA256'];arms['projection-input']=sha(pi_arm)
pi=list(struct.unpack('<16I',(share/'projection-input-info.bin').read_bytes()));assert pi==proof['projectionResults']==[0x49575a41,1,1,1,4,480,376,52,3,1,1,1,1,1,1,0] and proof['nativeNamedInputMappingTested'] and not proof['actualCrossProcessMappingTested']
"""
source=source.replace(anchor,checks+'\n'+anchor)
source=source.replace("(path.parent/'checkpoint.json').write_text","report.update(nativeNamedInputMappingTested=True,twoIndependentlyAcquiredCEViewsTested=True,viewsAliasSameAddress=True,namedMutexUsed=True,backendApplyOutsideMutex=True,inputWorkItems=4,sharedInputBytes=480,inputOwnerBytes=376,inputWorkBytes=52,sharedMappingAndOwnerErased=True,bothViewsAndHandlesRetired=True,actualCrossProcessMappingTested=False,normalProjectionUIWired=False)\n(path.parent/'checkpoint.json').write_text")
exec(compile(source,str(Path(__file__)),'exec'))
