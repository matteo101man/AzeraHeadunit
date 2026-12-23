"""Decode named road polylines from one hafp road record and georeference them.
Parcel origin is supplied by the caller (the NA_LE.hafp index that maps record->parcel is missing);
units 1/100 arcsec, parcel 1/32 deg lon x 1/48 deg lat (inferred, see notes).
usage: dc_sample.py <hafp part> <record offset> <lon_cell i> <lat_cell j> [name ...]"""
import sys, os, json, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hafp import read_record
import road_record as rr

part, pos, i, j = sys.argv[1], int(sys.argv[2], 0), int(sys.argv[3]), int(sys.argv[4])
want = set(sys.argv[5:])
lon0, lat0 = i / 32.0, j / 48.0
r, _ = read_record(open(part, 'rb'), pos)
off, nm = rr.names(r)
node, ls = rr.links(r)
out = []
for k, p, b in ls:
    d = rr.link_info(b)
    n = nm.get(d['name'])
    if want and n not in want:
        continue
    pts = [(round(lat0 + y / 360000.0, 6), round(lon0 + x / 360000.0, 6)) for x, y in d['pts']]
    out.append({'link_id': hex(d['id']), 'class_slot': k, 'attr': hex(d['cls']), 'name': n,
                'local': d['pts'], 'latlon': pts})
print(json.dumps(out, indent=1))
