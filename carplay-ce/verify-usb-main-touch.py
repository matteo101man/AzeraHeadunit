"""Retain the full USB proof and verify actual window-originated HID reports."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
base=(HERE/'verify-usb-main-video.py').read_text();exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
source=source.replace('build/usb-main-video-tests','build/usb-main-touch-tests')
old=(HERE/'tests/usb_event_service_checks.py').read_text();assert source.count(old)==1
checks=old.replace("and not proof['nativeUIInputRouted']","and proof['nativeUIInputRouted']").replace('r[10]==4+live','r[10]==10+2*live').replace('[5*live,live]','[12*live,live]').replace('[21*live,live,2+live,2+live,2,2,1]','[21*live,live,8+2*live,8+2*live,2,2,1]').replace('[epoch*2,epoch*2-1,404,200,1,1,259432,70792]','[(epoch-1)*8+2,(epoch-1)*8+1,404,200,1,1,259432,70792]').replace('[live,live,21*live,0,epoch*2+live]','[live,live,21*live,0,epoch*8+2*live]')
checks=checks.replace('([(3,5)] if live else [])','([(3,12)] if live else [])').replace('str((epoch-1)*2+ordinal).encode()','str((epoch-1)*8+ordinal if ordinal<3 else 26).encode()').replace('str((epoch-1)*2+i).encode()','str((epoch-1)*8+i).encode()')
checks=checks.replace("event_decrypt(er,held,4)","event_decrypt(er,held,11)")
anchor=' assert at==len(wire)';assert checks.count(anchor)==1
extra=r'''
 expected_hid=[(67,53,1),(467,254,1),(800,480,1),(401,480,0),(267,160,1),(267,160,0)]+([(334,187,1)] if live else [])
 oracle_path=HERE/'build/touch-input-tests/oracle.exe'
 touch_arm=json.loads((HERE/'build/touch-input-tests/validation.json').read_text());assert sha(oracle_path)==touch_arm['sourceSHA256'][str(oracle_path.relative_to(ROOT))]
 device_run=subprocess.run([str(oracle_path)],input=b'device 800 480 azera-main\n',capture_output=True);assert not device_run.returncode
 descriptor=plistlib.loads(bytes.fromhex(device_run.stdout.decode().strip()))['hidDescriptor'];assert len(descriptor)==109 and (share/f'usb-main-hid-descriptor-{epoch}.bin').read_bytes()==descriptor
 inbound_touch=0
 for ordinal,(x,y,down) in enumerate(expected_hid,1):
  record=ordinal+4;out=(share/f'usb-service-output-{epoch}-{record}.wire').read_bytes();outbound+=len(out);plain=event_decrypt(ew,out,record-1);line,fields,body=message(plain)
  seq=(epoch-1)*8+2+ordinal;assert line==b'POST /command RTSP/1.0' and int(fields[b'cseq'])==seq
  ref=subprocess.run([str(oracle_path)],input=f'report {x} {y} {down}\n'.encode(),capture_output=True);assert not ref.returncode;hid=bytes.fromhex(ref.stdout.decode().strip());assert len(hid)==12
  assert plistlib.loads(body)==dict(type='hidSendReport',uuid='2a2a2a2a',hidReport=hid) and plain==(share/f'usb-touch-command-{epoch}-{ordinal}.expected').read_bytes()
  ack=(share/f'usb-touch-phone-reply-{epoch}-{ordinal}.wire').read_bytes();inbound_touch+=len(ack);ack_plain=event_decrypt(er,ack,ordinal+3);assert ack_plain==(share/f'usb-touch-reply-{epoch}-{ordinal}.bin').read_bytes()
  a,f,b=message(ack_plain);assert a==b'RTSP/1.0 200 OK' and int(f[b'cseq'])==seq and not b
  assert (share/f'usb-touch-phone-ack-{epoch}-{ordinal}.bin').read_bytes()==struct.pack('<I',seq)
  assert (share/f'usb-event-observed-{epoch}-{record}.wire').read_bytes()==out
'''
checks=checks.replace(anchor,extra+'\n'+anchor).replace('==4+live and r[9]==outbound','==10+2*live and r[9]==outbound').replace('r[8]==len(wire)+len(held)','r[8]==len(wire)+inbound_touch+len(held)').replace('else:assert r[8]==len(wire)','else:assert r[8]==len(wire)+inbound_touch')
source=source.replace(old,checks)
anchor='report=dict(passed=True,';assert source.count(anchor)==1;source=source.replace(anchor,(HERE/'tests/usb_main_touch_checks.py').read_text()+'\n'+anchor)
source=source.replace('nativeUIInputRouted=False','nativeUIInputRouted=True').replace('typedCommandsVerified=7','typedCommandsVerified=26')
source=source.replace("(BUILD/'checkpoint.json').write_text","report.update(CEVideoDecoderTested=True,eventApplicationDispatchImplemented=True,nativeMainWindowEncryptedHIDOverUSB=True,phoneAcknowledgedTouchReports=19,scaledAndClampedDragVerified=True,footerReleaseDidNotNavigate=True,focusLossAllUpVerified=True,heldContactAtUnplug=True,inputResourcesRetiredBeforeBackendLease=True,productionHIDAdvertised=False,inputVerifierChecksSHA256=sha(HERE/'tests/usb_main_touch_checks.py'),HIDReferenceOracleSHA256=sha(HERE/'build/touch-input-tests/oracle.exe'))\n(BUILD/'checkpoint.json').write_text")
exec(compile(source,str(Path(__file__)),'exec'))
