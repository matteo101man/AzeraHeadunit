"""Keep the clock checkpoint intact; build the half/frame model in a new D: tree."""
from pathlib import Path
HERE=Path(__file__).parent;base=HERE/'build_audio_clock_host.py';source=base.read_text()
source=source.replace('carplay-audio-source','carplay-audio-dma-source').replace('carplay-audio-host','carplay-audio-dma-host').replace('carplay-audio-obj','carplay-audio-dma-obj').replace('build/audio-clock-host','build/audio-dma-host')
anchor='for p in [folder/header.name,folder/player.name,folder/mcbsp.name,folder/profile.name]:';assert source.count(anchor)==1
source=source.replace(anchor,"from apply_audio_dma_host import patch\ninputs.append(ROOT/'carplay-ce/tests/build_audio_clock_host.py')\nextra_generated=patch(folder,BASE,inputs)\n"+anchor)
source=source.replace("folder/profile.name,SOURCE/'cerf/cerf.vcxproj']}","folder/profile.name,SOURCE/'cerf/cerf.vcxproj',*extra_generated]}")
source=source.replace("nominalAzeraClock=44100,","nominalAzeraClock=44100,originalDriverHalfFramesModeled=True,readOnlyCaptureOptIn=True,")
exec(compile(source,str(Path(__file__)),'exec'))
