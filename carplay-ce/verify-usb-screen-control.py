"""Independent USB/cipher/UI audit of the production screen control mailbox."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
base=(HERE/'verify-usb-screen-transfer.py').read_text();exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
source=source.replace('build/usb-screen-transfer-tests','build/usb-screen-control-tests')
source=source.replace('and not any(r[17:])','and r[17:19]==[1,1] and not any(r[19:])')
old=" for name in ['borrow','unborrow']:assert (share/f'usb-local-{name}-{epoch}.bin').read_bytes()==struct.pack('<I',epoch)";assert source.count(old)==1;source=source.replace(old,'')
old="assert 'cp_screen_transfer(&screen_resource,1,\"AzeraNativeUI\"' in receiver_source and 'cp_screen_transfer(&screen_resource,0,\"AzeraNativeUI\"' in receiver_source";assert source.count(old)==1;source=source.replace(old,"assert 'cp_screen_transfer(c->resource,w->operation==CP_SC_BORROW,\"AzeraNativeUI\"' in receiver_source and 'cp_ce_screen_control_poll(&local_screen_bridge,&local_screen_owner' in receiver_source")
old="assert 'usb-local-borrow-' in guest and 'usb-local-unborrow-' in guest";assert source.count(old)==1;source=source.replace(old,"assert 'cp_screen_control_submit(m,m->session,m->epoch,m->generation,operation,operation' in guest and 'screen_ui_request(e,CP_SC_BORROW)' in guest and 'screen_ui_request(e,CP_SC_RETURN)' in guest")
extra=r'''
assert proof['nativeUSBScreenMailboxTested']
p=HERE/'build/screen-control-tests/validation.json';j=json.loads(p.read_text());assert j['passed'] and j['compiledARM'] and j['groups']==10 and j['sharedBytes']==128 and j['ceBridgeBytes']==72
for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n
assert sha(p.parent/'harness.elf')==j['armSHA256'] and sha(p)==proof['screenControlARMProofSHA256']
captures=[]
for epoch in [1,2,3]:
 for op in [1,2]:
  m=raw(f'usb-screen-control-submit-{epoch}-{op}.bin');captures.append(m)
  assert m[:3]==[0x53505a41,1,128] and m[3] and m[4]==epoch and m[5] and m[7]==1 and m[8]==1 and m[9]==op and m[10]==1 and m[11]==op
  assert m[17:22]==[op,op,m[3],epoch,m[5]] and (m[22]-m[6])&0xffffffff<3000 and not any(m[23:])
  if op==1:assert m[12:17]==[0]*5
  else:assert m[12:17]==[1,0,(epoch-1)*10+8,200,1]
assert captures==proof['screenMailboxCaptures'] and not list(share.glob('usb-local-borrow-*')) and not list(share.glob('usb-local-unborrow-*'))
assert 'GetFileAttributesW' not in (HERE/'tests/ce-usb-screen-control-helper.c').read_text()
assert '{U32 focus=screen_focus_pump();if(!focus)return 0;if(!transfer_pump())return 0;if(focus==2)return 1;}' in receiver_source
'''
anchor='report=dict(passed=True,';assert source.count(anchor)==1;source=source.replace(anchor,extra+'\n'+anchor)
source=source.replace("(BUILD/'checkpoint.json').write_text","report.update(nativeUSBScreenMailboxTested=True,nativeMailboxActionsVerified=6,screenControlARMProofSHA256=sha(HERE/'build/screen-control-tests/validation.json'),normalAppNavigationTested=False)\n(BUILD/'checkpoint.json').write_text")
exec(compile(source,str(Path(__file__)),'exec'))
