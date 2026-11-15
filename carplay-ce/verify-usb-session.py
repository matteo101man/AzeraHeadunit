"""Retain independent USB/store/UI/video checks and verify full session channels."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
base=(HERE/'verify-usb-screen.py').read_text()
exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
source=source.replace('build/usb-screen-native-tests','build/usb-session-native-tests')
source=source.replace("proof['nativeRTSPRequests']==29","proof['nativeRTSPRequests']==34").replace("proof['encryptedRTSPRequests']==14","proof['encryptedRTSPRequests']==19").replace("vm['requests']==29","vm['requests']==34").replace("vm['encryptedRequests']==14","vm['encryptedRequests']==19")
source=source.replace('requests=29,options=6','requests=34,options=6').replace('encryptedRequests=14,unavailableMedia=0','encryptedRequests=19,unavailableMedia=0')
assert source.count('heldFrames=1,setupMessages')==1
source=source.replace('heldFrames=1,setupMessages','heldFrames=1,initialSetups=3,fullTeardowns=2,eventConnections=3,eventClosed=3,eventReplies=6,heldEvents=1,setupMessages')
source=source.replace('encryptedRTSPRequests=14,RTSPRequests=29','encryptedRTSPRequests=19,RTSPRequests=34')
source=source.replace("'cp_screen_setup_bind(&screen,&rtsp.protocol,epoch,&media_cfg)'", "'cp_session_setup_bind(&session,&rtsp.protocol,epoch,&media_cfg)'")
anchor='report=dict(passed=True,';assert source.count(anchor)==1
source=source.replace(anchor,(HERE/'tests/usb_session_checks.py').read_text()+'\n'+anchor)
source=source.replace("(BUILD/'checkpoint.json').write_text", "report.update(nativeUSBInitialSessionTested=True,initialSessions=3,nativeTimingEventsScreenOverUSBTogether=True,encryptedEventRequestsAcknowledged=6,heldEventAndFrameAtUnplug=True,allChannelsRetiredBeforeBackendLease=True,timingReplies=linux['timing']['replies'],eventApplicationDispatchImplemented=False,sessionContextBytes=203744,sessionARMProofSHA256=arm_hashes,verifierChecksSHA256=sha(HERE/'tests/usb_session_checks.py'),scope=proof['scope'])\n(BUILD/'checkpoint.json').write_text")
exec(compile(source,str(Path(__file__)),'exec'))
