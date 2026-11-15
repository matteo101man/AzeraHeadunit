"""Open the Windows host sink before guest playback, without generating PCM/IRQs."""
from pathlib import Path
parent=Path(__file__).with_name('build_usb_audio_host.py');text=parent.read_text()
exec(compile(text[:text.rindex('exec(compile(source')],str(parent),'exec'))
source=source.replace('carplay-usb-audio-source','carplay-usb-audio-preopen-source').replace('carplay-usb-audio-host','carplay-usb-audio-preopen-host').replace('carplay-usb-audio-obj','carplay-usb-audio-preopen-obj').replace('build/usb-audio-host','build/usb-audio-preopen-host')
anchor='pins={str(p.relative_to(ROOT)):sha(p) for p in inputs};';assert source.count(anchor)==1
source=source.replace(anchor,"""
inputs.append(ROOT/'carplay-ce/tests/build_usb_audio_host.py')
prior=Path('D:/AzeraEmulators/carplay-usb-audio-host/cerf.exe');assert prior.is_file();originals[str(prior)]=sha(prior)
p=folder/'omap3530_audio_player.cpp';s=p.read_text(encoding='utf-8')
def once(a,b):
 global s
 assert s.count(a)==1,(a,s.count(a));s=s.replace(a,b)
once('constexpr UINT    kMsgStop      = WM_USER + 0x21u;', 'constexpr UINT    kMsgStop      = WM_USER + 0x21u;\\nconstexpr UINT kMsgHostPreopen = WM_USER + 0x22u;')
once('                "OMAP3530-Audio");', '''                "OMAP3530-Audio");
    char* preopen=nullptr;size_t preopen_size=0;
    if(!_dupenv_s(&preopen,&preopen_size,"CERF_AZERA_AUDIO_PREOPEN") && preopen && std::strcmp(preopen,"1")==0) sink_.Post(kMsgHostPreopen);
    std::free(preopen);''')
once('    case kMsgStart:   StartStream(); break;', '''    case kMsgHostPreopen:
        LOG(Periph,"[Azera-Audio-Host] preopen only: no PCM, DMA claim or interrupt\\\\n");
        sink_.EnsureFormat(44100,2,16,true,false);break;
    case kMsgStart:   StartStream(); break;''')
p.write_text(s,encoding='utf-8')
"""+anchor)
source=source.replace('nominalAzeraClock=44100,','nominalAzeraClock=44100,hostAudioPreopenOptIn=True,hostPreopenQueuesPCM=False,hostPreopenRaisesInterrupts=False,')
exec(compile(source,str(Path(__file__)),'exec'))
