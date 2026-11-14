"""Verify resident authority, pre-USB touch Pair and the actual USB protocol."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
base=(HERE/'verify-app-receiver.py').read_text();exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
source=source.replace("BUILD=HERE/'build/app-receiver-tests'","BUILD=HERE/'build/service-receiver-native-tests'")
source=source.replace('(record[6]>1 if epoch==1 else record[6]==0)','record[6]>1')
source=source.replace('not any(record[12:])','record[12]==1 and record[14]==72 and not any(record[15:])')
source=source.replace("'cp_app_channel_bind(&app_binding'","'cp_service_channel_bind(&app_binding'")
source=source.replace("assert 'epoch==1&&app_policy.last_sequence<2' in receiver_source","assert 'cp_service_backend_open(&app_backend' in receiver_source and 'cp_ce_app_open(&app_publisher' not in receiver_source")
source=source.replace('verifiedAndDisconnectedUIAcrossThreeEpochs','verifiedAndWaitingUIAcrossThreeEpochs')
anchor='report=dict(passed=True,';assert source.count(anchor)==1
checks=r'''
assert proof['residentServiceUSBReceiverIntegrated'] and proof['pairingBeforeUSBAttachVerified'] and proof['backendLeaseRetiredAfterUSBHandles']
assert proof['appRunnerSHA256']==sha(HERE/'tests/run_app_receiver_native.py')
resident=list(struct.unpack('<16I',(share/'resident-info.bin').read_bytes()))
assert resident==proof['ResidentResults'] and resident[:7]==[0x53555a41,1,1,1,1,1,1]
assert resident[7:12]==[72,1,3,0,1] and resident[12] and not any(resident[13:])
assert proof['appPolicyRecords'][0][13]==resident[12]
assert proof['appPolicyRecords'][1][13]==proof['appPolicyRecords'][2][13]==0
assert 'if(!ui_start()||!resident_start())' in guest
assert guest.index('info[19]=ui_pair()')<guest.index('if(!prepare(epoch)||!command(epoch*2-1,11))')
assert 'resident_snapshot(1)' in guest and 'resident_end();write' in guest
done=receiver_source[receiver_source.index('static void done(CP_CE_OWNER'):receiver_source.index('int DllEntry(')]
assert 'app_record[12]=closed[14]&&closed[15]&&closed[16]&&closed[17]&&closed[28]&&closed[29]' in done
assert done.index('app_record[12]=')<done.index('cp_service_backend_retire')
arm_path=HERE/'build/service-receiver-tests/validation.json';arm=json.loads(arm_path.read_text())
assert arm['passed'] and arm['compiledARM'] and arm['groups']==8 and arm['residentRTSPAdmissionIntegrated']
for name,digest in arm['sourceSHA256'].items():assert sha(ROOT/name)==digest,name
assert sha(arm_path.parent/'harness.elf')==arm['armSHA256']
assert sha(arm_path.parent/'wire.bin')==arm['wireSHA256'] and (arm_path.parent/'wire.bin').read_bytes()==(HERE/'build/enrollment-channel-tests/wire.bin').read_bytes()
subprocess.run([sys.executable,str(HERE/'verify-service-state.py')],check=True,stdout=subprocess.DEVNULL)
'''
source=source.replace(anchor,checks+'\n'+anchor)
source=source.replace("(BUILD/'checkpoint.json').write_text", "report.update(residentServiceUSBReceiverIntegrated=True,pairingBeforeUSBAttachVerified=True,originalPairingDeadlinePreservedOnUSB=True,backendLeaseRetiredAfterUSBHandles=True,residentServiceSessionRetainedAcrossThreeUSBLeases=True,serviceReceiverARMProofSHA256=sha(arm_path),serviceStateCheckpointSHA256=sha(HERE/'build/service-native-tests/checkpoint.json'),productionStartupIntegrated=False)\n(BUILD/'checkpoint.json').write_text")
exec(compile(source,str(Path(__file__)),'exec'))
