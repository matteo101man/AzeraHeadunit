"""Retain paired USB/session/event checks; verify actual main UI video pixels."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
base=(HERE/'verify-usb-event-service.py').read_text()
exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
source=source.replace('build/usb-event-service-native-tests','build/usb-main-video-tests')
anchor='report=dict(passed=True,';assert source.count(anchor)==1;source=source.replace(anchor,(HERE/'tests/usb_main_video_checks.py').read_text()+'\n'+anchor)
source=source.replace("(BUILD/'checkpoint.json').write_text","report.update(normalGMarketLiveUSBVideoTested=True,nativeUSBDecoderIntegrated=True,nativeUIReadbackTested=True,nativeDecodedFrames=19,mainUIDisplayedFrames=18,viewport=[100,60,600,360],UIViewportRGB565SHA256=UI_hashes,pageRGB565SHA256=page_hashes,heldNativeDecodedPictureVerified=True,videoWithdrawnOnStreamClosure=True,frameWriterRetiredBeforeBackendLease=True,guestDecodeMS=native_decode,guestConvertMS=native_convert,physicalPerformanceMeasured=False,writerARMProofSHA256=sha(HERE/'build/frame-writer-tests/validation.json'),videoVerifierChecksSHA256=sha(HERE/'tests/usb_main_video_checks.py'),referenceRendererSHA256=sha(HERE/'tests/yuv_reference.py'))\n(BUILD/'checkpoint.json').write_text")
exec(compile(source,str(Path(__file__)),'exec'))
