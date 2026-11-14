"""Build only the USB-log repair; preserve the v7 plugin and package."""
from pathlib import Path
import subprocess,sys
ROOT=Path(__file__).resolve().parents[2];SRC=Path(__file__).resolve().parent
data=(SRC.parent/'AzeraSkyMenu-v10/MatMessage.dll').read_bytes()
(SRC/'payload.h').write_text('static const unsigned char payload[] __attribute__((aligned(8)))={'+','.join(str(x) for x in data)+'};\n')
code=(ROOT/'usb-collector/source/build.py').read_text().replace("(SRC/'collector.c')","(SRC/'installer.c')").replace("OUT=SRC.parent/'AzeraCollector'","OUT=SRC.parent/'AzeraSkyMenu-v10'").replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraMenuInstall.exe'").replace("'build-validation.json'","'v10-installer-build-validation.json'")
runner=SRC/'build-one.py';runner.write_text(code)
subprocess.run([sys.executable,str(runner)],check=True)
