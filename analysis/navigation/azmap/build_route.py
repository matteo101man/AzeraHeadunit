"""OSM .pbf -> AZROUTE v1: G Market's offline routing graph, in the same 0.02-degree tiles
as the map's street level, so the car loads only the tiles a search touches.

  D:/AzeraMapBuild/.venv/Scripts/python build_route.py <in.osm.pbf> <out.azroute> --map <state.azmap>

Graph: nodes are road junctions and road ends (OSM nodes used by more than one drivable
way, or a way's first/last node). Edges run between consecutive junctions along a way;
both directions unless one-way. Each edge: travel time (0.1 s), length (m), road class,
name id (the map file's name table), and its shape (intermediate points) for drawing.

File (little endian):
  header  'AZRT' u16 version=1 u16 pad, i32 minlat minlon (same origin as the map), u32 tile size
          (microdegrees), u32 tile_count, u32 index_off, u32 name_count, u32 node_count, u32 edge_count
  index   per tile, sorted by key: u32 key (ty<<16|tx), u32 offset, u32 zsize
  tiles   zlib( u16 n_nodes, nodes: i32 lat, i32 lon (microdegrees), u16 first_edge, u8 n_edges;
                u16 n_edges_total, edges: u32 target (tile ordinal<<16 | local node), u16 time_ds,
                u16 length_m, u8 class, u24 name, u16 n_shape, shape points as zigzag-varint deltas
                (microdegrees) from the edge's start node )
Node id on the car: (tile ordinal << 16) | local index, tile ordinal = position in the index.
"""
import argparse, math, struct, sys, time, zlib
from collections import defaultdict
import osmium

# class: (OSM highway values, default mph)
CLASS = {'motorway': (0, 65), 'motorway_link': (1, 45), 'trunk': (2, 55), 'trunk_link': (3, 40), 'primary': (4, 45),
         'primary_link': (4, 35), 'secondary': (5, 40), 'secondary_link': (5, 30), 'tertiary': (6, 35), 'tertiary_link': (6, 25),
         'unclassified': (7, 30), 'residential': (7, 25), 'living_street': (7, 15), 'road': (7, 25), 'service': (8, 15)}
TILE = 20_000

def zz(v): return (v << 1) ^ (v >> 31)
def varint(v, out):
    while v >= 0x80: out.append((v & 0x7F) | 0x80); v >>= 7
    out.append(v)
def mph(tag):
    if not tag: return None
    s = tag.lower().replace('mph', '').strip()
    try: v = float(s.split(';')[0])
    except ValueError: return None
    return v if 'mph' in tag.lower() or v < 90 else v * 0.621
def dist_m(a, b):
    la1, lo1, la2, lo2 = a[0] / 1e6, a[1] / 1e6, b[0] / 1e6, b[1] / 1e6
    x = math.radians(lo2 - lo1) * math.cos(math.radians((la1 + la2) / 2)); y = math.radians(la2 - la1)
    return 6371000 * math.hypot(x, y)

class Count(osmium.SimpleHandler):
    def __init__(self): super().__init__(); self.uses = defaultdict(int)
    def way(self, w):
        if w.tags.get('highway') in CLASS and w.tags.get('access') not in ('private', 'no') and w.tags.get('area') != 'yes':
            ns = w.nodes
            for i, n in enumerate(ns): self.uses[n.ref] += 2 if i in (0, len(ns) - 1) else 1

