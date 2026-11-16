"""Apply the Windows CE changes to a configured FFmpeg 7.1 tree (idempotent).

  python ffmpeg_ce_patch.py <ffmpeg-7.1 dir>

Windows CE on the head unit runs with SCTLR.A set, so every unaligned load or
store faults. FFmpeg's ARM assembly is written for Linux (unaligned allowed), so:
  * the few NEON/ARM routines that touch unaligned addresses are not installed;
    FFmpeg's C versions (built with +strict_align) run instead;
  * movrel uses an inline literal word (the CE PE loader applies HIGHLOW
    relocations, not MOVW/MOVT, and LLVM turns `ldr rX, =sym` into MOVW/MOVT);
  * config.h: no PIC, no fast-unaligned, CE's _aligned_malloc for av_malloc.
"""
import re, sys
from pathlib import Path
src = Path(sys.argv[1])
TAG = '; /* Azera CE: unaligned access on CE; C version */'

def edit(rel, fn):
    p = src / rel; s = open(p, newline='').read(); n = fn(s)
    if n != s: open(p, 'w', newline='').write(n); print('patched', rel)
    else: print('unchanged', rel)

def drop(lines):
    def fn(s):
        for l in lines:
            pat = re.compile(r'^(\s*)(' + re.escape(l) + r')$', re.M)
            if pat.search(s): s = pat.sub(lambda m: m.group(1) + TAG + ' // ' + m.group(2), s, count=1)
            else: assert TAG + ' // ' + l in s, (l, 'not found')
        return s
    return fn

edit('libavcodec/arm/h264chroma_init_arm.c', drop([
    'c->put_h264_chroma_pixels_tab[1] = ff_put_h264_chroma_mc4_neon;',
    'c->put_h264_chroma_pixels_tab[2] = ff_put_h264_chroma_mc2_neon;',
    'c->avg_h264_chroma_pixels_tab[1] = ff_avg_h264_chroma_mc4_neon;',
    'c->avg_h264_chroma_pixels_tab[2] = ff_avg_h264_chroma_mc2_neon;']))
edit('libavcodec/arm/h264dsp_init_arm.c', drop([
    'c->h264_h_loop_filter_luma   = ff_h264_h_loop_filter_luma_neon;',
    'c->h264_h_loop_filter_chroma = ff_h264_h_loop_filter_chroma_neon;',
    'c->h264_h_loop_filter_chroma = ff_h264_h_loop_filter_chroma422_neon;']))
edit('libavcodec/arm/h264pred_init_arm.c', drop([
    'h->pred8x8[PLANE_PRED8x8] = ff_pred8x8_plane_neon;']))

def movrel(s):
    bs = chr(92)
    s = s.replace('#elif HAVE_ARMV6T2_EXTERNAL && !defined(__APPLE__)',
                  '#elif 0 /* Azera CE: literal pools only; the PE loader applies HIGHLOW relocs, not MOVW/MOVT */', 1)
    old = f'#else\n        ldr             {bs}rd, ={bs}val\n#endif\n.endm'
    new = (f'#else\n        /* Azera CE: explicit inline literal; LLVM turns ldr= into MOVW/MOVT on ARMv7 */\n'
           f'        ldr             {bs}rd, .Lmovrel{bs}@\n        b               .Lmovrel_end{bs}@\n        .balign 4\n'
           f'.Lmovrel{bs}@:\n        .long           {bs}val\n.Lmovrel_end{bs}@:\n#endif\n.endm')
    assert s.count(old) >= 1 or 'Azera CE: explicit inline literal' in s, 'movrel macro changed'
    return s.replace(old, new)  # movrel and movrelx; idempotent
edit('libavutil/arm/asm.S', movrel)

def config(s):
    for name, val in (('HAVE_FAST_UNALIGNED', '0'), ('HAVE_POSIX_MEMALIGN', '0'), ('HAVE_MEMALIGN', '0'), ('HAVE_ALIGNED_MALLOC', '1'), ('CONFIG_PIC', '0')):
        s = re.sub(r'^#define ' + name + r' \d.*$', f'#define {name} {val} /* CE: patched by iphone-usb/decoder */', s, count=1, flags=re.M)
    return s
edit('config.h', config)
