"""OSM .pbf -> AZMAP v1 (G Market's compact offline map, drawing layer).

  D:/AzeraMapBuild/.venv/Scripts/python build_azmap.py <in.osm.pbf> <out.azmap> [--name Georgia]

File layout (all little endian):
  header   'AZMP' u16 version=2 (v2: line classes 9 rail, 10 river, 11 stream; area kinds 4-8 land use and buildings) u16 levels=3, i32 minlat minlon maxlat maxlon (microdegrees),
           u32 names_off names_len names_count, then per level:
           u32 tile size (microdegrees), u32 index_off, u32 index_count
  index    per level: sorted (u32 key = ty<<16|tx, u32 offset, u32 zsize) - binary search on the car
  tiles    zlib( u16 n_lines, lines..., u16 n_areas, areas... )
           line: u8 class, u24 name id (0xFFFFFF none), varint npts, then points as zigzag-varint
                 deltas in tile units (tile spans 0..4095 in x and y), first point relative to (0,0)
           area: u8 kind (1 water, 2 park, 3 wood), varint npts, deltas as above (closed ring)
  names    zlib( names joined by \\0 ), id = index in that list
Tile grid: level L tiles are TILE_UDEG[L] microdegrees square (lat and lon), origin at
(minlat, minlon) of the header; tx = (lon-minlon)//size, ty = (lat-minlat)//size.
"""
import argparse, math, struct, sys, zlib, time
from collections import defaultdict
import osmium

ROAD = {  # OSM highway -> (class 0..9, lowest level that shows it)
    'motorway': (0, 0), 'motorway_link': (1, 1), 'trunk': (2, 0), 'trunk_link': (3, 1),
    'primary': (4, 1), 'primary_link': (4, 2), 'secondary': (5, 1), 'secondary_link': (5, 2),
    'tertiary': (6, 2), 'tertiary_link': (6, 2), 'unclassified': (7, 2), 'residential': (7, 2),
    'living_street': (7, 2), 'service': (8, 2), 'road': (7, 2),
}
# v2 line classes after the roads: 9 railway, 10 river/canal, 11 stream
LINE_EXTRA = {('railway', 'rail'): (9, 1), ('waterway', 'river'): (10, 1), ('waterway', 'canal'): (10, 1), ('waterway', 'stream'): (11, 2)}
# v2 area kinds: 1 water 2 park 3 wood 4 residential 5 commercial/retail 6 industrial 7 grass/farmland 8 building
def area_kind(t):
    if t.get('building') and t.get('building') != 'no': return 8
    if t.get('amenity') == 'parking' and t.get('parking') not in ('underground','multi-storey'): return 9
    n, lu, le = t.get('natural'), t.get('landuse'), t.get('leisure')
    if n == 'water' or t.get('waterway') == 'riverbank' or lu in ('reservoir', 'basin') or n == 'wetland' and t.get('wetland') in ('reservoir',): return 1
    if le in ('park', 'nature_reserve', 'golf_course', 'garden', 'pitch', 'playground'): return 2
    if lu == 'forest' or n == 'wood': return 3
    if lu == 'residential': return 4
    if lu in ('commercial', 'retail'): return 5
    if lu in ('industrial', 'railway'): return 6
    if lu in ('grass', 'meadow', 'farmland', 'recreation_ground', 'village_green', 'orchard') or n in ('grassland', 'heath', 'scrub'): return 7
    return 0
AREA_MIN_LEVEL = {1: 1, 2: 1, 3: 1, 4: 1, 5: 2, 6: 2, 7: 2, 8: 2, 9: 2}
TILE_UDEG = [1_000_000, 125_000, 20_000]       # ~111 km, ~14 km, ~2.2 km tiles
TOL_UDEG = [400, 60, 6]                          # simplification tolerance per level (~44 m, 7 m, 0.7 m)
GRID = 4096

def zz(v): return (v << 1) ^ (v >> 31)
def varint(v, out):
    while v >= 0x80: out.append((v & 0x7F) | 0x80); v >>= 7
    out.append(v)

def simplify(pts, tol):
    if len(pts) < 3 or tol <= 0: return pts
    keep = [False] * len(pts); keep[0] = keep[-1] = True; stack = [(0, len(pts) - 1)]
    while stack:
        a, b = stack.pop(); (ax, ay), (bx, by) = pts[a], pts[b]; dx, dy = bx - ax, by - ay; L = math.hypot(dx, dy) or 1.0
        best, bi = -1.0, -1
        for i in range(a + 1, b):
            d = abs(dy * (pts[i][0] - ax) - dx * (pts[i][1] - ay)) / L
            if d > best: best, bi = d, i
        if best > tol: keep[bi] = True; stack += [(a, bi), (bi, b)]
    return [p for p, k in zip(pts, keep) if k]

