"""Verify the owner's prefix dump and parse CE ROM tables, without executing it."""
from pathlib import Path
import struct,re,json,hashlib,zlib
ROOT=Path(__file__).resolve().parents[1];SRC=ROOT/'Azera-firmware-backup/Run00000001';OUT=ROOT/'analysis/firmware';OUT.mkdir(exist_ok=True)
data=(SRC/'firmware-prefix.bin').read_bytes();cfg=(SRC/'config-sector.bin').read_bytes();report=(SRC/'report.txt').read_text(encoding='utf-16')
assert len(data)==0x3fffc00 and len(cfg)==512
blocks=re.findall(r'BLOCK sector=0x([0-9A-F]+) bytes=0x([0-9A-F]+) crc32=0x([0-9A-F]+)',report)
cursor=0
for sector,size,crc in blocks:
    off=int(sector,16)*512;n=int(size,16);assert off==cursor and zlib.crc32(data[off:off+n])==int(crc,16);cursor+=n
assert cursor==len(data) and len(blocks)==1024
m=re.search(r'SUMMARY complete=0x00000001 config_gate=0x00000001 bytes_saved=0x([0-9A-F]+) crc32=0x([0-9A-F]+) stopped=0x00000000',report);assert m and int(m[1],16)==len(data) and int(m[2],16)==zlib.crc32(data)
assert cfg==data[0x17fe00:0x180000] and sum(struct.unpack('<128I',cfg))&0xffffffff==0
start,span,entry=struct.unpack_from('<3I',cfg,0x4c);osdata=data[0x180000:0x180000+span];assert len(osdata)==span
word_sums=[]
for offset in range(0,span,10000000):
    chunk=osdata[offset:offset+10000000];assert len(chunk)%4==0
    word_sums.append(sum(struct.unpack('<'+'I'*(len(chunk)//4),chunk))&0xffffffff)
stored=list(struct.unpack_from('<3I',cfg,0x58));assert word_sums==stored,(word_sums,stored)
(OUT/'original-os.nb0').write_bytes(osdata)
(OUT/'original-config.bin').write_bytes(cfg)
assert osdata[0x40:0x44]==b'ECEC'
ptr,relative=struct.unpack_from('<2I',osdata,0x44);h=struct.unpack_from('<17I2H3I',osdata,relative)
base=h[2];assert ptr==base+relative and h[3]-base==span and h[17]==0x1c2
def address(a,n=1):
    off=a-base;assert off>=0 and off+n<=len(osdata),(hex(a),n);return off
def name(a):
    off=address(a);end=osdata.index(0,off);return osdata[off:end].decode('ascii')
modules=[];files=[]
for i in range(h[4]):
    fields=struct.unpack_from('<8I',osdata,relative+84+i*32)
    attr,ftlo,fthi,size,nptr,e32,o32,load=fields
    address(e32,108);address(o32)
    modules.append(dict(name=name(nptr),attributes=hex(attr),file_bytes=size,e32=hex(e32),o32=hex(o32),load_address=hex(load)))
for i in range(h[12]):
    attr,ftlo,fthi,size,compressed,nptr,load=struct.unpack_from('<7I',osdata,relative+84+h[4]*32+i*28)
    address(load,compressed);files.append(dict(name=name(nptr),attributes=hex(attr),real_bytes=size,stored_bytes=compressed,address=hex(load)))
logo_size=struct.unpack_from('<I',data,0x60002)[0];assert data[0x60000:0x60002]==b'BM' and logo_size<0x17fe00-0x60000
(OUT/'original-boot-logo.bmp').write_bytes(data[0x60000:0x60000+logo_size])
# Keep a verbatim region, without claiming all early boot slots are understood.
(OUT/'early-boot-region.bin').write_bytes(data[:0x60000])
manifest=dict(source_sha256=hashlib.sha256(data).hexdigest(),bytes=len(data),crc32=f'{zlib.crc32(data):08X}',verified_blocks=len(blocks),configuration_matches=True,configuration_checksum_valid=True,os_offset='0x180000',os_bytes=span,updater_image_start=hex(start),execution_address=hex(entry),rom_base=hex(base),rom_end=hex(h[3]),romhdr_offset=hex(relative),cpu=hex(h[17]),os_sha256=hashlib.sha256(osdata).hexdigest(),stored_os_word_sums=[hex(v) for v in stored],computed_os_word_sums=[hex(v) for v in word_sums],modules=modules,files=files,flash_ready=False)
(OUT/'verified-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
(OUT/'rom-module-list.txt').write_text('\n'.join(x['name'] for x in modules)+'\n')
print(json.dumps({k:v for k,v in manifest.items() if k not in ('modules','files')},indent=2));print('ROM modules:',len(modules),'ROM files:',len(files));print('Startup modules:',[m for m in modules if any(t in m['name'].lower() for t in ('autostart','avnsys','coredll','cmd.exe'))])