class Ways(osmium.SimpleHandler):
    def __init__(self, uses, names):
        super().__init__(); self.uses = uses; self.names = names; self.edges = []; self.nodes = {}
    def way(self, w):
        t = w.tags; hw = t.get('highway')
        if hw not in CLASS or t.get('access') in ('private', 'no') or t.get('area') == 'yes': return
        cls, speed = CLASS[hw]; speed = mph(t.get('maxspeed')) or speed
        ow = t.get('oneway'); fwd, back = True, True
        if ow in ('yes', 'true', '1') or (hw in ('motorway', 'motorway_link') and ow != 'no') or t.get('junction') in ('roundabout', 'circular'): back = False
        if ow == '-1': fwd, back = False, True
        name = t.get('name') or t.get('ref') or ''; nid = self.names.get(name, 0xFFFFFF)
        try: pts = [(n.ref, int(round(n.location.lat * 1e6)), int(round(n.location.lon * 1e6))) for n in w.nodes]
        except osmium.InvalidLocationError: return
        start = 0
        for i in range(1, len(pts)):
            if i == len(pts) - 1 or self.uses.get(pts[i][0], 0) > 1:
                seg = pts[start:i + 1]; length = sum(dist_m(seg[k][1:], seg[k + 1][1:]) for k in range(len(seg) - 1))
                tm = length / (speed * 0.44704)
                a, b = seg[0], seg[-1]
                self.nodes[a[0]] = a[1:]; self.nodes[b[0]] = b[1:]
                shape = [p[1:] for p in seg[1:-1]]
                if fwd: self.edges.append((a[0], b[0], tm, length, cls, nid, shape))
                if back: self.edges.append((b[0], a[0], tm, length, cls, nid, shape[::-1]))
                start = i

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('pbf'); ap.add_argument('out'); ap.add_argument('--map', required=True)
    a = ap.parse_args(); t0 = time.time()
    with open(a.map, 'rb') as f:
        h = f.read(36); assert h[:4] == b'AZMP'; minlat, minlon = struct.unpack_from('<ii', h, 8)
        names_off, names_len, names_count = struct.unpack_from('<III', h, 24); f.seek(names_off)
        namelist = zlib.decompress(f.read(names_len)).decode('utf-8').split('\0')
    names = {n: i for i, n in enumerate(namelist)}
    c = Count(); c.apply_file(a.pbf); print('junction scan %d nodes (%.0f s)' % (len(c.uses), time.time() - t0), flush=True)
    w = Ways(c.uses, names); w.apply_file(a.pbf, locations=True, idx='flex_mem')
    print('graph: %d nodes, %d edges (%.0f s)' % (len(w.nodes), len(w.edges), time.time() - t0), flush=True)
    # tiles
    tile_of = {}
    by_tile = defaultdict(list)
    for osm_id, (la, lo) in w.nodes.items():
        key = (((la - minlat) // TILE) << 16) | ((lo - minlon) // TILE); by_tile[key].append(osm_id)
    keys = sorted(by_tile); ordinal = {k: i for i, k in enumerate(keys)}
    local = {}
    for k in keys:
        lst = sorted(by_tile[k], key=lambda n: w.nodes[n]); assert len(lst) < 65536, 'tile too dense'
        for i, n in enumerate(lst): local[n] = (ordinal[k] << 16) | i
    out_edges = defaultdict(list)
    for e in w.edges: out_edges[e[0]].append(e)
    blobs = []; big_t = big_l = 0
    for k in keys:
        lst = sorted(by_tile[k], key=lambda n: w.nodes[n]); nb = bytearray(); eb = bytearray(); ne = 0
        nb += struct.pack('<H', len(lst))
        for n in lst:
            la, lo = w.nodes[n]; es = out_edges.get(n, [])
            nb += struct.pack('<iiHB', la, lo, ne, min(len(es), 255))
            for (_, tgt, tm, length, cls, nid, shape) in es[:255]:
                ds = int(round(tm * 10)); m = int(round(length))
                big_t += ds > 65535; big_l += m > 65535
                eb += struct.pack('<IHHB', local[tgt], min(ds, 65535), min(m, 65535), cls) + struct.pack('<I', nid)[:3]
                sh = bytearray(); varint(len(shape), sh); pla, plo = la, lo
                for sla, slo in shape: varint(zz(sla - pla), sh); varint(zz(slo - plo), sh); pla, plo = sla, slo
                eb += sh; ne += 1
        raw = bytes(nb) + struct.pack('<H', min(ne, 65535)) + bytes(eb)
        assert ne < 65536, 'too many edges in a tile'
        blobs.append((k, zlib.compress(raw, 9)))
    hdr_len = 40; body = bytearray(); idx = bytearray()
    for k, z in blobs: idx += struct.pack('<III', k, hdr_len + len(body), len(z)); body += z
    hdr = b'AZRT' + struct.pack('<HH', 1, 0) + struct.pack('<iiII', minlat, minlon, TILE, len(blobs)) + struct.pack('<IIII', hdr_len + len(body), len(namelist), len(w.nodes), len(w.edges))
    assert len(hdr) == hdr_len
    with open(a.out, 'wb') as f: f.write(hdr); f.write(body); f.write(idx)
    print('wrote %s: %.1f MB, %d tiles, %d nodes, %d edges (capped: %d times, %d lengths) in %.0f s' % (a.out, (hdr_len + len(body) + len(idx)) / 1e6, len(blobs), len(w.nodes), len(w.edges), big_t, big_l, time.time() - t0))

if __name__ == '__main__': main()
