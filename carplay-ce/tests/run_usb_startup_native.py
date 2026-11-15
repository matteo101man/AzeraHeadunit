"""Initial /info policy and committed RECORD precede USB video/touch/navigation."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
base=(HERE/'tests/run_usb_navigation_native.py').read_text();exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
navigation_driver=migrate_driver
def migrate_driver(here,expand,pin,helpers):
 s=navigation_driver(here,expand,pin,helpers);s=s.replace('advertised_projection={3,15,','advertised_projection={7,15,')
 a='static CP_H264_SOFTWARE main_decoder;';assert s.count(a)==1;s=s.replace(a,'static U32 startup_record[32];\n'+a)
 a='static int main_video_configure(const uint8_t*p,U32 n){';assert s.count(a)==1;s=s.replace(a,a+'if(!cp_session_setup_recorded(&session))return 0;startup_record[3]=1;')
 a='main_video_record[6]++;';assert s.count(a)==1;s=s.replace(a,'if(!cp_session_setup_recorded(&session))return 0;startup_record[4]++;'+a)
 a='static int main_touch_pump(void){';assert s.count(a)==1;s=s.replace(a,a+'if(!cp_session_setup_recorded(&session))return 1;')
 a='static void main_video_before_stop(void){';assert s.count(a)==1;s=s.replace(a,a+'startup_record[5]=cp_session_setup_recorded(&session);')
 a='static void main_video_after_stop(void){';assert s.count(a)==1;s=s.replace(a,a+'startup_record[0]=0x53545a41;startup_record[1]=1;startup_record[2]=epoch;startup_record[6]=cp_session_setup_recorded(&session);startup_record[7]=session.used;save_cycle(L("\\\\DiskB\\\\usb-startup-state-"),startup_record);')
 a='fixture_zero(main_video_record,sizeof main_video_record);';assert s.count(a)==1;s=s.replace(a,'fixture_zero(startup_record,sizeof startup_record);'+a)
 return s
source=source.replace('usb-navigation-tests','usb-startup-tests').replace("('usb-navigation-'+str(time.time_ns()))","('usb-startup-'+str(time.time_ns()))").replace("'usb-navigation-native-host'","'usb-startup-native-host'").replace("tag='usb-navigation'","tag='usb-startup'").replace('azera-usb-navigation-boot.log','azera-usb-startup-boot.log')
source=source.replace('import navigation_native_vectors as vectors','import startup_native_vectors as vectors').replace('navigation_peer(transfer_peer(focus_peer(compose(linux_source.read_text()))))','startup_peer(navigation_peer(transfer_peer(focus_peer(compose(linux_source.read_text())))))').replace('from navigation_peer import peer as navigation_peer','from navigation_peer import peer as navigation_peer\nfrom startup_peer import peer as startup_peer\npin(HERE/\'tests/startup_peer.py\')')
source=source.replace('[14,11,9]','[15,12,10]').replace("vector_meta['requests']==34","vector_meta['requests']==37").replace('requests=34,options=6','requests=37,options=6').replace('encryptedRequests=19,','encryptedRequests=22,').replace('nativeRTSPRequests=34','nativeRTSPRequests=37').replace('encryptedRTSPRequests=19','encryptedRTSPRequests=22')
source=source.replace('initialSetups=3,fullTeardowns=2','initialSetups=3,recordRequests=3,fullTeardowns=2')
# /info grew by the independently encoded modes dictionary; derive its exact
# length from the vector bytes rather than preserving the old 888-byte profile.
source=source.replace("vector_meta['infoBodyBytes']==888","vector_meta['infoBodyBytes']==len((share/'info-expected-body.bin').read_bytes())")
anchor="fixture=ROOT/'analysis/prototypes/usb-startup'/";assert source.count(anchor)==1;source=source.replace(anchor,"pin(HERE/'tests/run_usb_navigation_native.py');record_arm=checked(HERE/'build/record-tests/validation.json');assert record_arm['groups']==7\n"+anchor)
anchor="shutil.copyfile(log,fixture/'boot.log');";assert source.count(anchor)==1
extra="""startup_records=[words(f'usb-startup-state-{i}.bin') for i in [1,2,3]]
for e,r in enumerate(startup_records,1):assert r[:8]==[0x53545a41,1,e,1,6+int(e==3),int(e==3),0,1] and not any(r[8:])
assert peer_result['linux']['endpointClients']['recordRequests']==3
report.update(nativeUSBRecordTested=True,initialScreenModesTested=True,startupRecords=startup_records,recordARMProofSHA256=sha(HERE/'build/record-tests/validation.json'),scope=report['scope']+' Explicit screen-only startup policy is independently decoded before authenticated RECORD; its entire reply commits before video/touch. Only subsequent phone notifications grant ownership. Real startup compatibility remains untested.')
"""
source=source.replace(anchor,extra+anchor)
exec(compile(source,str(Path(__file__)),'exec'))
