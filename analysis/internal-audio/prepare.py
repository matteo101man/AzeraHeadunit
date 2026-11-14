"""Create an isolated Ghidra corpus for the owner's internal audio libraries."""
from pathlib import Path
import re, shutil, subprocess, sys
HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
prior=ROOT/'analysis/bluetooth-re'
HERE.mkdir(exist_ok=True)
source=(prior/'inventory.py').read_text()
files=['My Device/DiskA/application/AV/LibMMCodec.dll',
       'analysis/firmware/os-extracted/fs/Windows/saf7730wav.dll',
       'analysis/firmware/os-extracted/fs/Windows/mcbsp.dll',
       'analysis/firmware/os-extracted/fs/Windows/waveapi.dll']
a=source.index('FILES = [');b=source.index('\n\ndef dump(',a)
source=source[:a]+'FILES = '+repr(files)+'\nANCHORS = {}\n'+source[b:]
source=source.replace("ROOT/'My Device/DiskA'/rel",'ROOT/rel')
(HERE/'inventory.py').write_text(source)
subprocess.run([sys.executable,str(HERE/'inventory.py')],check=True)
shutil.copyfile(prior/'ordinal-maps.json',HERE/'ordinal-maps.json')
(HERE/'scripts').mkdir(exist_ok=True)
for p in (prior/'scripts').glob('*.java'):shutil.copyfile(p,HERE/'scripts'/p.name)
runner=(prior/'run_corpus.py').read_text().replace("tool=HERE/'tools/ghidra_12.1.4_PUBLIC/support/analyzeHeadless.bat'", "tool=HERE.parent/'bluetooth-re/tools/ghidra_12.1.4_PUBLIC/support/analyzeHeadless.bat'")
runner=runner.replace("'AzeraBluetooth'","'AzeraInternalAudio'")
(HERE/'run_corpus.py').write_text(runner)
shutil.copyfile(prior/'query.py',HERE/'query.py')
print('Prepared isolated audio corpus')
