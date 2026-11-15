"""Resident service/UI + full initial session over three real CE USB epochs."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
base=(HERE/'tests/run_usb_screen_native.py').read_text()
exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
screen_driver,screen_probe=migrate_driver,migrate_probe
def migrate_driver(here,expand,pin,helpers):
 s=screen_driver(here,expand,pin,helpers);production='\n'.join(expand(here/n) for n in ['timing.c','timing-ip6.c','event-ip6.c','session-setup.c']);s=s.replace('typedef uint32_t U32;',production+'\ntypedef uint32_t U32;',1)
 old=here/'tests/ce-usb-screen-helper.c';new=here/'tests/ce-usb-session-helper.c';pin(new);assert s.count(old.read_text())==1;s=s.replace(old.read_text(),new.read_text())
 old='CP_SCREEN_SETUP_CONFIG media_cfg={1,2,1,45400,&generation,screen_body,screen_plain,sizeof screen_body};screen_record[3]=cp_screen_setup_bind(&screen,&rtsp.protocol,epoch,&media_cfg)==0;'
 assert s.count(old)==1;s=s.replace(old,'CP_SESSION_SETUP_CONFIG media_cfg={{1,2,1,45400,&generation,screen_body,screen_plain,sizeof screen_body},{2,3,1,45403,&generation},2,45401,session_ntp,0};screen_record[3]=session_record[3]=cp_session_setup_bind(&session,&rtsp.protocol,epoch,&media_cfg)==0;')
 s=s.replace('fixture_zero(screen_record,sizeof screen_record);','fixture_zero(session_record,sizeof session_record);event_ready=timing_ready=0;session_record[0]=0x55575a41;session_record[1]=1;session_record[2]=epoch;session_record[26]=sizeof(CP_SESSION_SETUP);fixture_zero(screen_record,sizeof screen_record);',1)
 s=s.replace('network_end();closed[26]=','session_record[23]=cp_ip6_tcp_state(3,&tcp_error)==CP_TCP_UNUSED;network_end();closed[26]=',1)
 anchor='save_cycle(L("\\\\DiskB\\\\usb-screen-state-"),screen_record);';assert s.count(anchor)==1
 s=s.replace(anchor,anchor+'session_record[24]=screen_record[21];save_cycle(L("\\\\DiskB\\\\usb-session-state-"),session_record);')
 return s
def migrate_probe(s,here,expand):return screen_probe(s,here,expand)
source=source.replace('usb-screen-native-tests','usb-session-native-tests').replace("('usb-screen-'+str(time.time_ns()))","('usb-session-'+str(time.time_ns()))").replace("'usb-screen-native-host'","'usb-session-native-host'").replace("tag='usb-screen'","tag='usb-session'").replace('azera-usb-screen-boot.log','azera-usb-session-boot.log')
source=source.replace('import usb_screen_vectors as vectors','import usb_session_vectors as vectors').replace('[12,9,8]','[14,11,9]').replace("vector_meta['requests']==29","vector_meta['requests']==34")
source=source.replace('from build_usb_screen_peer import compose','from build_usb_session_peer import compose').replace("pin(HERE/'tests/build_usb_screen_peer.py')","pin(HERE/'tests/build_usb_session_peer.py');pin(HERE/'tests/build_usb_screen_peer.py')")
source=source.replace('requests=29,options=6','requests=34,options=6').replace('encryptedRequests=14,unavailableMedia=0','encryptedRequests=19,unavailableMedia=0')
assert source.count('heldFrames=1,setupMessages')==1
source=source.replace('heldFrames=1,setupMessages','heldFrames=1,initialSetups=3,fullTeardowns=2,eventConnections=3,eventClosed=3,eventReplies=6,heldEvents=1,setupMessages')
source=source.replace('nativeRTSPRequests=29','nativeRTSPRequests=34').replace('encryptedRTSPRequests=14','encryptedRTSPRequests=19')
source=source.replace('pin(Path(vectors.__file__));',"pin(HERE/'tests/usb_session_report.py');pin(Path(vectors.__file__));")
anchor="for path in sorted(share.glob('channel-*.bin')):";assert source.count(anchor)==1
source=source.replace(anchor,"for path in sorted(share.glob('usb-event-*')):pin(path)\npin(share/'initial-reply.expected');pin(HERE/'tests/enrollment_native_vectors.py');pin(HERE/'tests/screen_native_vectors.py');pin(HERE/'tests/run_usb_screen_native.py');pin(HERE/'tests/run_host_usb_native.py')\n"+anchor)
anchor="shutil.copyfile(log,fixture/'boot.log');";assert source.count(anchor)==1
source=source.replace(anchor,"pin(HERE/'tests/usb_session_report.py')\n"+(HERE/'tests/usb_session_report.py').read_text()+'\n'+anchor)
exec(compile(source,str(Path(__file__)),'exec'))
