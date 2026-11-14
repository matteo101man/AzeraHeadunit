from pathlib import Path
import subprocess,sys
SRC=Path(__file__).resolve().parent
subprocess.run([sys.executable,str(SRC/'build-launch.py')],check=True)
data=(SRC.parent/'AzeraCEAccess-v1/AzeraDesktop.exe').read_bytes()
(SRC/'payload.h').write_text('static const unsigned char payload[] __attribute__((aligned(8)))={'+','.join(str(x) for x in data)+'};\n')
subprocess.run([sys.executable,str(SRC/'build-installer.py')],check=True)
