"""Build AzeraMusic.exe (FFmpeg audio decoders + music_main.c) for the head unit.

VFP only, no NEON anywhere: the car's CE kernel enables the FP unit lazily and
its trap does not recognise NEON instructions, so a NEON instruction that is the
first FP instruction after a thread switch kills the process with 0xC000001D
(AzeraMusic 1.5.0-1.8.0 crash dumps: vmov.i32 in a struct zeroing and in
compiler_rt's __aeabi_l2d). Therefore:
  - C is compiled for cortex-a8 minus NEON with -mfpu=vfpv3 (ce_build --vfp-c),
  - FFmpeg sees a config.h with HAVE_NEON* 0 (audio-vfp-config, first on -I),
    and its *_neon sources are left out (audio-sources-vfp.txt),
  - memcpy/memset/memmove/sin/cos/tan/log10 come from coredll, and the int64->
    double helpers from coredll's __i64tod/__u64tod (ce_libc_shim.c,
    AZERA_CE_VFP_ONLY), so none of zig's NEON runtime code is linked,
  - music_main.c forces FFmpeg's CPU flags to ARMv6/VFPv3.

  python iphone-usb/decoder/build_music.py
  python iphone-usb/decoder/stream_arm_test.py --before <previous exe>   # ARM test: streams + file playback
"""
from pathlib import Path
import re, subprocess, sys
HERE = Path(__file__).resolve().parent
FF = Path('D:/AzeraEmulators/ffmpeg-src')
src = FF / 'audio/ffmpeg-7.1'
cfg = FF / 'audio-vfp-config'; cfg.mkdir(exist_ok=True)
(cfg / 'config.h').write_text(re.sub(r'^#define (HAVE_NEON|HAVE_NEON_EXTERNAL|HAVE_NEON_INLINE) 1$', r'#define \1 0', (src / 'config.h').read_text(), flags=re.M))
lst = FF / 'audio-sources-vfp.txt'
lst.write_text(''.join(l + '\n' for l in (FF / 'audio-sources.txt').read_text().splitlines() if not re.search(r'_neon\.(S|c)$|_init_neon\.c$', l, re.I)))
imports = 'acos,asin,atan2,cosh,fclose,fgets,fopen,fread,frexp,memchr,setvbuf,sinh,sscanf,strchr,strcmp,strcpy,strcspn,strlen,strncmp,strrchr,strspn,strstr,strtod,tanh,atoi,qsort,memcpy,memset,memmove,tan,log10,sin,cos'
cmd = [sys.executable, str(HERE / 'ce_build.py'), '--out', str(HERE / 'build/AzeraMusic.exe'), '--build', str(FF / 'obj-audio-vfp'),
       '--cpu', 'cortex-a8', '--neon', '--vfp-c', '--target', 'arm-linux-musleabi', '--jobs', '12', '-I', str(cfg), '-I', str(src),
       '-D', 'HAVE_AV_CONFIG_H', '-D', 'AZERA_CE_VFP_ONLY', '-D', '_ISOC11_SOURCE', '-D', '_FILE_OFFSET_BITS=64', '-D', '_POSIX_C_SOURCE=200112', '-D', '_XOPEN_SOURCE=600',
       f'--cflags=-std=c17 -include {(HERE / "ce_compat.h").as_posix()}', '--extra-imports', imports, '--sources-file', str(lst),
       str(HERE / 'ce_libc_shim.c'), str(HERE / 'music_main.c')]
sys.exit(subprocess.run(cmd).returncode)
