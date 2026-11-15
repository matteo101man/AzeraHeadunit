"""Pin standalone host/configuration and independently verify USB phone traffic."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
base=(HERE/'verify-service-receiver.py').read_text()
exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
source=source.replace("BUILD=HERE/'build/service-receiver-native-tests'","BUILD=HERE/'build/host-usb-native-tests'")
# This run is the current complete USB regression. The enrollment verifier
# supplies its current ARM wire proof only, without claiming an older native run.
source=source.replace("str(HERE/'verify-enrollment-channel.py')],", "str(HERE/'verify-enrollment-channel.py'),'--arm-only'],")
source=source.replace("build/enrollment-channel-tests/checkpoint.json", "build/enrollment-channel-tests/checkpoint-arm.json")

source=source.replace('record[12]==1 and record[14]==72 and not any(record[15:])','record[12]==1 and record[14]!=0 and not any(record[15:17]) and record[17]==1 and not any(record[18:])')
source=source.replace("'cp_service_backend_open(&app_backend'","'cp_ce_receiver_config(&app_backend'")
source=source.replace('resident[7:12]==[72,1,3,0,1]','resident[7]!=0 and resident[8:12]==[1,3,0,1]')
source=source.replace('not any(resident[13:])','resident[13]==1 and not any(resident[14:]) and all(r[14]==resident[7] for r in proof[\'appPolicyRecords\'])')
source=source.replace("arm['groups']==8","arm['groups']==9")
source=source.replace("(share/('carplay-'+slot+'.db'))","(share/'private-identity'/('carplay-'+slot+'.db'))")
source=source.replace('epoch,enrolled,2 if enrolled else 0','epoch,0,2 if enrolled else 0')
source=source.replace('1,2 if enrolled else 0,enrolled,enrolled,0,0,0,0,0,0,0,0];assert','1,0,0,enrolled,0,0,0,0,0,0,0,0];assert')
anchor='report=dict(passed=True,';assert source.count(anchor)==1
checks=r'''
assert proof['standaloneServiceWithUSBTested'] and proof['configuredPrivateStoreTested'] and not proof['USBDriverProvisionedIdentity']
assert not any((share/f'carplay-{x}.db').exists() for x in ['a','b'])
assert 'cp_service_backend_activate(&app_backend' in receiver_source
assert 'cp_ce_store_init(&store_files,host_configuration.store_directory)' in receiver_source
assert 'cp_store_provision(&pair_store' not in receiver_source
assert any('CreateProcessW(' in line and 'AzeraCarPlayService.exe' in line for line in guest.splitlines())
assert any('CreateProcessW(' in line and 'AzeraCarPlayStop.exe' in line for line in guest.splitlines())
assert 'cp_ce_service_worker_start(&resident' not in guest
host_build_path=HERE/'build/service-host/build.json';host_build=json.loads(host_build_path.read_text())
assert host_build['passed'] and host_build['executables']==proof['hostExecutables']
for name,h in host_build['sourceSHA256'].items():assert sha(ROOT/name)==h,name
for item in host_build['executables']:assert sha(share/item['file'])==sha(host_build_path.parent/item['file'])==item['sha256']
binding_path=HERE/'build/host-binding-tests/validation.json';binding=json.loads(binding_path.read_text());assert binding['passed'] and binding['compiledARM'] and binding['groups']==8
for name,h in binding['sourceSHA256'].items():assert sha(ROOT/name)==h,name
assert sha(binding_path.parent/'harness.elf')==binding['armSHA256']
subprocess.run([sys.executable,str(HERE/'verify-service-host.py')],check=True,stdout=subprocess.DEVNULL)
'''
source=source.replace(anchor,checks+'\n'+anchor)
source=source.replace("(BUILD/'checkpoint.json').write_text", "report.update(standaloneServiceWithUSBTested=True,sessionBoundConfigurationTested=True,configuredPrivateStoreTested=True,USBDriverProvisionedIdentity=False,hostExecutables=host_build['executables'],hostBuildReportSHA256=sha(host_build_path),bindingARMProofSHA256=sha(binding_path),standaloneHostCheckpointSHA256=sha(HERE/'build/host-native-tests/checkpoint.json'),baseVerifierSHA256=sha(HERE/'verify-service-receiver.py'))\n(BUILD/'checkpoint.json').write_text")
exec(compile(source,str(Path(__file__)),'exec'))
