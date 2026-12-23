"""Build a CE ARM executable from C (and assembly) sources, CE-PE packaged like
usb-sky-menu/source-local/base/build-exe.py, but with selectable CPU/FPU so code
can target the head unit's Cortex-A8 (ARMv7-A, VFPv3, NEON).

  python ce_build.py --out probe.exe [--cpu cortex-a8 --neon] [-I dir]... [-D X]... src.c [more.c|.S]...

Imports: every `extern ... name(` declared in the sources resolves to coredll.dll.
Entry point: CollectorEntry. Floating point uses the soft-float ABI with
hardware instructions (-mfloat-abi=softfp), matching CE's ARM calling convention.
"""
from pathlib import Path
import argparse, re, struct, subprocess, sys
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'analysis' / 'collector-tools'))
from elftools.elf.elffile import ELFFile
import pefile
ZIG = ROOT / 'analysis' / 'collector-tools' / 'ziglang' / 'zig.exe'
BASE = 0x10000

ap = argparse.ArgumentParser()
ap.add_argument('--out', required=True); ap.add_argument('--cpu', default='arm7tdmi'); ap.add_argument('--neon', action='store_true')
ap.add_argument('--vfp-c', action='store_true', help='with --neon: compile C for VFPv3 only (no NEON); .S files keep NEON. The car CE kernel enables the FP unit lazily and does not recognise NEON instructions in that trap (AzeraMusic crashed with 0xC000001D on vmov.i32)')
ap.add_argument('-I', action='append', default=[]); ap.add_argument('-D', action='append', default=[]); ap.add_argument('-O', default='2')
ap.add_argument('--build', default=None); ap.add_argument('--extra-imports', default='', help='comma-separated coredll imports used only from assembly')
ap.add_argument('--target', default='arm-freestanding-eabi', help='compile target (arm-linux-musleabi for code that needs C headers)')
ap.add_argument('--cflags', default='', help='extra compiler flags (one string)'); ap.add_argument('--jobs', type=int, default=8)
ap.add_argument('--sources-file', action='append', default=[], help='file listing more sources, one per line')
ap.add_argument('--list-unresolved', action='store_true', help='print undefined symbols and stop')
ap.add_argument('sources', nargs='*')
a = ap.parse_args()
zcpu = a.cpu.replace('-', '_') + ('+no_movt+strict_align' if a.cpu != 'arm7tdmi' else '')  # Zig CPU syntax; literal pools only (no movw/movt relocations); CE traps unaligned accesses
out = Path(a.out).resolve(); build = Path(a.build).resolve() if a.build else out.parent / ('build-' + out.stem); build.mkdir(parents=True, exist_ok=True)
srcs = [Path(s).resolve() for s in a.sources]
for lst in a.sources_file:
    srcs += [Path(l.strip()).resolve() for l in Path(lst).read_text().splitlines() if l.strip() and not l.startswith('#')]

def align(n, k): return (n + k - 1) & ~(k - 1)
names = []
for s in srcs:
    if (s.suffix == '.c' or s.suffix == '.h') and 'ffmpeg' not in str(s).lower():
        names += re.findall(r'extern\s+[^;\n]*?\b(\w+)\s*\(', s.read_text(encoding='utf-8', errors='replace'))
names += [n for n in a.extra_imports.split(',') if n]
names = list(dict.fromkeys(names))
asm = ['.syntax unified', '.arm', '.section .text.api,"ax",%progbits']
for i, name in enumerate(names):
    asm += [f'.global {name}', f'.type {name},%function', f'{name}:', f'ldr ip, =iat_{i}', 'ldr ip, [ip]', 'bx ip', '.ltorg']
# Process entry stub: CE starts threads with SP only 4-byte aligned, but ARMv7
# code compiled here keeps 64/128-bit values on the stack with NEON/VFP stores
# and CE faults on unaligned access, so realign SP before any C code runs.
asm += ['.section .text.entry,"ax",%progbits', '.global __ce_entry', '.type __ce_entry,%function', '__ce_entry:', 'bic sp, sp, #15', 'b CollectorEntry']
asm += ['.section .idata,"aw",%progbits', '.balign 8', 'imports:',
        '.long ilt-0x10000,0,0,dllname-0x10000,iat-0x10000', '.long 0,0,0,0,0', 'ilt:']
