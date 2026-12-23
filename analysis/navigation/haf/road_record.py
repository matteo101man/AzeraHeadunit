"""Experimental decoder for hafp road records (record byte2 == 1).

Proven from HMA2Navi code:
  - header byte7 * 2 = link section (FUN_001e85f8)
  - link section: u16 flags, u32 word offset to node table (FUN_001e8748)
  - link stride = bits 14..29 of the link's first u32, in words (FUN_001e8c70)
  - vertex words are masked with 0x3fff (FUN_001e8d70 / FUN_001e9264)
  - u32 at header+0x10 = word offset of the name pool (names: [len][0x02][bytes], even padded)
Inferred from bytes (not proven): class table, link id/name field positions, where vertices start.
"""
import struct, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

LIMIT = 11250  # parcel-local extent (x 0..11250, y 0..7500) seen in display records


def _looks_like_names(r, p):
    if p + 4 > len(r) or r[p + 1] != 2 or r[p] == 0:
        return False
    s = r[p + 2:p + 2 + r[p]].rstrip(b'\x00')
    return len(s) > 0 and all(32 <= c < 127 for c in s)


def name_pool_offset(r):
    # 5-section records: u32 at +0x10. 7-section records: u32 at +0x16. Probe header words (inferred).
    for o in (0x10, 0x16, 0x14, 0x18, 0x1a, 0x1c):
        if o + 4 <= r[0] * 2 + 4:
            p = (struct.unpack_from('<I', r, o)[0] & 0xffffff) * 2
            if _looks_like_names(r, p):
                return p
    return None


def names(r):
    off = name_pool_offset(r)
    if off is None:
        return None, {}
    out = {}
    p = off
    while p + 2 <= len(r):
        n = r[p]
        if n == 0:
            break
        s = r[p + 2:p + 2 + n].split(b'\x00')[0]
        out[(p - off) // 2] = s.decode('latin1')
        p += 2 + n + (n & 1)
    return off, out


def links(r):
    sec = r[7] * 2
    w = struct.unpack_from('<H', r, sec)[0]
    node = sec + 2 * struct.unpack_from('<I', r, sec + 2)[0] if not w & 0x8000 else None
    # class table start per FUN_001e8664: +2, +4 if !0x8000, +6 if !0x4000, +8 if 0x200
    t = sec + 2 + (0 if w & 0x8000 else 4) + (0 if w & 0x4000 else 6) + (8 if w & 0x200 else 0)
    nclass = ((w & 0x3f) * 2 - (t - sec)) // 6
    classes = []
    for k in range(nclass):
        o, c = struct.unpack_from('<iH', r, t + 6 * k)
        if o != -1:
            classes.append((k, sec + 2 + 2 * o, c))
    res = []
    for k, p, c in classes:
        for i in range(c):
            L = struct.unpack_from('<I', r, p)[0]
            size = ((L >> 14) & 0xffff) * 2
            res.append((k, p, r[p:p + size]))
            p += size
    return node, res


FF = b'\xff\xff\xff\xff'


def link_info(b):
    """Heuristic field split of one link (inferred; see notes)."""
    L = struct.unpack_from('<I', b, 0)[0]
    d = {'flags': L & 0x3fff}
    d['w4'], d['w6'], d['cls'] = struct.unpack_from('<HHH', b, 4)
    io = 10 + 2 * (d['cls'] & 1)
    d['id'] = struct.unpack_from('<I', b, io)[0]
    d['x'] = struct.unpack_from('<H', b, io + 4)[0]
    d['name'] = struct.unpack_from('<H', b, io + 6)[0]
    q = b.rfind(FF)
    while q > 0 and q % 2:
        q = b.rfind(FF, 0, q)
    p = q + 6
    if b[p:p + 2] == b'\x00\x00':
        p += 4
    w = struct.unpack_from('<%dH' % ((len(b) - p) // 2), b, p)
    pts = []
    for i in range(0, len(w) - 1, 2):
        x, y = w[i], w[i + 1]
        if x > LIMIT or y > LIMIT:
            break
        pts.append((x, y))
    d['pts'] = pts
    return d


if __name__ == '__main__':
    from hafp import read_record
    f = open(sys.argv[1], 'rb')
    r, _ = read_record(f, int(sys.argv[2], 0))
    off, nm = names(r)
    node, ls = links(r)
    print('names@%#x %d, nodes@%#x, links %d' % (off, len(nm), node, len(ls)))
    for k, p, b in ls:
        d = link_info(b)
        print(k, hex(d['id']), hex(d['cls']), nm.get(d['name'], '?%d' % d['name']), d['pts'])
