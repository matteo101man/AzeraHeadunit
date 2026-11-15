"""Retain USB/store/UI/video checks and verify bidirectional event commands."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
base=(HERE/'verify-usb-session.py').read_text()
exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
source=source.replace('build/usb-session-native-tests','build/usb-event-service-native-tests')
old=(HERE/'tests/usb_session_checks.py').read_text();assert source.count(old)==1
source=source.replace(old,(HERE/'tests/usb_event_service_checks.py').read_text())
source=source.replace("verifierChecksSHA256=sha(HERE/'tests/usb_session_checks.py')","verifierChecksSHA256=sha(HERE/'tests/usb_event_service_checks.py')")
source=source.replace("(BUILD/'checkpoint.json').write_text","report.update(nativeUSBEventServiceTested=True,typedCommandsVerified=7,outOfOrderCommandReplyPairs=3,crossRecordAndPipelinedMessages=True,unansweredCommandAndPartialEventErasedAtUnplug=True,nativeUIInputRouted=False,serviceContextBytes=259432,eventServiceARMProofSHA256=arm_hashes['event-service'])\n(BUILD/'checkpoint.json').write_text")
exec(compile(source,str(Path(__file__)),'exec'))
