"""Actual standalone resident EXE + configuration + USB enrollment/reconnects."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
base=(HERE/'tests/run_service_receiver_native.py').read_text()
exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
original_driver,original_probe=migrate_driver,migrate_probe

def migrate_driver(here,expand,pin,helpers):
 s=original_driver(here,expand,pin,helpers)
 production='\n'.join(expand(here/n) for n in ['host-config.c','host-binding.c','ce-receiver-config.c'])
 anchor='typedef uint32_t U32;';assert s.count(anchor)==1
 s=s.replace(anchor,production+'\nstatic CP_CE_HOST_BINDING host_binding;static CP_HOST_CONFIG host_configuration;\n'+anchor)
 old='cp_ce_store_init(&store_files,L("\\\\DiskB"))';assert s.count(old)==1
 s=s.replace('cp_store_stop(&pair_store);if(cp_ce_store_close', '''cp_store_stop(&pair_store);{U32 at=GetTickCount();do{r=cp_ce_receiver_config(&app_backend,&host_binding,&host_configuration,GetTickCount());while(cp_ce_host_binding_close(&host_binding))Sleep(20);if(r==CP_APP_BUSY){while(cp_service_backend_retire(&app_backend,GetTickCount())==CP_APP_BUSY)Sleep(20);Sleep(20);}}while(r==CP_APP_BUSY&&GetTickCount()-at<3000);if(r)return 0;}if(cp_ce_store_close''',1)
 s=s.replace(old,'cp_ce_store_init(&store_files,host_configuration.store_directory)')
 old='if(epoch==1){if(r!=CP_STORE_MISSING||cp_store_provision(&pair_store,cp_ce_store_read,cp_ce_store_write,&store_files,fixture_store_random))return 0;}else if(r)return 0;'
 assert s.count(old)==1;s=s.replace(old,'cp_crypto_wipe(&host_configuration,sizeof host_configuration);if(r)return 0;')
 start=s.index('start=GetTickCount();do{r=cp_service_backend_open(');end=s.index('\n fixture_zero(&ncm',start)
 s=s[:start]+'''start=GetTickCount();do{r=cp_service_backend_activate(&app_backend,epoch,pair_store.count,GetTickCount());if(r==CP_APP_BUSY)Sleep(20);}while(r==CP_APP_BUSY&&GetTickCount()-start<3000);if(r||!app_capture(1)){closed[24]=21;goto finish;}app_record[17]=store_random_calls==0;'''+s[end:]
 # Descriptor and copied configuration are retired even on a failed load.
 anchor='closed[0]=0x43575a41;';assert s.count(anchor)==1
 s=s.replace(anchor,'while(cp_ce_host_binding_close(&host_binding))Sleep(20);cp_crypto_wipe(&host_configuration,sizeof host_configuration);'+anchor)
 assert 'cp_store_provision(&pair_store' not in s
 return s

def migrate_probe(s,here,expand):
 def replacement(p):return expand(here/'tests/ce-host-usb-probe.c') if p.name=='ce-resident-usb-probe.c' else expand(p)
 s=original_probe(s,here,replacement)
 s=s.replace('typedef uint32_t U32;','typedef uint32_t U32;static U32 resident_session;',1)
 s=s.replace('m->session==72','m->session==resident_session').replace('m->command_session=72','m->command_session=resident_session')
 s=s.replace('ui_value(249)!=72','ui_value(249)!=resident_session').replace('ui_wait(249,72,','ui_wait(249,resident_session,')
 return s

source=source.replace("BUILD=HERE/'build/service-receiver-native-tests'","BUILD=HERE/'build/host-usb-native-tests'")
source=source.replace("('service-receiver-'+str(time.time_ns()))","('host-usb-'+str(time.time_ns()))")
source=source.replace("'service-receiver-native-host'","'host-usb-native-host'").replace("tag='service-receiver'","tag='host-usb'").replace('azera-service-receiver-boot.log','azera-host-usb-boot.log')
anchor="make(migrate_driver(HERE,expand,pin,helpers)";assert source.count(anchor)==1
stage="""host_build=checked(HERE/'build/service-host/build.json');binding_arm=checked(HERE/'build/host-binding-tests/validation.json');assert binding_arm['groups']==8
(share/'private-identity').mkdir()
for item in host_build['executables']:
 src=HERE/'build/service-host'/item['file'];assert sha(src)==item['sha256'];shutil.copyfile(src,share/item['file']);pin(src);pin(share/item['file'])
pin(HERE/'tests/run_service_receiver_native.py')
"""
source=source.replace(anchor,stage+anchor)
source=source.replace('record[12]==1 and record[14]==72 and not any(record[15:])','record[12]==1 and record[14]!=0 and not any(record[15:17]) and record[17]==1 and not any(record[18:])')
source=source.replace('epoch,enrolled,2 if enrolled else 0','epoch,0,2 if enrolled else 0')
source=source.replace('1,2 if enrolled else 0,enrolled,enrolled,0,0,0,0,0,0,0,0];passed','1,0,0,enrolled,0,0,0,0,0,0,0,0];passed')
source=source.replace("(share/('carplay-'+s+'.db'))","(share/'private-identity'/('carplay-'+s+'.db'))")
source=source.replace("resident[7:12]==[72,1,3,0,1]","resident[7]!=0 and resident[8:12]==[1,3,0,1]")
source=source.replace('not any(resident[13:])','resident[13]==1 and not any(resident[14:]) and all(r[14]==resident[7] for r in app_records)')
anchor="shutil.copyfile(log,fixture/'boot.log');";assert source.count(anchor)==1
source=source.replace(anchor,"""root_store_absent=not any((share/f'carplay-{x}.db').exists() for x in ['a','b']);passed=passed and root_store_absent;report['passed']=bool(passed);report['standaloneServiceWithUSBTested']=bool(passed);report['configuredPrivateStoreTested']=bool(store_matches and root_store_absent);report['USBDriverProvisionedIdentity']=False;report['hostExecutables']=host_build['executables'];report['scope']='Actual standalone resident service EXE, session-bound configuration handoff, UI Pair before USB attachment, one SRP enrollment and two loaded-trust reconnects through native CE USB/NCM/RTSP. Explicit fixture identity seeding, private USB host/ROM and synthetic MFi provider; no real accessory authentication, media or physical phone.'
"""+anchor)
exec(compile(source,str(Path(__file__)),'exec'))
