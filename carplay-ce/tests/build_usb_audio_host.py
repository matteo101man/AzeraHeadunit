"""Combine the independently verified USB and audio DMA models in a new D: host."""
from pathlib import Path

HERE = Path(__file__).resolve().parent
base = HERE / 'build_audio_dma_host.py'
source = base.read_text()
# Compose the DMA builder without executing it until both model inputs are pinned.
exec(compile(source[:source.rindex('exec(compile(source')], str(Path(__file__)), 'exec'))
source = source.replace('carplay-audio-dma-source', 'carplay-usb-audio-source').replace('carplay-audio-dma-host', 'carplay-usb-audio-host').replace('carplay-audio-dma-obj', 'carplay-usb-audio-obj').replace('build/audio-dma-host', 'build/usb-audio-host')
anchor = 'pins={str(p.relative_to(ROOT)):sha(p) for p in inputs};'
assert source.count(anchor) == 1
source = source.replace(anchor, """
inputs.append(ROOT/'carplay-ce/tests/build_audio_dma_host.py')
lab=TOOLS/'carplay-composite-usb'
model_path=lab/'build/validation.json';model=json.loads(model_path.read_text())
assert model['passed'] and model['baselineChecks']==4410 and model['compositeChecks']>=1002
for name,digest in model['sourceSHA256'].items():assert sha(ROOT/name)==digest,name
inputs.append(model_path)
for src,dst in [('musb_host.cpp','omap3530_musb.cpp'),('musb_ep0.h','azera_carplay_musb_ep0.h'),('descriptors.h','descriptors.h')]:
 inputs.append(lab/src);shutil.copyfile(lab/src,folder/dst);extra_generated.append(folder/dst)
for name in ['carplay-audio-host','carplay-audio-dma-host']:
 p=Path('D:/AzeraEmulators')/name/'cerf.exe'
 if p.exists():originals[str(p)]=sha(p)
""" + anchor)
source = source.replace('nominalAzeraClock=44100,', 'nominalAzeraClock=44100,simultaneousIAP2AndNCMModel=True,compositeBaselineChecks=model["baselineChecks"],compositeChecks=model["compositeChecks"],')
exec(compile(source, str(Path(__file__)), 'exec'))
