"""Audit initial UI activation and retain all encrypted/pixel/retirement checks."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
base=(HERE/'verify-usb-permanent.py').read_text();exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
def change(a,b):
 global source
 assert source.count(a)==1,(a,source.count(a));source=source.replace(a,b)
source=source.replace('build/usb-permanent-tests','build/usb-admission-tests')
source=source.replace('(epoch-1)*10','(epoch-1)*11').replace('epoch*10','epoch*11').replace('else 32','else 35')
source=source.replace('10+2*live','11+2*live').replace('12+2*live','13+2*live').replace('14+2*live','16+2*live').replace('[14*live,live]','[15*live,live]')
change('phone_values=dict(initial=phone_states[1],take=phone_states[2],untake=phone_states[3])','phone_values=dict(initial=phone_states[0],activate=phone_states[1],take=phone_states[2],untake=phone_states[3])')
change('[(3,16)]','[(3,18)]')
change('record=ordinal+4+(4 if ordinal==7 else 0)','record=ordinal+6+(4 if ordinal==7 else 0)')
change('seq=(epoch-1)*11+2+ordinal','seq=(epoch-1)*11+3+ordinal')
change('event_decrypt(er,ack,ordinal+3+','event_decrypt(er,ack,ordinal+4+')
change("[('loss',12),('restore',14)]","[('loss',14),('restore',16)]")
change("[('borrow',11,10,(epoch-1)*11+9,'loss'),('unborrow',13,11,(epoch-1)*11+10,'restore')]","[('borrow',13,11,(epoch-1)*11+10,'loss'),('unborrow',15,12,(epoch-1)*11+11,'restore')]")
change('event_decrypt(er,held,13)','event_decrypt(er,held,14)')
change('[0x46525a41,1,epoch,1,3,3,1]','[0x46525a41,1,epoch,1,4,4,1]')
change("[(2,'loss',2),(3,'restore',1)]","[(2,'activate',1),(3,'loss',2),(4,'restore',1)]")
change('int(fields[b\'cseq\'])==8999+i','int(fields[b\'cseq\'])==8998+i')
change("phone_values['take' if name=='loss' else 'untake']","phone_values[{'activate':'activate','loss':'take','restore':'untake'}[name]]")
change('(epoch-1)*11+9,(epoch-1)*11+10','(epoch-1)*11+10,(epoch-1)*11+11')
change('m[11]==op+1','m[11]==op+2')
change('[op,0,(epoch-1)*11+8+op,200,op+2]','[op+1,0,(epoch-1)*11+9+op,200,op+2]')
change("'gm_carplay_screen_request(CP_SC_TAKE)' in page and 'gm_carplay_screen_request(CP_SC_UNTAKE)' in page","'gm_carplay_screen_leave();' in page and 'gm_carplay_screen_open();' in page")
change('typedCommandsVerified=32','typedCommandsVerified=35')
change('permanentTransfersVerified=6','permanentTransfersVerified=9')
extra="""
 # The initial activation uses the same authenticated event ledger as touches.
 # Its response is distinct from the subsequent phone-owned notification.
 out=(share/f'usb-service-output-{epoch}-5.wire').read_bytes();outbound+=len(out);plain=event_decrypt(ew,out,4)
 assert plain==(share/f'usb-admission-command-{epoch}.expected').read_bytes()
 line,fields,body=message(plain);assert int(fields[b'cseq'])==(epoch-1)*11+3 and plistlib.loads(body)==oracle.permanent(False)
 assert (share/f'usb-event-observed-{epoch}-5.wire').read_bytes()==out
 incoming=(share/f'usb-admission-incoming-{epoch}.wire').read_bytes();inbound_admission=len(incoming)
 reply=(share/f'usb-admission-reply-{epoch}.bin').read_bytes();assert event_decrypt(er,incoming,4)==reply+(share/'usb-focus-activate.request').read_bytes()
 assert (share/f'usb-admission-response-{epoch}-1.bin').read_bytes()==reply
 out=(share/f'usb-service-output-{epoch}-6.wire').read_bytes();outbound+=len(out);assert event_decrypt(ew,out,5)==(share/'usb-focus-activate.reply').read_bytes()
 assert (share/f'usb-event-observed-{epoch}-6.wire').read_bytes()==out
 r0=raw(f'usb-admission-state-{epoch}.bin');assert r0==proof['admissionRecords'][epoch-1] and r0[:11]==[0x41445a41,1,epoch,1,(epoch-1)*11+3,0,0,0,200,0,0] and not any(r0[11:])
"""
change(' assert at==len(wire) and len(list(share.glob(',extra+'\n assert at==len(wire) and len(list(share.glob(')
source=source.replace('len(wire)+inbound_touch+inbound_transfer','len(wire)+inbound_touch+inbound_transfer+inbound_admission')
extra="""
assert proof['nativeUSBFirstActivationTested'] and proof['firstVideoWaitsForUIUntake']
assert 'claim' not in phone_model['lines'] and len(phone_model['lines'])==4
assert 'activation_done.wait(30)' in peer and peer.index('activation_done.wait(30)')<peer.index('   media=socket.socket')
p=ROOT/'usb-sky-menu/source-replacement/build/carplay-admission-tests/validation.json';j=json.loads(p.read_text());assert j['passed'] and j['compiledARM'] and j['firstActivationBeforeVideo'] and j['groups']==7 and sha(p)==proof['admissionARMProofSHA256']
for n,h in j['source_sha256'].items():assert sha(ROOT/'usb-sky-menu/source-replacement'/n)==h,n
assert sha(ROOT/'usb-sky-menu/source-replacement/validate-carplay-admission.py')==j['producerSHA256']
assert sha(ROOT/'usb-sky-menu/source-replacement/validate-carplay-navigation.py')==j['navigationValidatorSHA256']
"""
change('report=dict(passed=True,',extra+'\nreport=dict(passed=True,')
change("(BUILD/'checkpoint.json').write_text","report.update(nativeUSBFirstActivationTested=True,initialUIUntakeRequestsVerified=3,firstVideoWaitsForUIUntake=True,phoneStartsNativeOwned=True,phoneAutonomousClaimUsed=False,admissionARMProofSHA256=proof['admissionARMProofSHA256'])\n(BUILD/'checkpoint.json').write_text")
exec(compile(source,str(Path(__file__)),'exec'))