def simplify_ring(pts, tol):
    """Closed ring: first == last, so split at the point farthest from the start and
    simplify both halves (plain Douglas-Peucker collapses a closed ring to one point)."""
    if len(pts) < 4: return pts
    ring = pts[:-1] if pts[0] == pts[-1] else pts
    p0 = ring[0]; k = max(range(len(ring)), key=lambda i: (ring[i][0] - p0[0]) ** 2 + (ring[i][1] - p0[1]) ** 2)
    if k == 0: return pts
    a = simplify(ring[:k + 1], tol); b = simplify(ring[k:] + [p0], tol)
    return a + b[1:]

class H(osmium.SimpleHandler):
    def __init__(self):
        super().__init__(); self.roads = []; self.areas = []; self.names = {}; self.namelist = []; self.no_buildings = False
    def nid(self, n):
        if not n: return 0xFFFFFF
        i = self.names.get(n)
        if i is None: i = self.names[n] = len(self.namelist); self.namelist.append(n)
        return i
    def way(self, w):
        t = w.tags; hw = t.get('highway')
        cl = ROAD.get(hw) if hw else None
        if cl is None:
            for (k, v), c in LINE_EXTRA.items():
                if t.get(k) == v and not t.get('tunnel') == 'yes': cl = c; break
        if cl is None: return
        try: pts = [(int(round(n.location.lat * 1e6)), int(round(n.location.lon * 1e6))) for n in w.nodes]
        except osmium.InvalidLocationError: return
        if len(pts) < 2: return
        c, lvl = cl; name = t.get('name') or (t.get('ref') if c < 9 else '') or ''
        self.roads.append((c, lvl, self.nid(name), pts))
    def area(self, a):
        kind = area_kind(a.tags)
        if not kind or (kind == 8 and self.no_buildings): return
        try:
            for ring in a.outer_rings():
                pts = [(int(round(n.location.lat * 1e6)), int(round(n.location.lon * 1e6))) for n in ring]
                if len(pts) >= 4: self.areas.append((kind, pts))
        except osmium.InvalidLocationError: return

