"""Retain complete USB/video/HID audit; verify native screen ownership handoff."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
base=(HERE/'verify-usb-hid-mode.py').read_text();exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
source=source.replace('build/usb-hid-mode-tests','build/usb-screen-focus-tests')
source=source.replace('CP_EVENT_SERVICE_CONFIG cfg={phone_mode_request,usb_service_response,0}','CP_EVENT_SERVICE_CONFIG cfg={focus_request,usb_service_response,0}')
source=source.replace("dict(type='labEvent',value=1) if i==1", "dict(type='modesChanged',params=dict(resources=[dict(resourceID=1,entity=1,permanentEntity=1)])) if i==1")
source=source.replace('([(3,12)] if live else [])','([(3,14)] if live else [])')
source=source.replace('record=ordinal+4;','record=ordinal+4+(1 if ordinal==6 else 2 if ordinal==7 else 0);')
source=source.replace("assert ack_plain==(share/f'usb-touch-reply-{epoch}-{ordinal}.bin').read_bytes()", "assert ack_plain==(share/f'usb-touch-reply-{epoch}-{ordinal}.bin').read_bytes()+((share/'usb-focus-loss.request').read_bytes() if ordinal==5 else (share/'usb-focus-restore.request').read_bytes() if ordinal==6 else b'')")
source=source.replace('a,f,b=message(ack_plain);','a,f,b=message(ack_plain[:len((share/f\'usb-touch-reply-{epoch}-{ordinal}.bin\').read_bytes())]);')
anchor=' assert at==len(wire)';assert source.count(anchor)==1
extra=r'''
 for name,record in [('loss',10),('restore',12)]:
  out=(share/f'usb-service-output-{epoch}-{record}.wire').read_bytes();outbound+=len(out);plain=event_decrypt(ew,out,record-1)
  assert plain==(share/f'usb-focus-{name}.reply').read_bytes() and (share/f'usb-event-observed-{epoch}-{record}.wire').read_bytes()==out
  line,fields,body=message(plain);assert line==b'RTSP/1.0 200 OK' and not body and int(fields[b'cseq'])==9001+int(name=='restore')
'''
source=source.replace(anchor,extra+'\n'+anchor).replace('==10+2*live and r[9]==outbound','==12+2*live and r[9]==outbound')
source=source.replace('epoch<=u[7]<=epoch*2','epoch<=u[7]<=epoch*3')
checks=r'''
assert proof['nativeUSBScreenFocusTested'] and proof['screenOwnershipLossAllUpVerified'] and not proof['focusLossAllUpVerified']
for name,groups in [('screen-resource',7),('projection-focus',6)]:
 p=HERE/'build'/f'{name}-tests/validation.json';j=json.loads(p.read_text());assert j['passed'] and j['compiledARM'] and j['groups']==groups
 for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n
 assert sha(p.parent/'harness.elf')==j['armSHA256']
for epoch in [1,2,3]:
 r=raw(f'usb-screen-focus-state-{epoch}.bin');assert r==proof['screenFocusRecords'][epoch-1]
 assert r[:7]==[0x46525a41,1,epoch,1,3,3,1] and r[7:13]==[1]*6 and r[13]==0 and r[14]>=1 and r[15]==5 and r[16:18]==[1,1] and r[18]==0 and r[19:21]==[1,0] and not any(r[21:])
 withdrawn=(share/f'usb-focus-withdrawn-{epoch}.bin').read_bytes();assert withdrawn==struct.pack('<7I',0x46555a41,1,epoch,0,0,0,20)
 assert (share/f'usb-focus-restored-{epoch}.bin').read_bytes()==b'restored'
 for i,name,entity in [(2,'loss',2),(3,'restore',1)]:
  raw_request=(share/f'usb-focus-request-{epoch}-{i}.bin').read_bytes();assert raw_request==(share/f'usb-focus-{name}.request').read_bytes()
  line,fields,body=message(raw_request);assert line==b'POST /command RTSP/1.0' and int(fields[b'cseq'])==8999+i
  assert plistlib.loads(body)==dict(type='modesChanged',params=dict(resources=[dict(resourceID=1,entity=entity,permanentEntity=1)]))
assert 'cp_projection_focus_pause(&main_projection,main_input_view' in receiver_source and 'cp_projection_focus_release(&main_projection)' in receiver_source
assert 'if(!focus_video_fresh)return 2;' in receiver_source and 'cp_projection_focus_resume(&main_projection,main_input_view' in receiver_source
assert 'focus_ui_withdrawn(e)' in guest and 'cp_ce_frame_writer_close(&main_writer)' in receiver_source
'''
anchor='report=dict(passed=True,';assert source.count(anchor)==1;source=source.replace(anchor,checks+'\n'+anchor)
source=source.replace("(BUILD/'checkpoint.json').write_text", "report.update(nativeUSBScreenFocusTested=True,screenOwnershipLossAllUpVerified=True,focusLossAllUpVerified=False,resourceCyclesVerified=3,actualUIWithdrawnOnResourceLoss=True,inputResumedWithFreshVideo=True,staleFocusWorkARMVerified=True,screenResourceARMProofSHA256=sha(HERE/'build/screen-resource-tests/validation.json'),projectionFocusARMProofSHA256=sha(HERE/'build/projection-focus-tests/validation.json'))\n(BUILD/'checkpoint.json').write_text")
exec(compile(source,str(Path(__file__)),'exec'))
