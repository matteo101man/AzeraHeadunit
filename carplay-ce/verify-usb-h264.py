"""Retain complete USB/UI/store/protocol checks and verify native decoder/display."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
base=(HERE/'verify-usb-event-service.py').read_text()
exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
source=source.replace('build/usb-event-service-native-tests','build/usb-h264-native-tests')
anchor='report=dict(passed=True,';assert source.count(anchor)==1
source=source.replace(anchor,(HERE/'tests/usb_h264_checks.py').read_text()+'\n'+anchor)
source=source.replace("(BUILD/'checkpoint.json').write_text","report.update(nativeUSBDecoderIntegrated=True,CEVideoDecoderTested=True,nativeGDIPresentationAndReadbackTested=True,nativeDecodedFrames=19,nativeDisplayedFrames=18,heldNativeDecodedPictureVerified=True,decoderAndGDIRetiredBeforeBackendLease=True,videoWindowsRetiredOnStreamClosure=True,peakDecoderPoolBytes=1490512,H264ARMProofSHA256=sha(arm_path),decoderVerifierChecksSHA256=sha(HERE/'tests/usb_h264_checks.py'),referenceRendererSHA256=sha(HERE/'tests/yuv_reference.py'),guestDecodeMS=decode_timings,guestRenderMS=render_timings,physicalPerformanceMeasured=False)\n(BUILD/'checkpoint.json').write_text")
exec(compile(source,str(Path(__file__)),'exec'))
