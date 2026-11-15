"""Verify separate native UI/receiver identity, lease release and event ciphertext."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
source=(HERE/'verify-event-service.py').read_text().replace('build/event-service-native-tests','build/projection-cross-native-tests')
old="[dict(type='hidSendReport',uuid='2a2a2a2a',hidReport=bytes(range(1,9))),dict(type='setNightMode',params=dict(nightMode=False)),dict(type='setNightMode',params=dict(nightMode=True))]";assert source.count(old)==1
source=source.replace(old,"[dict(type='hidSendReport',uuid='2a2a2a2a',hidReport=bytes([0,down])+struct.pack('<HH',x,y)+bytes([1,0,0,0,0,0])) for x,y,down in [(0,0,1),(800,480,0),(401,241,1),(401,241,0)]]")
source=source.replace('[0x45565a41,1,1,3,21,1,3,3,2,2,1,0,2,1,404,200,1,1,259432,70792,1,1,1,0,3,0,0,0,0,0,0,0]','[0x45565a41,1,1,3,21,2,4,4,2,2,1,0,2,1,404,200,1,1,259432,70792,1,1,1,0,4,0,0,0,0,0,0,0]')
source=source.replace('[(1,1),(2,2),(3,5)]','[(1,1),(2,2),(3,5),(4,6)]').replace("len(list(share.glob('service-output-*.wire')))==5","len(list(share.glob('service-output-*.wire')))==6").replace('typedHIDAndNightCommands=3','typedTouchCommands=4')
anchor='report=dict(passed=True,';assert source.count(anchor)==1
checks="""for name,groups,size_key,size in [('touch-input',8,'contextBytes',344),('projection-input',10,'sharedBytes',480),('projection-client',6,'contextBytes',64)]:
 p=HERE/'build'/f'{name}-tests/validation.json';j=json.loads(p.read_text());assert j['passed'] and j['compiledARM'] and j['groups']==groups and j[size_key]==size
 for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n
 assert sha(p.parent/'harness.elf')==j['armSHA256'];arms[name]=sha(p)
cross=list(struct.unpack('<32I',(share/'cross-input-info.bin').read_bytes()));ui=list(struct.unpack('<32I',(share/'cross-ui-info.bin').read_bytes()));assert cross==proof['crossInputResults'] and ui==proof['uiClientResults']
assert cross[:3]==[0x43585a41,1,1] and cross[3] and cross[4] and cross[3]!=cross[4] and cross[5]==1 and cross[6]>=5 and cross[7:11]==[480,376,52,1] and cross[11]>=1000 and cross[12:14]==[4,0] and cross[14:23]==[0,1,1,1,1,1,1,1,1] and cross[23:32]==[3,2,0,1,1,1,0,64,1]
assert ui[:3]==[0x43555a41,1,1] and ui[3]==cross[4] and ui[4:24]==[900,71,1,3,2,1,1,1,3,1,1,88,3,1,64,1,1,1,1,0] and ui[24]>0 and ui[25:27]==[1,1] and not any(ui[27:])
assert proof['nativeCEWindowMessagesTested'] and proof['nativeNamedInputMappingTested'] and proof['actualCrossProcessMappingTested'] and proof['vanishedUILeaseReleased']
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
available={e.name for e in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if e.name}
ui_exe=share/'AzeraProjectionInputUI.exe';ui_pe=pefile.PE(str(ui_exe));imports={i.name for d in ui_pe.DIRECTORY_ENTRY_IMPORT for i in d.imports};assert all(d.dll.lower()==b'coredll.dll' and all(i.name in available for i in d.imports) for d in ui_pe.DIRECTORY_ENTRY_IMPORT)
assert {b'CreateFileMappingW',b'MapViewOfFile',b'CreateMutexW',b'ReleaseMutex',b'SendMessageW',b'GetWindowThreadProcessId',b'ExitThread'}<=imports
receiver=(Path(proof['run'])/'collector.c').read_text();frontend=(Path(proof['run'])/'ui-process/collector.c').read_text();assert 'SendMessageW' not in receiver and 'cp_ce_projection_message' not in receiver and 'cp_touch_input_step' not in frontend and 'cp_event_service_' not in frontend
assert 'cp_ce_projection_close(&client' in frontend and 'client.active=0;ExitThread(0)' in frontend and 'age>=1000' in receiver
"""
source=source.replace(anchor,checks+'\n'+anchor)
source=source.replace("(path.parent/'checkpoint.json').write_text","report.update(actualCrossProcessMappingTested=True,receiverPID=cross[3],uiPID=ui[3],separateProcessIDsVerified=True,realCEWindowInputTested=True,vanishedClientReleaseDelayMS=cross[11],UIClientGracefulCloseTested=True,UIClientVanishWithoutLeaveTested=True,releaseAfterLeaseExpiryVerified=True,unansweredCommandsErased=2,sharedInputBytes=480,frontendClientBytes=64,UIExecutableSHA256=sha(ui_exe),UIOriginalROMImportsVerified=True,receiverDoesNotInjectUIReports=True,normalProjectionUIWired=False)\n(path.parent/'checkpoint.json').write_text")
exec(compile(source,str(Path(__file__)),'exec'))
