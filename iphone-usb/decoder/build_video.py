"""Build AzeraIPhoneVideo.exe (FFmpeg H.264 decoder + video_main.c + audio_play.c)
for the head unit, VFP only, with no NEON anywhere.

The car's CE kernel enables the FP unit lazily, and its trap does not recognise
NEON instructions. A NEON instruction that is the first FP instruction after a
thread switch kills the process with 0xC000001D (see build_music.py). The 2.0.5
car run hit exactly this: AzeraIPhoneVideo.exe logged "start" and then
"has a serious error and must shut down" within 2 s, before any video arrived.
The earlier NEON build had only ever run in the emulator.

It uses the same recipe as build_music.py:
  - C is compiled for cortex-a8 without NEON, -mfpu=vfpv3 (ce_build --vfp-c).
  - FFmpeg sees a config.h with HAVE_NEON* 0 (video-vfp-config, first on -I),
    and its *_neon sources are left out (h264-sources-vfp.txt).
  - memcpy/memset/memmove/sin/cos/tan/log10 come from coredll (ce_libc_shim.c,
    AZERA_CE_VFP_ONLY).
  - video_main.c forces FFmpeg's CPU flags to ARMv6/VFPv3.
This is slower than NEON. The decoder already skips the loop filter and jumps
from keyframe to keyframe when it falls behind.

  python iphone-usb/decoder/build_video.py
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
cmd = [sys.executable, str(HERE / 'ce_build.py'), '--out', str(HERE / 'build/AzeraIPhoneVideo.exe'), '--build', str(FF / 'obj-video-vfp'),
       '--cpu', 'cortex-a8', '--neon', '--vfp-c', '--target', 'arm-linux-musleabi', '--jobs', '12', '-I', str(cfg), '-I', str(src),
       '-D', 'HAVE_AV_CONFIG_H', '-D', 'AZERA_CE_VFP_ONLY', '-D', '_ISOC11_SOURCE', '-D', '_FILE_OFFSET_BITS=64', '-D', '_POSIX_C_SOURCE=200112', '-D', '_XOPEN_SOURCE=600',
       f'--cflags=-std=c17 -include {(HERE / "ce_compat.h").as_posix()}', '--extra-imports', imports, '--sources-file', str(lst),
       str(HERE / 'ce_libc_shim.c'), str(HERE / 'audio_play.c'), str(HERE / 'video_main.c')]
sys.exit(subprocess.run(cmd).returncode)
