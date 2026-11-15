"""Compose original-ROM verified initial session, timing, events and screen."""
from pathlib import Path
import re
HERE=Path(__file__).resolve().parents[1]
source=(HERE/'tests/run_screen_setup_native.py').read_text()
source=source.replace('screen-setup-tests','session-setup-tests').replace('screen-setup-native-tests','session-setup-native-tests').replace("('screen-setup-'+str(time.time_ns()))","('session-setup-'+str(time.time_ns()))").replace('ce-screen-setup-native.c','ce-session-setup-native.c')
source=source.replace("'screen-setup-native-host'","'session-setup-native-host'").replace("tag='screen-setup'","tag='session-setup'").replace('screen-setup-result.txt','session-setup-result.txt').replace('native RTSP screen setup complete','native initial session complete')
anchor='\ndef offer(i):';assert source.count(anchor)==1
source=source.replace(anchor,"\nr=subprocess.run([str(plist_oracle)],input=(tree(dict(timingPort=45401,eventPort=45403,enabledFeatures=[])).hex()+'\\n').encode(),capture_output=True);assert not r.returncode;initial_reply=bytes.fromhex(r.stdout.decode().strip())\n"+anchor)
source=re.sub(r'^requests=.*$',"requests=[request('POST','/pair-verify',1,m1),request('POST','/pair-verify',2,m3),request('SETUP','rtsp://headunit/session',3,offer(71)),request('SETUP','rtsp://headunit/session',4,plistlib.dumps(dict(timingPort=45402,timingProtocol='NTP'),fmt=plistlib.FMT_BINARY)),request('SETUP','rtsp://headunit/session',5,plistlib.dumps(dict(timingPort=45402),fmt=plistlib.FMT_BINARY)),request('SETUP','rtsp://headunit/session',6,offer(71)),request('TEARDOWN','rtsp://headunit/session',7,plistlib.dumps(dict(streams=[dict(type=110)]),fmt=plistlib.FMT_BINARY)),request('TEARDOWN','rtsp://headunit/session',8,b'')]",source,flags=re.M)
source=re.sub(r'^statuses=.*$',"statuses=[200,200,400,200,500,200,200,200];bodies=[m2,bytes.fromhex('060104'),b'',initial_reply,b'',setup_reply,b'',b''];types=['application/pairing+tlv8']*2+[None,'application/x-apple-binary-plist',None,'application/x-apple-binary-plist',None,None];commands=[]",source,flags=re.M)
anchor="(share/'controller.pub').write_bytes(public(phone));(share/'setup-reply.expected').write_bytes(setup_reply)";assert source.count(anchor)==1
source=source.replace(anchor,anchor+"""
(share/'initial-reply.expected').write_bytes(initial_reply)
for i in [1,2,3]:
 q=request('POST','/command',i,plistlib.dumps(dict(type='labEvent',value=i),fmt=plistlib.FMT_BINARY));(share/f'event-request-{i}.bin').write_bytes(q)
 r=subprocess.run([str(oracle)],input=(q.hex()+' 200 -'+chr(10)).encode(),capture_output=True);assert not r.returncode;(share/f'event-response-{i}.expected').write_bytes(bytes.fromhex(r.stdout.decode().split()[-1]))
""")
anchor='shutil.copyfile(peer_source,peer_path)';assert source.count(anchor)==1
source=source.replace(anchor,"from session_native_peer import compose\npin(HERE/'tests/session_native_peer.py');peer_path.write_text(compose(peer_source.read_text()))")
at=source.index("values=list(struct.unpack('<32I'")
source=source[:at]+"pin(HERE/'tests/session_native_report.py')\n"+(HERE/'tests/session_native_report.py').read_text()
exec(compile(source,str(Path(__file__)),'exec'))
