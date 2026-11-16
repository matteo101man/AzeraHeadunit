"""List the FFmpeg source files a configured build would compile, without make.

Evaluates libavutil/libavcodec Makefiles (plus their arm/ sub-Makefiles) against
ffbuild/config.mak: `OBJS-$(CONFIG_X) += a.o`, `NEON-OBJS-$(CONFIG_X) += ...`,
`OBJS += ...`, arch groups enabled by HAVE_NEON / HAVE_ARMV6 / HAVE_VFP etc.
  python ffmpeg_objects.py <ffmpeg-src> [lib ...]  -> prints source paths, one per line
(libraries default to libavutil libavcodec; add libavformat for demuxers)
"""
import re, sys
from pathlib import Path
src = Path(sys.argv[1])
cfg = {}
for line in (src / 'ffbuild/config.mak').read_text().splitlines():
    m = re.match(r'^(!?)([A-Z0-9_]+)=(.*)$', line)
    if m: cfg[m.group(2)] = 'yes' if (not m.group(1) and m.group(3) == 'yes') else ''
def expand(s):
    return re.sub(r'\$\(([A-Z0-9_]+)\)', lambda m: cfg.get(m.group(1), ''), s)
ARCH_GROUPS = {'ARMV5TE': 'HAVE_ARMV5TE', 'ARMV6': 'HAVE_ARMV6', 'ARMV8': 'HAVE_ARMV8', 'VFP': 'HAVE_VFP', 'NEON': 'HAVE_NEON'}
def parse(mk, base):
    objs = set(); text = mk.read_text().replace('\\\n', ' ')
    for line in text.splitlines():
        m = re.match(r'^\s*([A-Z0-9_-]+?)(?:-\$\(([A-Z0-9_]+)\))?\s*\+?=\s*(.*)$', line)
        if not m: continue
        var, cond, files = m.group(1), m.group(2), m.group(3)
        group = None
        if var == 'OBJS': group = ''
        elif var.endswith('-OBJS') and var[:-5] in ARCH_GROUPS: group = var[:-5]
        else: continue
        if cond and cfg.get(cond) != 'yes': continue
        if group and cfg.get(ARCH_GROUPS[group]) != 'yes': continue
        for f in expand(files).split():
            if f.endswith('.o'): objs.add(base + f)
    return objs
objs = set()
for lib in (sys.argv[2:] or ['libavutil', 'libavcodec']):
    objs |= parse(src / lib / 'Makefile', lib + '/')
    arch = src / lib / 'arm' / 'Makefile'
    if arch.exists(): objs |= parse(arch, lib + '/')
    # Codec sub-directories with their own Makefile (e.g. libavcodec/aac, vvc); objects are lib-relative.
    for mk in sorted((src / lib).glob('*/Makefile')):
        if mk.parent.name not in ('arm', 'aarch64', 'x86', 'ppc', 'mips', 'loongarch', 'riscv', 'tests', 'bsf', 'neon'):
            objs |= parse(mk, lib + '/')
out = []
for o in sorted(objs):
    stem = src / o[:-2]
    for ext in ('.c', '.S'):
        if stem.with_suffix(ext).exists(): out.append(str(stem.with_suffix(ext)).replace('\\', '/')); break
    else: print('# missing source for', o, file=sys.stderr)
print('\n'.join(out))
