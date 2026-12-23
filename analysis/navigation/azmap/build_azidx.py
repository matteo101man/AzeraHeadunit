"""Build compact, zero-RAM-bloat indexed offline place search file (AZPI v1)
from places.azpoi for WinCE ARM7TDMI + USB 1.1 instant as-you-type search.

Format (AZPI v1, little-endian):
  Header (32 bytes at offset 0):
    0..3   : 'AZPI'
    4..5   : u16 ver = 1
    6..7   : u16 grid_w = 20
    8..9   : u16 grid_h = 20
    10..11 : u16 pad = 0
    12..15 : i32 min_lat = 30350000
    16..19 : i32 min_lon = -85850000
    20..23 : i32 cell_deg = 250000  (0.25 deg)
    24..27 : u32 b3_count
    28..31 : u32 poi_count
  Section 1 (offset 32, 400 * 8 = 3200 bytes):
    Spatial grid directory [cy * 20 + cx]: u32 off, u32 len
  Section 2 (offset 3232, 37 * 37 * 12 = 16428 bytes):
    2-char prefix directory [c0 * 37 + c1]: u32 off, u32 len, u16 b3_start, u16 b3_num
    Char alphabet (37): 0=' '(end), 1..10='0'..'9', 11..36='a'..'z'
  Section 3 (offset 19660, b3_count * 12 bytes):
    3-char prefix directory (sorted by key3 = c0*37*37 + c1*37 + c2):
      u32 key3, u32 off, u32 len
  Section 4 (spatial grid packed records, placed first for fast FAT32 seeks):
    Packed records: i32 lat, i32 lon, u8 nlen, char name[nlen]  (ASCII)
  Section 5 (sorted 3-char prefix postings; each 2-char slice is contiguous):
    Same packed record format: i32 lat, i32 lon, u8 nlen, char name[nlen]
"""
from collections import defaultdict
from pathlib import Path
import hashlib, math, re, struct, sys

GRID_W = 20
GRID_H = 20
MIN_LAT = 30350000
MIN_LON = -85850000
CELL_DEG = 250000

def ch_code(c: str) -> int:
    if '0' <= c <= '9':
        return 1 + (ord(c) - ord('0'))
    if 'a' <= c <= 'z':
        return 11 + (ord(c) - ord('a'))
    return 0

def norm_name(s: str) -> str:
    return re.sub(r'[^a-z0-9]+', '', s.lower())

def extract_tokens(name: str):
    """Extract lowercase alphanumeric search tokens, also joining apostrophe/hyphen words
    so 'McDonald's' -> 'mcdonalds' and 'Chick-fil-A' -> 'chick', 'fil', 'a', 'chickfila'."""
    no_apos = name.lower().replace("'", "").replace("\u2019", "")
    words = re.findall(r'[a-z0-9]+', no_apos)
    toks = set(words)
    # Also add hyphen-joined forms like 'chick-fil-a' -> 'chickfila'
    for seg in re.findall(r'[a-z0-9]+(?:-[a-z0-9]+)+', no_apos):
        toks.add(seg.replace('-', ''))
    return toks

