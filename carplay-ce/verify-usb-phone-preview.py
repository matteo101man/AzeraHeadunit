"""Verify actual native dashboard pixels, retaining USB/audio/crypto checks."""
from pathlib import Path
parent=Path(__file__).with_name('verify-usb-audio.py');text=parent.read_text()
exec(compile(text[:text.rindex('exec(compile(source')],str(parent),'exec'))
source=source.replace('build/usb-audio-live-tests','build/usb-phone-preview-tests')
source=source.replace('record[8]==96586',"record[8]==sum(vm['video']['frameBytes'])").replace('23872 if live else 0',"vm['video']['frameBytes'][0] if live else 0")
anchor="(BUILD/'checkpoint.json').write_text";assert source.count(anchor)==1
source=source.replace(anchor,"""assert proof['phoneDashboardPreviewTested'] and proof['syntheticPhoneVisibleLabel'] and not proof['diagnosticBarsUsed']
assert video['content']=='simulated-phone-dashboard' and video['artwork']['visibleLabel']=='SIMULATED PHONE' and not video['artwork']['liveNavigation'] and not video['artwork']['liveMedia']
for n,h in video['artwork']['sourceSHA256'].items():assert sha(ROOT/n)==h,n
from PIL import Image
page=(share/'usb-main-page-1.bin').read_bytes();assert len(page)==800*480*2;rgb=bytearray()
for (v,) in struct.iter_unpack('<H',page):rgb.extend((((v>>11)&31)*255//31,((v>>5)&63)*255//63,(v&31)*255//31))
native_page=BUILD/'native-page.png';Image.frombytes('RGB',(800,480),bytes(rgb)).save(native_page)
report.update(phoneDashboardPreviewTested=True,syntheticPhoneVisibleLabel=True,diagnosticBarsUsed=False,previewNativePageSHA256=sha(native_page),phoneUIIsSimulated=True,actualPhoneAppsImplemented=False)
"""+anchor)
exec(compile(source,str(Path(__file__)),'exec'))