asm += [f'.long hint_{i}-0x10000' for i in range(len(names))] + ['.long 0', 'iat:']
for i in range(len(names)): asm += [f'iat_{i}:', f'.long hint_{i}-0x10000']
asm += ['.long 0', 'dllname:', '.asciz "coredll.dll"']
for i, name in enumerate(names): asm += ['.balign 2', f'hint_{i}:', '.short 0', f'.asciz "{name}"']
(build / 'imports.s').write_text('\n'.join(asm) + '\n')
(build / 'layout.ld').write_text('''ENTRY(__ce_entry)
SECTIONS {
 . = 0x11000;
 .text : { *(.text*) *(.rodata*) }
 . = ALIGN(4096);
 .data : { *(.data*) }
 .bss : { *(.bss*) *(COMMON) }
 . = ALIGN(4096);
 .idata : { *(.idata) }
 /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment*) *(.note*) }
}
''')
cpu = ['-target', a.target, f'-mcpu={zcpu}', '-marm']
if a.neon: cpu += ['-mfpu=neon', '-mfloat-abi=softfp']
cpu_c = ['-target', a.target, f'-mcpu={zcpu.replace("cortex_a8", "cortex_a8-neon")}', '-marm', '-mfpu=vfpv3', '-mfloat-abi=softfp'] if a.vfp_c else cpu
def run(args, check=True):
    r = subprocess.run(args, cwd=build, capture_output=True, text=True)
    if r.returncode and check: raise SystemExit(' '.join(args[:6]) + '...\n' + r.stdout + r.stderr)
    if r.stderr.strip() and not r.returncode: print(r.stderr[-2000:])
    return r
import hashlib, shlex
from concurrent.futures import ThreadPoolExecutor
free = a.target.startswith('arm-freestanding')
base_flags = [f'-O{a.O}', '-fno-pic', '-fno-pie', '-fno-stack-protector', '-fno-unwind-tables', '-fno-asynchronous-unwind-tables', '-w']
if free: base_flags += ['-ffreestanding', '-fno-builtin', '-fshort-wchar']  # CE wide strings; musl targets use u"" literals instead
base_flags += [f'-I{d}' for d in a.I] + [f'-D{d}' for d in a.D] + shlex.split(a.cflags)
sig = hashlib.sha1(' '.join(cpu + base_flags + ['static-model']).encode()).hexdigest()[:8]
sig_c = hashlib.sha1(' '.join(cpu_c + base_flags + ['static-model']).encode()).hexdigest()[:8]
def compile_one(s):
    o = build / f'{s.stem}_{hashlib.sha1(str(s).encode()).hexdigest()[:8]}_{sig_c if s.suffix == ".c" else sig}.o'
    if not o.exists() or o.stat().st_mtime < s.stat().st_mtime:
        # zig's linux targets compile as PIC even with -fno-pic, loading extern addresses via GOT_PREL (96); the CE image has no GOT
        static = ['-Xclang', '-mrelocation-model', '-Xclang', 'static'] if s.suffix == '.c' and not free else []
        # The C library shim must not have its own calls rewritten into other libcalls
        # (pow(2,x) -> exp2(x), (float)trunc((double)x) -> truncf(x)): inside exp2/truncf that recurses forever.
        if s.stem.startswith('ce_libc_shim'): static += ['-fno-builtin']
        if s.suffix == '.S':  # zig's cache ignores a .S file's #includes; key it on their contents
            h = hashlib.sha1()
            for inc in re.findall(r'#include\s+"([^"]+)"', s.read_text(errors='replace')):
                for d in [s.parent] + [Path(x) for x in a.I]:
                    if (d / inc).exists(): h.update((d / inc).read_bytes()); break
            static = [f'-DAZERA_ASM_DEPS_{h.hexdigest()[:12]}']
        run([str(ZIG), 'cc'] + (cpu_c if s.suffix == '.c' else cpu) + base_flags + static + ['-c', str(s), '-o', str(o)])
    return o.name
with ThreadPoolExecutor(a.jobs) as pool: objs = list(pool.map(compile_one, srcs))
run([str(ZIG), 'cc'] + cpu + ['-c', 'imports.s', '-o', 'imports.o'])
link = [str(ZIG), 'build-exe'] + objs + ['imports.o', '-target', 'arm-freestanding-eabi', f'-mcpu={zcpu.replace("cortex_a8", "cortex_a8-neon") if a.vfp_c else zcpu}', '-T', 'layout.ld', '--emit-relocs', '-femit-bin=prog.elf', '-fentry=__ce_entry', '-OReleaseFast']
res = run(link, check=not a.list_unresolved)
if a.list_unresolved:
    und = sorted(set(re.findall(r'undefined symbol: (\S+)', res.stdout + res.stderr)))
    print('UNRESOLVED', len(und)); print('\n'.join(und)); raise SystemExit(0 if not res.returncode else 3)