def build(src_azpoi: Path, dst_azidx: Path):
    data = src_azpoi.read_bytes()
    magic, ver, count, slen = struct.unpack_from('<4sIII', data, 0)
    assert magic == b'AZPO' and ver == 1, f'Unexpected AZPO header: {magic} v{ver}'
    recs = data[16:16 + count * 12]
    strs = data[16 + count * 12:]

    # Parse and deduplicate identical normalized names within ~150 m
    seen_near = defaultdict(list)
    pois = []
    dups = 0
    for i in range(count):
        lat, lon, off = struct.unpack_from('<iiI', recs, i * 12)
        end = off
        while end + 1 < slen and (strs[end] or strs[end + 1]):
            end += 2
        raw = strs[off:end].decode('utf-16le', errors='ignore').strip()
        # Normalize curly apostrophes & dashes to clean ASCII
        raw = raw.replace('\u2019', "'").replace('\u2018', "'").replace('\u2013', '-').replace('\u2014', '-')
        ascii_name = raw.encode('ascii', 'ignore').decode('ascii').strip()
        ascii_name = re.sub(r'\s+', ' ', ascii_name)
        if not ascii_name:
            continue
        if len(ascii_name) > 63:
            ascii_name = ascii_name[:63].rstrip()
        nk = norm_name(ascii_name)
        if not nk:
            continue
        dup = False
        for plat, plon in seen_near[nk]:
            if abs(lat - plat) < 1400 and abs(lon - plon) < 1600:
                dup = True
                break
        if dup:
            dups += 1
            continue
        seen_near[nk].append((lat, lon))
        pois.append((lat, lon, ascii_name))

    print(f'Parsed {len(pois):,} unique POIs (deduplicated {dups:,} nearby duplicates)')

    # 1. Build spatial grid cells
    grid = [[] for _ in range(GRID_W * GRID_H)]
    for lat, lon, name in pois:
        cy = (lat - MIN_LAT) // CELL_DEG
        cx = (lon - MIN_LON) // CELL_DEG
        cy = max(0, min(GRID_H - 1, cy))
        cx = max(0, min(GRID_W - 1, cx))
        grid[cy * GRID_W + cx].append((lat, lon, name))

    # 2. Build 3-char prefix postings grouped cleanly under 2-char prefix
    # Each POI appears at most ONCE per 2-char prefix (under its best 3-char key)
    # Wait: if a POI has TWO words sharing a 2-char prefix with DIFFERENT 3rd chars
    # (e.g. "Chicago Church"), put it under BOTH 3-char buckets! Deduplication in C handles 2-char scans.
    b3_map = defaultdict(list)
    for lat, lon, name in pois:
        toks = extract_tokens(name)
        keys3 = set()
        for t in toks:
            if len(t) >= 3:
                keys3.add((ch_code(t[0]), ch_code(t[1]), ch_code(t[2])))
            elif len(t) == 2:
                keys3.add((ch_code(t[0]), ch_code(t[1]), 0))
        for k3 in keys3:
            b3_map[k3].append((lat, lon, name))

    def pack_records(items):
        out = bytearray()
        for lat, lon, name in items:
            nb = name.encode('ascii')
            out += struct.pack('<iiB', lat, lon, len(nb))
            out += nb
        return bytes(out)

    # Sort all 3-char keys lexicographically so every 2-char prefix is 100% contiguous!
    sorted_k3 = sorted(b3_map.keys())
    b3_count = len(sorted_k3)

    hdr_size = 32
    sec1_off = hdr_size
    sec1_size = GRID_W * GRID_H * 8
    sec2_off = sec1_off + sec1_size
    sec2_size = 37 * 37 * 12
    sec3_off = sec2_off + sec2_size
    sec3_size = b3_count * 12
    sec4_off = sec3_off + sec3_size

    # Pack Section 4 (Spatial Grid)
    sec4_chunks = []
    sec1_entries = []
    cur = sec4_off
    for cell_items in grid:
        blob = pack_records(cell_items)
        sec1_entries.append((cur, len(blob)))
        sec4_chunks.append(blob)
        cur += len(blob)
    sec5_off = cur

    # Pack Section 5 (Sorted Prefix Postings) + Section 3 + Section 2
    sec5_chunks = []
    sec3_entries = []
    # Track 2-char ranges
    b2_info = [[0, 0, 0, 0] for _ in range(37 * 37)]  # off, len, b3_start, b3_num
    for idx, k3 in enumerate(sorted_k3):
        c0, c1, c2 = k3
        k2 = c0 * 37 + c1
        key3_int = k2 * 37 + c2
        blob = pack_records(b3_map[k3])
        if b2_info[k2][3] == 0:
            b2_info[k2][0] = cur
            b2_info[k2][2] = idx
        b2_info[k2][1] += len(blob)
        b2_info[k2][3] += 1
        sec3_entries.append((key3_int, cur, len(blob)))
        sec5_chunks.append(blob)
        cur += len(blob)

    # Write final AZPI v1 file
    dst_azidx.parent.mkdir(parents=True, exist_ok=True)
    with dst_azidx.open('wb') as f:
        f.write(struct.pack('<4sHHHHiiiII',
                            b'AZPI', 1, GRID_W, GRID_H, 0,
                            MIN_LAT, MIN_LON, CELL_DEG, b3_count, len(pois)))
        for off, ln in sec1_entries:
            f.write(struct.pack('<II', off, ln))
        for off, ln, st, num in b2_info:
            f.write(struct.pack('<IIHH', off, ln, st, num))
        for key3_int, off, ln in sec3_entries:
            f.write(struct.pack('<III', key3_int, off, ln))
        for blob in sec4_chunks:
            f.write(blob)
        for blob in sec5_chunks:
            f.write(blob)

    total = dst_azidx.stat().st_size
    sha = hashlib.sha256(dst_azidx.read_bytes()).hexdigest()
    print(f'Wrote {dst_azidx}: {total:,} B ({total/1048576:.2f} MiB)  sha256={sha}')
    print(f'  Spatial grid: offset={sec4_off:,}, bytes={sec5_off - sec4_off:,} ({(sec5_off-sec4_off)/1048576:.2f} MiB)')
    print(f'  Postings    : offset={sec5_off:,}, bytes={total - sec5_off:,} ({(total-sec5_off)/1048576:.2f} MiB), b3_count={b3_count:,}')

if __name__ == '__main__':
    src = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(r'D:\AzeraMapBuild\out\surfaces\places.azpoi')
    dst = Path(sys.argv[2]) if len(sys.argv) > 2 else Path(r'D:\AzeraMapBuild\out\surfaces\places.azidx')
    build(src, dst)
