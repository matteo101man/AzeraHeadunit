"""Actual standalone touch UI -> CE publisher -> USB enrollment and reconnects."""
from pathlib import Path
import re
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent
source=(HERE/'tests/run_enrollment_owner_native.py').read_text()
source=source.replace("BUILD=HERE/'build/enrollment-owner-tests'","BUILD=HERE/'build/app-receiver-tests'").replace("('enrollment-owner-'+str(time.time_ns()))","('app-receiver-'+str(time.time_ns()))")
source=source.replace("native_host.prepare(boot,'enrollment-owner-native-host')","native_host.prepare(boot,'app-receiver-native-host')")
source=source.replace("tag='enrollment-owner'","tag='app-receiver',capture_frames=True").replace("azera-enrollment-owner-boot.log","azera-app-receiver-boot.log")
anchor="make(expand(HERE/'tests/ce-enrollment-owner-client.c').replace('/* @NETWORK_HELPERS@ */',helpers)"
assert source.count(anchor)==1
source=source.replace(anchor,"make(expand(HERE/'tests/ce-enrollment-owner-client.c').replace('/* @NETWORK_HELPERS@ */',helpers).replace('epoch==1&&!app_policy.last_sequence','epoch==1&&app_policy.last_sequence<2')")
anchor="make(expand(HERE/'tests/ce-enrollment-owner-native.c'),"
assert source.count(anchor)==1
source=source.replace(anchor,"make(ui_probe(expand(HERE/'tests/ce-enrollment-owner-native.c')),")
insert=r'''
def ui_probe(text):
 # Retain the negative mailbox operation, replacing all valid direct Pair code.
 start=text.index('static int app_open_window(void)');end=text.index('void CollectorEntry(void)',start)
 bad=text[start:end].replace('app_open_window','ui_bad_command')
 needle='info[20]=1;queued=2;}else if(queued==2){if(cp_app_submit(m,72,m->revision,2,CP_APP_OPEN,GetTickCount())==0)queued=3;}else if(queued==3&&m->last_sequence==2&&m->last_result==0){ok=1;'
 assert bad.count(needle)==1;bad=bad.replace(needle,'info[20]=1;ok=1;')
 text=text[:start]+bad+expand(HERE/'tests/ce-app-receiver-ui.c')+'\n'+text[end:]
 text=text.replace('info[2]=cp_ce_config_enable','if(!ui_start())goto finish;\n info[2]=cp_ce_config_enable')
 text=text.replace('info[19]=app_open_window()','info[19]=ui_pair()')
 assert text.count('if(!wait(L(')==1
 text=text.replace('if(!wait(L(','if(!ui_verified(epoch))goto finish;\n  if(!wait(L(')
 text=text.replace('connected=0;\n  info[4+epoch*2]','connected=0;if(!ui_disconnected(epoch))goto finish;\n  info[4+epoch*2]')
 position=text.rfind('write(',0,text.index('receiver-owner-info.bin'))
 text=text[:position]+'ui_stop();'+text[position:]
 assert 'if(!ui_verified(epoch))' in text and 'ui_stop();write' in text
 assert 'cp_app_submit(m,72,m->revision,2,CP_APP_OPEN' not in text
 return text
app_out=ROOT/'usb-sky-menu/GMarket-replacement-v1-candidate'
app_build=json.loads((app_out/'build-validation.json').read_text());assert app_build['originalROMImportsVerified'] and not app_build['takeoverEnabled']
for name,digest in app_build['sourceFilesSHA256'].items():
 p=ROOT/'usb-sky-menu/source-replacement'/name;assert sha(p)==digest;pin(p)
pin(app_out/'build-validation.json');pin(app_out/'GMarket.exe');assert sha(app_out/'GMarket.exe')==app_build['sha256']
shutil.copyfile(app_out/'GMarket.exe',share/'GMarket.exe');pin(share/'GMarket.exe')
'''
anchor="make(expand(HERE/'tests/ce-enrollment-owner-client.c')"
assert source.count(anchor)==1;source=source.replace(anchor,insert+'\n'+anchor)
source=source.replace("shutil.copyfile(linux_source,linux)","""linux_text=linux_source.read_text();needle="response(info_seq,True)";assert linux_text.count(needle)==1
linux_text=linux_text.replace(needle,needle+"\\n   deadline=time.monotonic()+30\\n   while not (share/f'ui-phone-release-{epoch}.bin').exists():\\n    if endpoint_stop.wait(.01):return\\n    if time.monotonic()>deadline:raise TimeoutError('UI did not observe verified receiver')")
linux.write_text(linux_text)""")
source=source.replace('record[5:12]==[1,2 if epoch==1 else 0,0,1,1,1,1]',"record[5]==1 and (record[6]>1 if epoch==1 else record[6]==0) and record[7:12]==[0,1,1,1,1]")
source=source.replace('normalAppUIAndUSBTogetherTested=False','normalAppUIAndUSBTogetherTested=True')
anchor='shutil.copyfile(log,fixture/\'boot.log\');'
insert="""ui_values=words('ui-receiver-info.bin');ui_ok=ui_values[:2]==[0x55505a41,1] and ui_values[2:16]==[1]*14 and not any(ui_values[16:]);passed=passed and ui_ok;report['passed']=bool(passed);report['nativeAppUIAndUSBReceiverTested']=bool(ui_ok);report['UIResults']=ui_values;report['appExecutableSHA256']=app_build['sha256'];report['baseRunnerSHA256']=sha(HERE/'tests/run_enrollment_owner_native.py');report['scope']='Actual standalone headunit touch Pair action, native CE policy publisher and USB receiver with one independent-phone enrollment, two trusted reconnects and UI verified/disconnected observations. Private emulator/ROM, deterministic fixture credentials, no production startup, actual MFi, media or physical phone.'
"""
assert source.count(anchor)==1;source=source.replace(anchor,insert+anchor)
exec(compile(source,str(Path(__file__)),'exec'))
