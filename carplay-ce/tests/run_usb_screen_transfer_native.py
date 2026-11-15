"""Local guest UI borrow/unborrow drives the full native screen focus cycle."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
base=(HERE/'tests/run_usb_screen_focus_native.py').read_text();exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
focus_driver,focus_probe=migrate_driver,migrate_probe
def migrate_driver(here,expand,pin,helpers):
 s=focus_driver(here,expand,pin,helpers).replace('(epoch-1)*8','(epoch-1)*10').replace('if(seq!=26)','if(seq!=32)').replace('event_service.committed==10','event_service.committed==12')
 s=s.replace('ordinal=sequence-(epoch-1)*10-2,bit;','ordinal=sequence-(epoch-1)*10-2,bit;if(ordinal==7)ordinal=6;else if(ordinal==9)ordinal=7;')
 s=s.replace('typedef uint32_t U32;',expand(here/'screen-transfer.c')+'\ntypedef uint32_t U32;',1)
 anchor='static CP_EVENT_SERVICE event_service;';assert s.count(anchor)==1;s=s.replace(anchor,'static int transfer_pump(void);static void transfer_response(void*,U32,U32,U32,const uint8_t*,const CP_EVENT_MESSAGE_VIEW*);static void transfer_after_stop(void);\n'+anchor)
 s=s.replace('cfg={focus_request,usb_service_response,0}','cfg={focus_request,transfer_response,0}')
 anchor='{U32 focus=screen_focus_pump();';assert s.count(anchor)==1;s=s.replace(anchor,'if(!transfer_pump())return 0;'+anchor)
 helper=here/'tests/ce-usb-screen-transfer-helper.c';pin(helper);anchor='static int screen_pump(void)';assert s.count(anchor)==1;s=s.replace(anchor,helper.read_text()+'\n'+anchor)
 s=s.replace('focus_after_stop();','transfer_after_stop();focus_after_stop();',1)
 return s
def migrate_probe(s,here,expand):
 s=focus_probe(s,here,expand)
 anchor='if(!ui_wait(251,0,6000)||!ui_wait(258,0,6000)';assert s.count(anchor)==1;s=s.replace(anchor,'main_ui_name(path,L("\\\\DiskB\\\\usb-local-borrow-"),e,0);if(!write(path,&e,4))return 0;'+anchor)
 begin=s.index('static int focus_ui_withdrawn');end=s.index('\n',begin);part=s[begin:end];anchor='return write(path,data,sizeof data);';assert part.count(anchor)==1;part=part.replace(anchor,'if(!write(path,data,sizeof data))return 0;main_ui_name(path,L("\\\\DiskB\\\\usb-local-unborrow-"),e,0);return write(path,&e,4);');s=s[:begin]+part+s[end:]
 return s
source=source.replace('usb-screen-focus-tests','usb-screen-transfer-tests').replace("('usb-screen-focus-'+str(time.time_ns()))","('usb-screen-transfer-'+str(time.time_ns()))").replace("'usb-screen-focus-native-host'","'usb-screen-transfer-native-host'").replace("tag='usb-screen-focus'","tag='usb-screen-transfer'").replace('azera-usb-screen-focus-boot.log','azera-usb-screen-transfer-boot.log')
source=source.replace('import screen_focus_native_vectors as vectors','import screen_transfer_native_vectors as vectors')
source=source.replace('focus_peer(compose(linux_source.read_text()))','transfer_peer(focus_peer(compose(linux_source.read_text())))').replace('from screen_focus_compose import peer as focus_peer','from screen_focus_compose import peer as focus_peer\nfrom screen_transfer_compose import peer as transfer_peer\npin(HERE/\'tests/screen_transfer_compose.py\')')
source=source.replace('r[10]==10+2*live','r[10]==12+2*live').replace('[12*live,live]','[14*live,live]').replace('[21*live,live,8+2*live,8+2*live,2,2,1]','[21*live,live,10+2*live,10+2*live,2,2,1]').replace('(epoch-1)*8','(epoch-1)*10').replace('epoch*8+2*live','epoch*10+2*live')
anchor="fixture=ROOT/'analysis/prototypes/usb-startup'/";assert source.count(anchor)==1;source=source.replace(anchor,"pin(HERE/'tests/run_usb_screen_focus_native.py');transfer_arm=checked(HERE/'build/screen-transfer-tests/validation.json');assert transfer_arm['groups']==6\n"+anchor)
source=source.replace("for path in sorted(share.glob('usb-focus-*')):pin(path)","for path in sorted(share.glob('usb-focus-*')):pin(path)\nfor path in sorted(share.glob('usb-screen-transfer-*')):pin(path)")
anchor="shutil.copyfile(log,fixture/'boot.log');";assert source.count(anchor)==1
report="transfer_records=[words(f'usb-screen-transfer-state-{i}.bin') for i in [1,2,3]];transfer_ok=True\nfor e,r in enumerate(transfer_records,1):transfer_ok=transfer_ok and r[:10]==[0x54525a41,1,e,1,1,2,(e-1)*10+8,(e-1)*10+10,200,200] and r[10:14]==[1,1,0,0] and not r[14] and r[16]==1 and not any(r[17:])\npassed=passed and transfer_ok\nreport.update(passed=bool(passed),nativeUSBScreenTransfersTested=bool(transfer_ok),screenTransferRecords=transfer_records,scope=report['scope']+' Explicit local guest UI actions queue borrow/unborrow requests. Their 200 replies alone retain prior ownership; subsequent notifications drive focus.')\n"
source=source.replace(anchor,report+anchor)
exec(compile(source,str(Path(__file__)),'exec'))
