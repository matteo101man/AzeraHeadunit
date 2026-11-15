"""Resident UI + USB enrollment + committed encrypted screen TCP + live unplug."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
base=(HERE/'tests/run_host_usb_native.py').read_text()
exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
host_driver,host_probe=migrate_driver,migrate_probe

def migrate_driver(here,expand,pin,helpers):
 s=host_driver(here,expand,pin,helpers)
 production='\n'.join(expand(here/n) for n in ['screen-stream.c','bplist-view.c','screen-offer.c','screen-stream-ip6.c','screen-setup.c'])
 s=s.replace('typedef uint32_t U32;',production+'\ntypedef uint32_t U32;',1)
 p=here/'tests/ce-usb-screen-helper.c';pin(p)
 s=s.replace('static int store_begin(void){',p.read_text()+'\nstatic int store_begin(void){',1)
 anchor='if(cp_channel_ip6_begin(&rtsp,epoch,1,&generation,&cfg))return CP_CSM_INVALID;'
 assert s.count(anchor)==1
 s=s.replace(anchor,anchor+'{CP_SCREEN_SETUP_CONFIG media_cfg={1,2,1,45400,&generation,screen_body,screen_plain,sizeof screen_body};screen_record[3]=cp_screen_setup_bind(&screen,&rtsp.protocol,epoch,&media_cfg)==0;if(!screen_record[3])return CP_CSM_INVALID;}')
 s=s.replace(' }return 0;}',' }if(!screen_pump())return CP_CSM_DEAD;if(epoch==3&&screen_ready&&GetFileAttributesW(L("\\\\DiskB\\\\usb-screen-unplug-ready-3.bin"))!=0xffffffffu)projection_done=1;return 0;}',1)
 s=s.replace('fixture_zero(&link,sizeof link);','fixture_zero(screen_record,sizeof screen_record);screen_ready=0;screen_record[0]=0x55565a41;screen_record[1]=1;screen_record[2]=epoch;fixture_zero(&link,sizeof link);',1)
 anchor='cp_channel_ip6_stop(&rtsp);app_record[9]=';assert s.count(anchor)==1
 s=s.replace(anchor,'screen_before_stop();cp_channel_ip6_stop(&rtsp);screen_after_stop();app_record[9]=')
 s=s.replace('network_end();closed[26]=','screen_record[20]=cp_ip6_tcp_state(2,&tcp_error)==CP_TCP_UNUSED;network_end();closed[26]=',1)
 anchor='app_record[12]=closed[14]';assert s.count(anchor)==1
 s=s.replace(anchor,'screen_record[21]=closed[14]&&closed[15]&&closed[16]&&closed[17]&&closed[28]&&closed[29];save_cycle(L("\\\\DiskB\\\\usb-screen-state-"),screen_record);'+anchor)
 return s.replace('projection_done','control_phase_ready')

def migrate_probe(s,here,expand):
 s=host_probe(s,here,expand)
 a=[e['requestBytes'] for e in vector_meta['epochs']];b=[e['responseBytes'] for e in vector_meta['epochs']]
 s=s.replace('typedef uint32_t U32;','typedef uint32_t U32;static const U32 media_request_bytes[]={'+','.join(map(str,a))+'},media_response_bytes[]={'+','.join(map(str,b))+'};',1)
 return s.replace('(epoch==1?1301:534)','media_request_bytes[epoch-1]').replace('(epoch==1?1912:1008)','media_response_bytes[epoch-1]').replace('values[29]&&values[30]&&values[31]==epoch','values[29]&&(values[30]==(epoch!=3))&&values[31]==epoch')

source=source.replace('host-usb','usb-screen')
source=source.replace('import enrollment_native_vectors as vectors','import usb_screen_vectors as vectors')
start=source.index("assert [(e['requestBytes']");end=source.index(";pin(share/'info-expected-body.bin')",start)
source=source[:start]+"assert [e['requests'] for e in vector_meta['epochs']]==[12,9,8] and vector_meta['requests']==29 and vector_meta['infoBodyBytes']==281"+source[end:]
source=source.replace("linux_source=HERE/'tests/linux-enrollment-peer.py'","linux_source=HERE/'tests/linux-enrollment-peer.py'")
anchor='linux_text=linux_source.read_text();';assert source.count(anchor)==1
source=source.replace(anchor,"from build_usb_screen_peer import compose\npin(HERE/'tests/build_usb_screen_peer.py');linux_text=compose(linux_source.read_text());")
source=source.replace("for path in sorted(share.glob('channel-*.bin')):","for path in sorted((share/'screen-fixture').glob('*')):pin(path)\nfor path in sorted(share.glob('channel-*.bin')):")
source=source.replace('sent=2369,received=3928','sent=vector_meta[\'requestBytes\'],received=vector_meta[\'responseBytes\']').replace('requests=24,options=6','requests=29,options=6').replace('encryptedRequests=9,unavailableMedia=3','encryptedRequests=14,unavailableMedia=0,screenSetups=3,screenTeardowns=2,invalidMedia=3,screenConnections=3,screenClosed=3,screenFrames=18,heldFrames=1')
source=source.replace('n=10 if epoch==1 else 7','n=vector_meta[\'epochs\'][epoch-1][\'requests\']')
source=source.replace('[1,1,0,0,2,n,n,1,1,1,1,1]','[1,1,0,0,2,n,n,int(epoch!=3),int(epoch!=3),1,1,int(epoch!=3)]')
source=source.replace('nativeRTSPRequests=24','nativeRTSPRequests=29').replace('encryptedRTSPRequests=9','encryptedRTSPRequests=14')
anchor="shutil.copyfile(log,fixture/'boot.log');";assert source.count(anchor)==1
source=source.replace(anchor,"""screen_records=[words(f'usb-screen-state-{i}.bin') for i in [1,2,3]]
screen_ok=True
for epoch,r in enumerate(screen_records,1):
 live=int(epoch==3);screen_ok=screen_ok and r[:7]==[0x55565a41,1,epoch,1,1,6,1] and r[8]==96586 and r[9:16]==[1-live,live,live,live,live,live,live] and r[16:22]==[1]*6 and r[22]==(23872 if live else 0) and r[23]==0 and r[24]==1
 for i in range(1,7):
  p=share/f'usb-screen-frame-{epoch}-{i}.bin';screen_ok=screen_ok and p.is_file() and p.read_bytes()==(share/'screen-fixture'/f'frame-{i}.expected').read_bytes()
 p=share/f'usb-screen-config-{epoch}.bin';screen_ok=screen_ok and p.is_file() and p.read_bytes()==(share/'screen-fixture'/'config.expected').read_bytes()
passed=passed and screen_ok;report['passed']=bool(passed);report['screenRecords']=screen_records;report['nativeUSBScreenReceiverTested']=bool(screen_ok);report['heldFrameUnplugTested']=bool(screen_ok);report['nativeCarPlaySessionEstablished']=False;report['scope']='Native CE resident service and UI, USB iAP2/NCM, SRP enrollment and two trusted reconnects, 29 RTSP requests, three committed screen SETUP connections and 18 authenticated H264 frames. Third USB unplug occurs with a seventh authenticated frame held and control still active. Private ROM/USB host, synthetic MFi and deterministic phone credentials. File consumer; no CE video decoder, physical phone or production CarPlay claim.'
"""+anchor)
exec(compile(source,str(Path(__file__)),'exec'))