with (build / 'prog.elf').open('rb') as f:
    elf = ELFFile(f); syms = elf.get_section_by_name('.symtab')
    unresolved = sorted({s.name for s in syms.iter_symbols() if s['st_shndx'] == 'SHN_UNDEF' and s.name})
    if unresolved: raise SystemExit('unresolved symbols: ' + ', '.join(unresolved))
    sections = []
    for name, flags in [('.text', 0x60000020), ('.data', 0xc0000040), ('.idata', 0xc0000040)]:
        sec = elf.get_section_by_name(name)
        if sec is None: raise SystemExit(f'no {name} section: the program needs at least one initialized global variable')
        data = sec.data(); vs = sec['sh_size']
        if name == '.data':
            bss = elf.get_section_by_name('.bss')
            vs = max(vs, bss['sh_addr'] + bss['sh_size'] - sec['sh_addr']) if bss else vs
        sections.append(dict(name=name, rva=sec['sh_addr'] - BASE, data=data, vs=vs, flags=flags))
    # Same relocation policy as usb-sky-menu/source-local/base/build-exe.py.
    relocs = []; types = {}
    for sec in elf.iter_sections():
        if sec['sh_type'] != 'SHT_REL': continue
        target = elf.get_section(sec['sh_info'])
        if not target['sh_flags'] & 2: continue
        if target.name == '.idata': continue
        assert target.name in ('.text', '.data'), target.name
        for r in sec.iter_relocations():
            t = r['r_info_type']; types[t] = types.get(t, 0) + 1
            if t == 2:
                assert target['sh_addr'] <= r['r_offset'] < target['sh_addr'] + target['sh_size']
                relocs.append(r['r_offset'] - BASE)
            elif t not in (0, 3, 28, 29, 42): raise SystemExit(f'Unsupported relocation {t} at {r["r_offset"]:#x} (build with -mno-movt)')
    entry = elf.header['e_entry'] - BASE
relocdata = b''
for page in sorted({x & ~4095 for x in relocs}):
    values = [0x3000 | (x & 4095) for x in sorted(set(relocs)) if x & ~4095 == page]
    if len(values) & 1: values.append(0)
    relocdata += struct.pack('<II', page, 8 + len(values) * 2) + struct.pack('<' + 'H' * len(values), *values)
last = sections[-1]; rrva = align(last['rva'] + last['vs'], 4096)
sections.append(dict(name='.reloc', rva=rrva, data=relocdata, vs=len(relocdata), flags=0x42000040))
headersize = align(0x80 + 24 + 224 + len(sections) * 40, 512); rawpos = headersize
for sec in sections:
    sec['raw'] = rawpos; sec['rawsize'] = align(len(sec['data']), 512); rawpos += sec['rawsize']
header = bytearray(headersize); header[:2] = b'MZ'; struct.pack_into('<I', header, 0x3c, 0x80); header[0x80:0x84] = b'PE\0\0'
struct.pack_into('<HHIIIHH', header, 0x84, 0x1c2, len(sections), 0, 0, 0, 224, 0x102)
o = 0x98; struct.pack_into('<HBBIIIIII', header, o, 0x10b, 1, 0, sections[0]['rawsize'], sum(s['rawsize'] for s in sections[1:]), 0, entry, sections[0]['rva'], sections[1]['rva'])
struct.pack_into('<III', header, o + 28, BASE, 4096, 512)
struct.pack_into('<HHHHHH', header, o + 40, 4, 0, 1, 0, 4, 2)
struct.pack_into('<IIII', header, o + 52, 0, align(rrva + len(relocdata), 4096), headersize, 0)
struct.pack_into('<HH', header, o + 68, 9, 0)
struct.pack_into('<IIIIII', header, o + 72, 0x100000, 0x10000, 0x100000, 0x1000, 0, 16)
idata = sections[2]; struct.pack_into('<II', header, o + 96 + 8, idata['rva'], 40)
struct.pack_into('<II', header, o + 96 + 5 * 8, rrva, len(relocdata))
for i, sec in enumerate(sections):
    pos = o + 224 + i * 40; header[pos:pos + 8] = sec['name'].encode().ljust(8, b'\0')
    struct.pack_into('<IIIIIIHHI', header, pos + 8, sec['vs'], sec['rva'], sec['rawsize'], sec['raw'], 0, 0, 0, 0, sec['flags'])
image = bytes(header) + b''.join(s['data'].ljust(s['rawsize'], b'\0') for s in sections)
out.write_bytes(image)
pe = pefile.PE(data=image)
assert pe.FILE_HEADER.Machine == 0x1c2 and pe.OPTIONAL_HEADER.Subsystem == 9
actual = [x.name.decode() for d in pe.DIRECTORY_ENTRY_IMPORT for x in d.imports] if names else []
assert actual == names, (actual, names)
parsed = [e.rva for b in pe.DIRECTORY_ENTRY_BASERELOC for e in b.entries if e.type == 3] if relocs else []
assert sorted(parsed) == sorted(set(relocs))
assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')], pe.get_warnings()
print(f'built {out} ({len(image)} bytes, {len(names)} imports, {len(set(relocs))} relocations, cpu={a.cpu}{" +neon" if a.neon else ""}, reloc types {types})')
