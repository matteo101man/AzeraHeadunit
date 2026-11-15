"""Full paired USB focus audit driven by explicit local borrow/unborrow requests."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
base=(HERE/'verify-usb-screen-focus.py').read_text();exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
source=source.replace('build/usb-screen-focus-tests','build/usb-screen-transfer-tests')
source=source.replace('cfg={focus_request,usb_service_response,0}','cfg={focus_request,transfer_response,0}')
source=source.replace('r[10]==10+2*live','r[10]==12+2*live').replace('[12*live,live]','[14*live,live]').replace('[21*live,live,8+2*live,8+2*live,2,2,1]','[21*live,live,10+2*live,10+2*live,2,2,1]').replace('(epoch-1)*8','(epoch-1)*10').replace('epoch*8+2*live','epoch*10+2*live')
source=source.replace('([(3,14)] if live else [])','([(3,16)] if live else [])').replace('if ordinal<3 else 26','if ordinal<3 else 32')
source=source.replace('record=ordinal+4+(1 if ordinal==6 else 2 if ordinal==7 else 0);','record=ordinal+4+(2 if ordinal==6 else 4 if ordinal==7 else 0);')
source=source.replace('seq=(epoch-1)*10+2+ordinal;','seq=(epoch-1)*10+2+ordinal+(1 if ordinal==6 else 2 if ordinal==7 else 0);')
source=source.replace('event_decrypt(er,ack,ordinal+3)','event_decrypt(er,ack,ordinal+3+(1 if ordinal==6 else 2 if ordinal==7 else 0))')
source=source.replace("+((share/'usb-focus-loss.request').read_bytes() if ordinal==5 else (share/'usb-focus-restore.request').read_bytes() if ordinal==6 else b'')",'')
source=source.replace("[('loss',10),('restore',12)]","[('loss',11),('restore',14)]")
source=source.replace('event_decrypt(er,held,11)','event_decrypt(er,held,13)')
anchor=' assert at==len(wire)';assert source.count(anchor)==1
extra=r'''
 inbound_transfer=0
 for name,record,nonce,sequence,focus in [('borrow',10,9,(epoch-1)*10+8,'loss'),('unborrow',13,11,(epoch-1)*10+10,'restore')]:
  out=(share/f'usb-service-output-{epoch}-{record}.wire').read_bytes();outbound+=len(out);plain=event_decrypt(ew,out,record-1)
  assert plain==(share/f'usb-screen-transfer-{name}-{epoch}.expected').read_bytes() and (share/f'usb-event-observed-{epoch}-{record}.wire').read_bytes()==out
  line,fields,body=message(plain);resource=dict(resourceID=1,transferType=3 if name=='borrow' else 4,borrowID='AzeraNativeUI')
  if name=='borrow':resource.update(transferPriority=500,unborrowConstraint=500)
  assert line==b'POST /command RTSP/1.0' and int(fields[b'cseq'])==sequence and plistlib.loads(body)==dict(type='changeModes',params=dict(resources=[resource]))
  incoming=(share/f'usb-screen-transfer-incoming-{name}-{epoch}.wire').read_bytes();inbound_transfer+=len(incoming);reply=(share/f'usb-screen-transfer-{name}-{epoch}.reply').read_bytes()
  assert event_decrypt(er,incoming,nonce)==reply+(share/f'usb-focus-{focus}.request').read_bytes()
  assert (share/f'usb-screen-transfer-response-{epoch}-{1 if name=="borrow" else 2}.bin').read_bytes()==reply
  line,fields,body=message(reply);assert line==b'RTSP/1.0 200 OK' and int(fields[b'cseq'])==sequence and not body
'''
source=source.replace(anchor,extra+'\n'+anchor).replace('==12+2*live and r[9]==outbound','==14+2*live and r[9]==outbound').replace('len(wire)+inbound_touch','len(wire)+inbound_touch+inbound_transfer')
checks=r'''
assert proof['nativeUSBScreenTransfersTested']
p=HERE/'build/screen-transfer-tests/validation.json';j=json.loads(p.read_text());assert j['passed'] and j['compiledARM'] and j['groups']==6 and j['requestDoesNotGrantOwnership'] and j['supportedTransfers']==[3,4]
for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n
assert sha(p.parent/'harness.elf')==j['armSHA256']
for epoch in [1,2,3]:
 r=raw(f'usb-screen-transfer-state-{epoch}.bin');assert r==proof['screenTransferRecords'][epoch-1]
 assert r[:10]==[0x54525a41,1,epoch,1,1,2,(epoch-1)*10+8,(epoch-1)*10+10,200,200] and r[10:14]==[1,1,0,0] and not any(r[14:16]) and r[16]==1 and not any(r[17:])
 for name in ['borrow','unborrow']:assert (share/f'usb-local-{name}-{epoch}.bin').read_bytes()==struct.pack('<I',epoch)
assert 'cp_screen_transfer(&screen_resource,1,"AzeraNativeUI"' in receiver_source and 'cp_screen_transfer(&screen_resource,0,"AzeraNativeUI"' in receiver_source
assert 'transfer_record[11+i*2]=cp_screen_resource_allowed(&screen_resource)' in receiver_source
assert 'usb-local-borrow-' in guest and 'usb-local-unborrow-' in guest
'''
anchor='report=dict(passed=True,';assert source.count(anchor)==1;source=source.replace(anchor,checks+'\n'+anchor)
source=source.replace('typedCommandsVerified=26','typedCommandsVerified=32')
source=source.replace("(BUILD/'checkpoint.json').write_text", "report.update(nativeUSBScreenTransfersTested=True,localBorrowUnborrowCommandsVerified=6,requestAndACKDoNotGrantOwnership=True,screenTransferARMProofSHA256=sha(HERE/'build/screen-transfer-tests/validation.json'))\n(BUILD/'checkpoint.json').write_text")
exec(compile(source,str(Path(__file__)),'exec'))
