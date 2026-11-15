"""Independently audit startup modes/RECORD and the full USB navigation fixture."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
base=(HERE/'verify-usb-navigation.py').read_text();exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
source=source.replace('build/usb-navigation-tests','build/usb-startup-tests').replace('from projection_native_vectors import profile','from startup_native_vectors import profile')
source=source.replace("proof['nativeRTSPRequests']==34","proof['nativeRTSPRequests']==37").replace("vm['requests']==34","vm['requests']==37").replace("vm['encryptedRequests']==19","vm['encryptedRequests']==22").replace("proof['encryptedRTSPRequests']==19","proof['encryptedRTSPRequests']==22").replace('requests=34,options=6','requests=37,options=6').replace('encryptedRequests=19,','encryptedRequests=22,').replace('encryptedRTSPRequests=19','encryptedRTSPRequests=22').replace('RTSPRequests=34','RTSPRequests=37').replace('initialSetups=3,fullTeardowns=2','initialSetups=3,recordRequests=3,fullTeardowns=2')
source=source.replace('len(expected_body)==888 and plistlib.loads(expected_body)==PROFILE','plistlib.loads(expected_body)==PROFILE')
source=source.replace("['audioFormats','audioLatencies','hevcInfo','modes','extendedFeatures']","['audioFormats','audioLatencies','hevcInfo','extendedFeatures']")
extra=r'''
assert proof['nativeUSBRecordTested'] and proof['initialScreenModesTested']
assert PROFILE['modes']==dict(resources=[dict(resourceID=1,transferType=1,transferPriority=100,takeConstraint=100,borrowConstraint=100,unborrowConstraint=100)])
p=HERE/'build/record-tests/validation.json';j=json.loads(p.read_text());assert j['passed'] and j['groups']==7 and j['lastReplyByteCommitVerified'] and j['recordDoesNotGrantResources'] and j['contextBytes']==203744
for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n
assert sha(p.parent/'harness.elf')==j['armSHA256'] and sha(p)==proof['recordARMProofSHA256']
assert vm['recordRequests']==3
for epoch,item in enumerate(vm['epochs'],1):
 seq=item['recordSeq'];q=(share/f'channel-request-{epoch}-{seq}.bin').read_bytes();r=(share/f'channel-expected-{epoch}-{seq}.bin').read_bytes()
 line,fields,body=message(q);assert line==b'RECORD rtsp://headunit/session RTSP/1.0' and not body and int(fields[b'cseq'])==seq
 line,fields,body=message(r);assert line==b'RTSP/1.0 200 OK' and not body and int(fields[b'cseq'])==seq and b'content-type' not in fields
 r=raw(f'usb-startup-state-{epoch}.bin');assert r==proof['startupRecords'][epoch-1] and r[:8]==[0x53545a41,1,epoch,1,6+int(epoch==3),int(epoch==3),0,1] and not any(r[8:])
assert 'advertised_projection={7,15,' in receiver_source
assert 'if(!cp_session_setup_recorded(&session))return 0;startup_record[3]=1;' in receiver_source
assert 'if(!cp_session_setup_recorded(&session))return 1;' in receiver_source
peer=(fixture/'linux-enrollment-peer.py').read_text()
assert "encrypted_send(meta['recordSeq'],3);response(meta['recordSeq'],True);encrypted_send(meta['screenSetupSeq'],4)" in peer
assert "assert info['modes']==dict(resources=[dict(resourceID=1,transferType=1,transferPriority=100,takeConstraint=100,borrowConstraint=100,unborrowConstraint=100)])" in peer
'''
anchor='report=dict(passed=True,';assert source.count(anchor)==1;source=source.replace(anchor,extra+'\n'+anchor)
source=source.replace("(BUILD/'checkpoint.json').write_text","report.update(nativeUSBRecordTested=True,initialScreenModesTested=True,authenticatedRecordRequestsVerified=3,recordDoesNotGrantResources=True,recordARMProofSHA256=sha(HERE/'build/record-tests/validation.json'))\n(BUILD/'checkpoint.json').write_text")
exec(compile(source,str(Path(__file__)),'exec'))
