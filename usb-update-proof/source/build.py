"""Build demo, embed its bytes in installer, build CE ARM installer."""
from pathlib import Path
import sys,subprocess,json,hashlib
ROOT=Path(__file__).resolve().parents[2]
SRC=Path(__file__).resolve().parent
template=(ROOT/'usb-collector/source/build.py').read_text()
for stem in ('demo','installer'):
 code=template.replace("(SRC/'collector.c')",f"(SRC/'{stem}.c')").replace("OUT=SRC.parent/'AzeraCollector'","OUT=SRC.parent/'AzeraUsbProof'")
 code=code.replace("vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr'])","vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr']) if bss else vs")
 # A tiny demo has mostly zero PE alignment padding; retain all structural warnings.
 code=code.replace("assert not pe.get_warnings(),pe.get_warnings()","warnings=[w for w in pe.get_warnings() if not w.startswith('Byte 0x00 makes up')]; assert not warnings,warnings")
 code=code.replace("exe=OUT/'AzeraCollector.exe'",f"exe=OUT/'{'Proof' if stem=='demo' else 'AzeraUsbProof'}.exe'")
 code=code.replace("'build-validation.json'",f"'{stem}-build-validation.json'")
 runner=SRC/'build-one.py';runner.write_text(code)
 subprocess.run([sys.executable,str(runner)],check=True)
 if stem=='demo':
  data=(SRC.parent/'AzeraUsbProof/Proof.exe').read_bytes()
  (SRC/'payload.h').write_text('static const unsigned char payload[] __attribute__((aligned(8)))={'+','.join(str(x) for x in data)+'};\n')
runner.unlink()
