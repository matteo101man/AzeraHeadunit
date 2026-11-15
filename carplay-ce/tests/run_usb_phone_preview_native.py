"""Visible simulated phone dashboard through real USB/crypto/H264/native UI."""
from pathlib import Path
parent=Path(__file__).with_name('run_usb_audio_native.py');text=parent.read_text()
exec(compile(text[:text.rindex('exec(compile(source')],str(parent),'exec'))
source=source.replace('usb-audio-live-tests','usb-phone-preview-tests').replace("('usb-audio-live-'+str(time.time_ns()))","('usb-phone-preview-'+str(time.time_ns()))").replace("tag='usb-audio-live'","tag='usb-phone-preview'").replace('azera-usb-audio-live-boot.log','azera-usb-phone-preview-boot.log').replace("'usb-audio-live-native-host'","'usb-phone-preview-native-host'")
source=source.replace('import usb_audio_native_vectors as vectors','import usb_phone_preview_vectors as vectors')
source=change(source,"pin(Path(vectors.__file__));vector_meta=vectors.create(share,oracle,plist_oracle)","pin(Path(vectors.__file__));vector_meta=vectors.create(share,oracle,plist_oracle)\nfor name in ['draw_phone_preview.py','phone_preview_vectors.py','usb_audio_native_vectors.py','run_usb_audio_native.py']:pin(HERE/'tests'/name)\nfor n,h in vector_meta['video']['artwork']['sourceSHA256'].items():assert sha(ROOT/n)==h;pins[n]=h")
source=source.replace('r[8]==96586',"r[8]==sum(vector_meta['video']['frameBytes'])").replace('(23872 if live else 0)',"(vector_meta['video']['frameBytes'][0] if live else 0)")
source=change(source,'report.update(passed=passed,combinedUSBAudioHostTested=True,','report.update(phoneDashboardPreviewTested=bool(passed),syntheticPhoneVisibleLabel=True,diagnosticBarsUsed=False,passed=passed,combinedUSBAudioHostTested=True,')
exec(compile(source,str(Path(__file__)),'exec'))
