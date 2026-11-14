"""Actual UI Pair before USB attach; receiver uses resident cross-process bus."""
from pathlib import Path
import sys
HERE=Path(__file__).resolve().parents[1];sys.path.insert(0,str(HERE/'tests'))
from resident_usb_transform import migrate_driver,migrate_probe
base=(HERE/'tests/run_app_receiver_native.py').read_text();prefix=base[:base.rindex('exec(compile(source')]
exec(compile(prefix,str(Path(__file__)),'exec'))
source=source.replace("BUILD=HERE/'build/app-receiver-tests'","BUILD=HERE/'build/service-receiver-native-tests'")
source=source.replace("('app-receiver-'+str(time.time_ns()))","('service-receiver-'+str(time.time_ns()))")
source=source.replace("'app-receiver-native-host'","'service-receiver-native-host'").replace("tag='app-receiver'","tag='service-receiver'").replace('azera-app-receiver-boot.log','azera-service-receiver-boot.log')
old="make(expand(HERE/'tests/ce-enrollment-owner-client.c').replace('/* @NETWORK_HELPERS@ */',helpers).replace('epoch==1&&!app_policy.last_sequence','epoch==1&&app_policy.last_sequence<2')"
assert source.count(old)==1
source=source.replace(old,"checked(HERE/'build/service-receiver-tests/validation.json');pin(HERE/'tests/resident_usb_transform.py');pin(HERE/'tests/run_app_receiver_native.py')\nmake(migrate_driver(HERE,expand,pin,helpers)")
old="make(ui_probe(expand(HERE/'tests/ce-enrollment-owner-native.c')),"
assert source.count(old)==1;source=source.replace(old,"make(migrate_probe(ui_probe(expand(HERE/'tests/ce-enrollment-owner-native.c')),HERE,expand),")
source=source.replace('(record[6]>1 if epoch==1 else record[6]==0)','record[6]>1')
source=source.replace('not any(record[12:])','record[12]==1 and record[14]==72 and not any(record[15:])')
anchor="ui_values=words('ui-receiver-info.bin');";assert source.count(anchor)==1
source=source.replace(anchor,"resident=list(struct.unpack('<16I',(share/'resident-info.bin').read_bytes()));resident_ok=resident[:7]==[0x53555a41,1,1,1,1,1,1] and resident[7:12]==[72,1,3,0,1] and resident[12]!=0 and not any(resident[13:]) and app_records[0][13]==resident[12] and app_records[1][13]==app_records[2][13]==0;passed=passed and resident_ok;report['ResidentResults']=resident;report['residentServiceUSBReceiverIntegrated']=bool(resident_ok);report['pairingBeforeUSBAttachVerified']=bool(resident_ok);report['backendLeaseRetiredAfterUSBHandles']=all(r[12]==1 for r in app_records);report['appRunnerSHA256']=sha(HERE/'tests/run_app_receiver_native.py');report['scope']='Actual standalone touch Pair before USB attach, resident publisher in separate CE process, USB owner joins private bus, one SRP enrollment and two trusted reconnects, waiting readiness after each detach, service shutdown. Fixture credentials/private USB ROM; no production install, actual MFi, media or physical phone.'\n"+anchor)
anchor="shutil.copyfile(log,fixture/'boot.log');";assert source.count(anchor)==1
source=source.replace(anchor,"report['scope']='Actual UI Pair before USB attachment, resident publisher and cross-process USB receiver, one enrollment, two trusted reconnects and waiting readiness after detach. Fixture credentials/private USB ROM; no production install, actual MFi, media or physical phone.'\n"+anchor)
exec(compile(source,str(Path(__file__)),'exec'))
