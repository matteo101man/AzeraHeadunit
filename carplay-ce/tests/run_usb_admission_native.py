"""Cold native CE activation: the UI requests ownership before the first frame."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
base=(HERE/'tests/run_usb_permanent_native.py').read_text();exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
permanent_driver,permanent_probe=migrate_driver,migrate_probe
def replace_once(s,a,b):
 assert s.count(a)==1,(a,s.count(a));return s.replace(a,b)
def migrate_driver(here,expand,pin,helpers):
 s=permanent_driver(here,expand,pin,helpers)
 s=s.replace('(epoch-1)*10','(epoch-1)*11').replace('seq!=32','seq!=35').replace('committed==12','committed==13')
 s=replace_once(s,'sequence-(epoch-1)*11-2','sequence-(epoch-1)*11-3')
 s=replace_once(s,'screen_resource.accepted>3','screen_resource.accepted>4')
 s=replace_once(s,'static U32 transfer_record[32];','static U32 admission_record[32];static U32 transfer_record[32];')
 a='r=cp_ce_screen_control_poll(&local_screen_bridge'
 s=replace_once(s,a,'if(service_queued<2||response_count<2){r=cp_ce_screen_control_beat(&local_screen_bridge,&local_screen_owner,GetTickCount());return r==CP_SC_OK||r==CP_SC_WAIT;}'+a)
 a='if(local_screen_owner.last_sequence){i=local_screen_owner.last_sequence-1;'
 s=replace_once(s,a,'if(local_screen_owner.last_sequence==1){if(local_screen_owner.last_operation!=CP_SC_UNTAKE)return 0;if(!admission_record[3]){if(local_screen_owner.last_result!=CP_SC_PENDING||local_screen_owner.last_cseq!=(epoch-1)*11+3)return 0;admission_record[3]=1;admission_record[4]=local_screen_owner.last_cseq;admission_record[5]=cp_screen_resource_allowed(&screen_resource);admission_record[6]=main_video_record[6];admission_record[7]=main_projection.active;}return 1;}if(local_screen_owner.last_sequence){i=local_screen_owner.last_sequence-2;')
 s=replace_once(s,'local_screen_owner.last_cseq!=(epoch-1)*11+9+i','local_screen_owner.last_cseq!=(epoch-1)*11+10+i')
 a='U32 i;W path[100];if(seq&&seq==transfer_record[6])'
 s=replace_once(s,a,'U32 i;W path[100];if(seq&&seq==admission_record[4]){if(cp_screen_control_response(&local_screen_owner,e,seq,status)||local_screen_owner.last_result!=CP_SC_OK||e!=epoch||status!=200||admission_record[8]){transfer_record[14]=1;return;}admission_record[8]=status;admission_record[9]=cp_screen_resource_allowed(&screen_resource);admission_record[10]=main_video_record[6];screen_name(path,L("\\\\DiskB\\\\usb-admission-response-"),1);if(!write(path,p,v->bytes))transfer_record[14]=2;return;}if(seq&&seq==transfer_record[6])')
 a='static void transfer_after_stop(void){'
 s=replace_once(s,a,a+'admission_record[0]=0x41445a41;admission_record[1]=1;admission_record[2]=epoch;save_cycle(L("\\\\DiskB\\\\usb-admission-state-"),admission_record);')
 a='fixture_zero(main_video_record,sizeof main_video_record);'
 s=replace_once(s,a,'fixture_zero(admission_record,sizeof admission_record);'+a)
 return s
def migrate_probe(s,here,expand):
 s=permanent_probe(s,here,expand)
 s=s.replace('(e-1)*2+op','(e-1)*3+op+1').replace('m->last_sequence==op&&','m->last_sequence==op+1&&')
 return s
source=source.replace('usb-permanent-tests','usb-admission-tests').replace('usb-permanent-', 'usb-admission-').replace("tag='usb-permanent'","tag='usb-admission'").replace('azera-usb-permanent-','azera-usb-admission-')
source=source.replace('import permanent_native_vectors as vectors','import admission_native_vectors as vectors')
source=source.replace('linux_text=startup_peer(', 'linux_text=admission_peer(startup_peer(')
source=replace_once(source,'compose(linux_source.read_text())))));','compose(linux_source.read_text()))))));')
source=replace_once(source,'from startup_peer import peer as startup_peer','from startup_peer import peer as startup_peer\nfrom admission_peer import peer as admission_peer\npin(HERE/\'tests/admission_peer.py\')')
source=source.replace('(epoch-1)*10','(epoch-1)*11').replace('epoch*10','epoch*11').replace('(e-1)*10','(e-1)*11')
source=source.replace('[0x46525a41,1,e,1,3,3,1]','[0x46525a41,1,e,1,4,4,1]').replace('(e-1)*11+9,(e-1)*11+10','(e-1)*11+10,(e-1)*11+11').replace('[op,0,(e-1)*11+8+op,200,op+2]','[op+1,0,(e-1)*11+9+op,200,op+2]')
source=source.replace('10+2*live','11+2*live').replace('12+2*live','13+2*live').replace('14+2*live','16+2*live').replace('[14*live,live]','[15*live,live]')
anchor="fixture=ROOT/'analysis/prototypes/usb-startup'/"
source=replace_once(source,anchor,"pin(HERE/'tests/run_usb_permanent_native.py');admission_arm=checked(ROOT/'usb-sky-menu/source-replacement/build/carplay-admission-tests/validation.json');assert admission_arm['groups']==7\n"+anchor)
source=replace_once(source,"pin(share/'permanent-model.json')","pin(share/'permanent-model.json')\nfor path in sorted(share.glob('usb-admission-*')):pin(path)")
extra="""admission_records=[words(f'usb-admission-state-{e}.bin') for e in [1,2,3]]
for e,r in enumerate(admission_records,1):assert r[:11]==[0x41445a41,1,e,1,(e-1)*11+3,0,0,0,200,0,0] and not any(r[11:])
report.update(nativeUSBFirstActivationTested=True,firstVideoWaitsForUIUntake=True,admissionRecords=admission_records,admissionARMProofSHA256=sha(ROOT/'usb-sky-menu/source-replacement/build/carplay-admission-tests/validation.json'),scope=report['scope']+' Each connection starts native-owned, without video or touch. The actual UI requests initial Untake; its ACK still supplies no ownership. Only the independent phone model notification permits the first frame. No autonomous phone claim is used.')
"""
source=replace_once(source,"shutil.copyfile(log,fixture/'boot.log');",extra+"shutil.copyfile(log,fixture/'boot.log');")
exec(compile(source,str(Path(__file__)),'exec'))
