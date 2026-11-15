"""Independent encrypted USB Take/Untake plus unmodified phone arbitration audit."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
base=(HERE/'verify-usb-startup.py').read_text();exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
source=source.replace('build/usb-startup-tests','build/usb-permanent-tests').replace('from startup_native_vectors import profile','from startup_native_vectors import profile\nimport resource_oracle as oracle')
anchor="fixture=Path(proof['run']);share=fixture/'share'";assert source.count(anchor)==1
source=source.replace(anchor,anchor+"\nphone_model=json.loads((share/'permanent-model.json').read_text());phone_states=oracle.run(phone_model['lines']);assert phone_states==phone_model['states'];phone_values=dict(initial=phone_states[1],take=phone_states[2],untake=phone_states[3]);assert phone_values==phone_model['values']\n")
old="resource=dict(resourceID=1,transferType=3 if name=='borrow' else 4,borrowID='AzeraNativeUI')\n  if name=='borrow':resource.update(transferPriority=500,unborrowConstraint=500)";assert source.count(old)==1;source=source.replace(old,"resource=oracle.permanent(name=='borrow')['params']['resources'][0]")
source=source.replace("dict(type='modesChanged',params=dict(resources=[dict(resourceID=1,entity=1,permanentEntity=1)]))","phone_values['initial']")
source=source.replace("dict(type='modesChanged',params=dict(resources=[dict(resourceID=1,entity=entity,permanentEntity=1)]))","phone_values['take' if name=='loss' else 'untake']")
source=source.replace('m[7:11]==[1,1,3-op,1]','m[7:11]==[1,1,3-op,3-op]').replace('m[12:17]==[op,0,(epoch-1)*10+8+op,200,op]','m[12:17]==[op,0,(epoch-1)*10+8+op,200,op+2]')
source=source.replace('gm_carplay_screen_request(CP_SC_BORROW)','gm_carplay_screen_request(CP_SC_TAKE)').replace('gm_carplay_screen_request(CP_SC_RETURN)','gm_carplay_screen_request(CP_SC_UNTAKE)')
extra=r'''
assert proof['nativeUSBPermanentTested'] and proof['independentPhoneResourceModel']
model=oracle.build();assert model['commit']==proof['phoneModelCommit']==phone_model['commit'] and sha(HERE/'build/resource-oracle/build.json')==proof['phoneOracleBuildSHA256']
p=HERE/'build/screen-permanent-tests/validation.json';j=json.loads(p.read_text());assert j['passed'] and j['compiledARM'] and j['groups']==7 and j['independentPhoneModel'] and j['sharedBytes']==128 and j['supportedPermanentTransfers']==[1,2]
for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n
assert sha(p.parent/'harness.elf')==j['armSHA256'] and sha(p)==proof['permanentARMProofSHA256'] and j['phoneOracleBuildSHA256']==proof['phoneOracleBuildSHA256']
assert phone_states[0]['params']['resources'][0]['entity']==2 and phone_states[0]['params']['resources'][0]['permanentEntity']==2
assert [(v['params']['resources'][0]['entity'],v['params']['resources'][0]['permanentEntity']) for v in phone_states[1:]]==[(1,1),(2,2),(1,1)]
assert 'cp_screen_permanent(c->resource,w->operation==CP_SC_TAKE,now,&seq)' in receiver_source
assert 'resource[3]=(CP_BP_ENTRY){(const uint8_t*)"takeConstraint",14,{CP_BP_UINT,0,500,0}}' in receiver_source
'''
anchor='report=dict(passed=True,';assert source.count(anchor)==1;source=source.replace(anchor,extra+'\n'+anchor)
source=source.replace("(BUILD/'checkpoint.json').write_text","report.update(nativeUSBPermanentTested=True,permanentTransfersVerified=6,independentPhoneResourceModel=True,phoneModelCommit=model['commit'],phoneOracleBuildSHA256=proof['phoneOracleBuildSHA256'],permanentARMProofSHA256=sha(HERE/'build/screen-permanent-tests/validation.json'),completeFactoryArbitrationImplemented=False)\n(BUILD/'checkpoint.json').write_text")
exec(compile(source,str(Path(__file__)),'exec'))
