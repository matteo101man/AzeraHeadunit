"""Car-safe (VFP-only) build of the H.264 decode benchmark, decode_test.c.

  python iphone-usb/decoder/build_bench.py

Same compiler setup as build_video.py (the car kernel rejects NEON); output
build/decode_test_vfp.exe, staged by stage_car_benchmark.py.
"""
from pathlib import Path
import re, subprocess, sys
HERE = Path(__file__).resolve().parent
FF = Path('D:/AzeraEmulators/ffmpeg-src')
src = FF / 'ffmpeg-7.1'
cfg = FF / 'video-vfp-config'; cfg.mkdir(exist_ok=True)
text = re.sub(r'^#define (HAVE_NEON|HAVE_NEON_EXTERNAL|HAVE_NEON_INLINE) 1$', r'#define \1 0', (src / 'config.h').read_text(), flags=re.M)
assert re.search(r'^#define HAVE_NEON 0$', text, re.M), 'config.h: HAVE_NEON not found'
(cfg / 'config.h').write_text(text)
lst = FF / 'h264-sources-vfp.txt'
lst.write_text(''.join(l + '\n' for l in (FF / 'h264-sources.txt').read_text().splitlines() if not re.search(r'_neon\.(S|c)$|_init_neon\.c$', l, re.I)))
imports = 'acos,asin,atan2,cosh,fclose,fgets,fopen,fread,frexp,memchr,setvbuf,sinh,sscanf,strchr,strcmp,strcpy,strcspn,strlen,strncmp,strrchr,strspn,strstr,strtod,tanh,memcpy,memset,memmove,tan,log10,sin,cos'
cmd = [sys.executable, str(HERE / 'ce_build.py'), '--out', str(HERE / 'build/decode_test_vfp.exe'), '--build', str(FF / 'obj-video-vfp'),
       '--cpu', 'cortex-a8', '--neon', '--vfp-c', '--target', 'arm-linux-musleabi', '--jobs', '12', '-I', str(cfg), '-I', str(src),
       '-D', 'HAVE_AV_CONFIG_H', '-D', 'AZERA_CE_VFP_ONLY', '-D', '_ISOC11_SOURCE', '-D', '_FILE_OFFSET_BITS=64', '-D', '_POSIX_C_SOURCE=200112', '-D', '_XOPEN_SOURCE=600',
       f'--cflags=-std=c17 -include {(HERE / "ce_compat.h").as_posix()}', '--extra-imports', imports, '--sources-file', str(lst),
       str(HERE / 'ce_libc_shim.c'), str(HERE / 'decode_test.c')]
sys.exit(subprocess.run(cmd).returncode)