def tiles_for(pts, size, minlat, minlon):
    out = defaultdict(list)  # (ty,tx) -> list of point runs (lines clipped by bbox membership, not geometry)
    cur_key = None; run = []
    for i, (la, lo) in enumerate(pts):
        key = ((la - minlat) // size, (lo - minlon) // size)
        if key != cur_key:
            if run: out[cur_key].append(run + [pts[i]])   # carry the next point so segments cross tile edges
            run = [pts[i - 1]] if i else []; cur_key = key
        run.append((la, lo))
    if run: out[cur_key].append(run)
    return out

def clip_poly(pts, la0, lo0, la1, lo1):
    """Sutherland-Hodgman clip of a ring (lat, lon) to the box [la0,la1]x[lo0,lo1]."""
    def clip(ps, inside, cut):
        out = []
        for i in range(len(ps)):
            a, b = ps[i - 1], ps[i]; ia, ib = inside(a), inside(b)
            if ib:
                if not ia: out.append(cut(a, b))
                out.append(b)
            elif ia: out.append(cut(a, b))
        return out
    def at_lat(L):
        return lambda a, b: (L, a[1] + (b[1] - a[1]) * (L - a[0]) // ((b[0] - a[0]) or 1))
    def at_lon(L):
        return lambda a, b: (a[0] + (b[0] - a[0]) * (L - a[1]) // ((b[1] - a[1]) or 1), L)
    ps = pts
    for inside, cut in ((lambda p: p[0] >= la0, at_lat(la0)), (lambda p: p[0] <= la1, at_lat(la1)),
                        (lambda p: p[1] >= lo0, at_lon(lo0)), (lambda p: p[1] <= lo1, at_lon(lo1))):
        if not ps: break
        ps = clip(ps, inside, cut)
    return ps

def enc_pts(pts, ty, tx, size, minlat, minlon, out):
    ox, oy = minlon + tx * size, minlat + ty * size; px = py = 0
    q = []
    for la, lo in pts:
        x = int((lo - ox) * GRID // size); y = int((la - oy) * GRID // size)
        x = max(-GRID, min(2 * GRID, x)); y = max(-GRID, min(2 * GRID, y))
        if q and q[-1] == (x, y): continue
        q.append((x, y))
    if len(q) < 2: return False
    varint(len(q), out)
    for x, y in q: varint(zz(x - px), out); varint(zz(y - py), out); px, py = x, y
    return True

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('pbf'); ap.add_argument('out'); ap.add_argument('--name', default=''); ap.add_argument('--no-buildings', action='store_true')
    a = ap.parse_args(); t0 = time.time()
    h = H(); h.no_buildings = a.no_buildings; h.apply_file(a.pbf, locations=True, idx='flex_mem')
    print('roads %d areas %d names %d (%.0f s)' % (len(h.roads), len(h.areas), len(h.namelist), time.time() - t0), flush=True)
    allpts = [p for r in h.roads if r[0] <= 8 for p in (r[3][0], r[3][-1])]
    minlat = min(p[0] for p in allpts); minlon = min(p[1] for p in allpts); maxlat = max(p[0] for p in allpts); maxlon = max(p[1] for p in allpts)
    levels = []
    for L, size in enumerate(TILE_UDEG):
        tl = defaultdict(lambda: [bytearray(), 0, bytearray(), 0])
        maxty, maxtx = (maxlat - minlat) // size, (maxlon - minlon) // size
        for c, lvl, nid, pts in h.roads:
            if lvl > L: continue
            sp = simplify_ring(pts, TOL_UDEG[L]) if len(pts) >= 4 and pts[0] == pts[-1] else simplify(pts, TOL_UDEG[L])
            for (ty, tx), runs in tiles_for(sp, size, minlat, minlon).items():
                if ty < 0 or tx < 0 or ty > maxty or tx > maxtx: continue   # rail/river pieces outside the road area
                t = tl[(ty, tx)]
                for run in runs:
                    b = bytearray([c]) + struct.pack('<I', nid)[:3]
                    if enc_pts(run, ty, tx, size, minlat, minlon, b): t[0] += b; t[1] += 1
        if L >= 1:
            min_span = 0 if L == 2 else size // 40          # city level: skip areas smaller than ~1/40 tile
            for kind, pts in h.areas:
                if AREA_MIN_LEVEL[kind] > L: continue
                la = [p[0] for p in pts]; lo = [p[1] for p in pts]
                if max(la) - min(la) < min_span and max(lo) - min(lo) < min_span: continue
                sp = simplify_ring(pts, TOL_UDEG[L] * (1 if kind == 8 else 2))
                if len(sp) < 4: continue
                ty0, ty1 = max(0, (min(la) - minlat) // size), min(maxty, (max(la) - minlat) // size)
                tx0, tx1 = max(0, (min(lo) - minlon) // size), min(maxtx, (max(lo) - minlon) // size)
                if ty0 > ty1 or tx0 > tx1: continue
                if ty0 != (min(la) - minlat) // size or tx0 != (min(lo) - minlon) // size or ty1 != (max(la) - minlat) // size or tx1 != (max(lo) - minlon) // size: ty1 = ty1 + 0   # partly outside: clipped below
                for ty in range(ty0, ty1 + 1):
                    for tx in range(tx0, tx1 + 1):
                        part = sp
                        if ty0 != ty1 or tx0 != tx1 or min(la) < minlat or min(lo) < minlon or max(la) > maxlat or max(lo) > maxlon:   # spans tiles or the map edge: clip to this tile (small overlap hides seams)
                            pad = size // 200
                            part = clip_poly(sp, minlat + ty * size - pad, minlon + tx * size - pad, minlat + (ty + 1) * size + pad, minlon + (tx + 1) * size + pad)
                            if len(part) < 3: continue
                        b = bytearray([kind])
                        if enc_pts(part, ty, tx, size, minlat, minlon, b): t = tl[(ty, tx)]; t[2] += b; t[3] += 1
        blobs = []
        for (ty, tx) in sorted(tl, key=lambda k: (k[0] << 16) | k[1]):
            lines, nl, areas, na = tl[(ty, tx)]   # (areas were appended in input order; the car draws by kind)
            raw = struct.pack('<H', min(nl, 65535)) + bytes(lines) + struct.pack('<H', min(na, 65535)) + bytes(areas)
            blobs.append(((ty << 16) | tx, zlib.compress(raw, 9)))
        levels.append(blobs)
        print('level %d: %d tiles, %.1f MB' % (L, len(blobs), sum(len(b) for _, b in blobs) / 1e6), flush=True)
    names = zlib.compress('\0'.join(h.namelist).encode('utf-8'), 9)
    hdr_len = 4 + 4 + 16 + 12 + len(levels) * 12
    body = bytearray(); idx_parts = []
    for blobs in levels:
        offs = []
        for key, z in blobs: offs.append((key, hdr_len + len(body), len(z))); body += z
        idx_parts.append(offs)
    idx_bytes = bytearray(); idx_offs = []
    base = hdr_len + len(body)
    for offs in idx_parts:
        idx_offs.append((base + len(idx_bytes), len(offs)))
        for key, o, n in offs: idx_bytes += struct.pack('<III', key, o, n)
    names_off = base + len(idx_bytes)
    hdr = b'AZMP' + struct.pack('<HH', 2, len(levels)) + struct.pack('<iiii', minlat, minlon, maxlat, maxlon) + struct.pack('<III', names_off, len(names), len(h.namelist))
    for L, (io, ic) in enumerate(idx_offs): hdr += struct.pack('<III', TILE_UDEG[L], io, ic)
    assert len(hdr) == hdr_len, (len(hdr), hdr_len)
    with open(a.out, 'wb') as f: f.write(hdr); f.write(body); f.write(idx_bytes); f.write(names)
    total = hdr_len + len(body) + len(idx_bytes) + len(names)
    print('wrote %s: %.1f MB (tiles %.1f, index %.2f, names %.2f) in %.0f s' % (a.out, total / 1e6, len(body) / 1e6, len(idx_bytes) / 1e6, len(names) / 1e6, time.time() - t0))

if __name__ == '__main__': main()
