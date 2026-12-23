"""Render an AZMAP file to an 800x480 PNG the way the car will read it (index binary
search, zlib tiles, varint deltas), to check the format and preview the style.

  python render_azmap.py GA.azmap out.png --lat 33.7490 --lon -84.3880 --level 2 --span 0.03
"""
import argparse, struct, zlib, bisect
from PIL import Image, ImageDraw

class AzMap:
    def __init__(s, path):
        s.f = open(path, 'rb'); h = s.f.read(36)
        assert h[:4] == b'AZMP', 'not an AZMAP file'
        s.version, s.nlevels = struct.unpack_from('<HH', h, 4)
        s.minlat, s.minlon, s.maxlat, s.maxlon = struct.unpack_from('<iiii', h, 8)
        s.names_off, s.names_len, s.names_count = struct.unpack_from('<III', h, 24)
        s.levels = []
        lv = s.f.read(12 * s.nlevels)
        for L in range(s.nlevels):
            size, io, ic = struct.unpack_from('<III', lv, 12 * L)
            s.f.seek(io); raw = s.f.read(12 * ic)
            idx = [struct.unpack_from('<III', raw, 12 * i) for i in range(ic)]
            s.levels.append((size, [k for k, _, _ in idx], idx))
        s.f.seek(s.names_off); s.names = zlib.decompress(s.f.read(s.names_len)).decode('utf-8').split('\0')
    def tile(s, L, ty, tx):
        size, keys, idx = s.levels[L]; key = (ty << 16) | tx; i = bisect.bisect_left(keys, key)
        if i == len(keys) or keys[i] != key: return None
        _, off, n = idx[i]; s.f.seek(off); return zlib.decompress(s.f.read(n))
def varint(b, p):
    v = sh = 0
    while True:
        c = b[p]; p += 1; v |= (c & 0x7F) << sh; sh += 7
        if c < 0x80: return v, p
def unzz(v): return (v >> 1) ^ -(v & 1)
def pts(b, p):
    n, p = varint(b, p); x = y = 0; out = []
    for _ in range(n):
        dx, p = varint(b, p); dy, p = varint(b, p); x += unzz(dx); y += unzz(dy); out.append((x, y))
    return out, p
def parse(b):
    p = 0; (nl,) = struct.unpack_from('<H', b, p); p += 2; lines = []
    for _ in range(nl):
        c = b[p]; nid = b[p + 1] | b[p + 2] << 8 | b[p + 3] << 16; p += 4; q, p = pts(b, p); lines.append((c, nid, q))
    (na,) = struct.unpack_from('<H', b, p); p += 2; areas = []
    for _ in range(na):
        k = b[p]; p += 1; q, p = pts(b, p); areas.append((k, q))
    assert p == len(b), 'tile has trailing bytes'
    return lines, areas
STYLE = {  # class -> (fill, outline, width at level 2)   G Market palette
    0: ((255, 186, 110), (196, 120, 40), 9), 1: ((255, 206, 150), (196, 120, 40), 5), 2: ((255, 214, 140), (196, 140, 60), 8), 3: ((255, 224, 170), (196, 140, 60), 5),
    4: ((255, 238, 160), (190, 160, 80), 7), 5: ((255, 248, 200), (180, 170, 120), 6), 6: ((255, 255, 255), (170, 180, 195), 5),
    7: ((255, 255, 255), (190, 198, 210), 4), 8: ((250, 250, 250), (210, 214, 222), 2)}
AREA = {1: (170, 210, 240), 2: (200, 235, 200), 3: (214, 232, 206)}
def render(m, out, lat, lon, level, span):
    W, H = 800, 480; img = Image.new('RGB', (W, H), (244, 241, 232)); d = ImageDraw.Draw(img)
    size = m.levels[level][0]; ulat, ulon = int(lat * 1e6), int(lon * 1e6)
    half_lon = int(span * 1e6 / 2); half_lat = half_lon * H // W
    def proj(ty, tx, x, y):
        lo = m.minlon + tx * size + x * size / 4096; la = m.minlat + ty * size + y * size / 4096
        return ((lo - (ulon - half_lon)) * W / (2 * half_lon), H - (la - (ulat - half_lat)) * H / (2 * half_lat))
    t0y, t1y = (ulat - half_lat - m.minlat) // size, (ulat + half_lat - m.minlat) // size
    t0x, t1x = (ulon - half_lon - m.minlon) // size, (ulon + half_lon - m.minlon) // size
    tiles = []
    for ty in range(t0y - 1, t1y + 2):
        for tx in range(t0x - 1, t1x + 2):
            b = m.tile(level, ty, tx)
            if b is not None: tiles.append((ty, tx, parse(b)))
    scale = {0: 0.45, 1: 0.7, 2: 1.0}[level]
    for ty, tx, (lines, areas) in tiles:
        for k, q in areas: d.polygon([proj(ty, tx, x, y) for x, y in q], fill=AREA.get(k, (220, 220, 220)))
    for pass_ in (0, 1):  # outlines, then fills; minor roads first
        for c in sorted(STYLE, reverse=True):
            fill, edge, w = STYLE[c]; w = max(1, int(w * scale))
            for ty, tx, (lines, areas) in tiles:
                for cc, nid, q in lines:
                    if cc != c: continue
                    d.line([proj(ty, tx, x, y) for x, y in q], fill=edge if pass_ == 0 else fill, width=w + 2 if pass_ == 0 else w, joint='curve')
    d.polygon([(W / 2, H / 2 - 14), (W / 2 - 9, H / 2 + 10), (W / 2, H / 2 + 5), (W / 2 + 9, H / 2 + 10)], fill=(41, 98, 255), outline=(255, 255, 255))
    d.text((8, H - 16), '(c) OpenStreetMap contributors', fill=(90, 90, 90))
    img.save(out); return len(tiles)
if __name__ == '__main__':
    ap = argparse.ArgumentParser(); ap.add_argument('azmap'); ap.add_argument('png')
    ap.add_argument('--lat', type=float, default=33.7490); ap.add_argument('--lon', type=float, default=-84.3880)
    ap.add_argument('--level', type=int, default=2); ap.add_argument('--span', type=float, default=0.03)
    a = ap.parse_args(); m = AzMap(a.azmap)
    n = render(m, a.png, a.lat, a.lon, a.level, a.span)
    print('rendered %d tiles to %s (%d names in file)' % (n, a.png, len(m.names)))
