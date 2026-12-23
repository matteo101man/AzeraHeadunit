"""Add mapped surface parking polygons to an existing AZMAP without changing
roads, buildings, names or routing. Writes a separate file; original is preserved.
Area kind 9 is surface parking. Stall paint is illustrative, not surveyed.
"""
from pathlib import Path
from collections import defaultdict
import importlib.util,json,struct,zlib,osmium
HERE=Path(__file__).resolve().parent
spec=importlib.util.spec_from_file_location('azmap_builder',HERE/'build_azmap.py');b=importlib.util.module_from_spec(spec);spec.loader.exec_module(b)
SRC=Path('D:/AzeraMapBuild/out/GA.azmap');OUT=SRC.parent/'surfaces/GA.azmap';OUT.parent.mkdir(exist_ok=True)
CACHE=OUT.parent/'parking-rings.json'
class Parking(osmium.SimpleHandler):
    def __init__(self):super().__init__();self.rings=[]
    def area(self,a):
        if a.tags.get('amenity')!='parking' or a.tags.get('parking') in ('underground','multi-storey') or a.tags.get('building'):return
        for ring in a.outer_rings():
            pts=[(round(n.location.lat*1e6),round(n.location.lon*1e6)) for n in ring]
            if len(pts)>=4:self.rings.append(pts)
def var(data,p):
    value=shift=0
    while True:
        c=data[p];p+=1;value|=(c&127)<<shift
        if c<128:return value,p
        shift+=7
def area_count_offset(raw):
    n=struct.unpack_from('<H',raw)[0];p=2
    for _ in range(n):
        p+=4;m,p=var(raw,p)
        for _ in range(m*2):_,p=var(raw,p)
    return p
if CACHE.exists():rings=json.loads(CACHE.read_text())
else:
    h=Parking();h.apply_file('D:/AzeraMapBuild/osm/georgia-261121.osm.pbf',locations=True,idx='flex_mem');rings=h.rings;CACHE.write_text(json.dumps(rings));print('Extracted %d mapped parking rings'%len(rings),flush=True)
data=SRC.read_bytes();version,nlevels=struct.unpack_from('<HH',data,4);minlat,minlon,maxlat,maxlon=struct.unpack_from('<iiii',data,8);namesoff,nameslen,namescount=struct.unpack_from('<III',data,24)
levels=[];added=0;unchanged_lines=0
for level in range(nlevels):
    size,io,ic=struct.unpack_from('<III',data,36+level*12);tiles={}
    for i in range(ic):
        key,off,n=struct.unpack_from('<III',data,io+i*12);tiles[key]=data[off:off+n]
    extras=defaultdict(list)
    if level==2:
        for ring in rings:
            las=[p[0] for p in ring];los=[p[1] for p in ring]
            if max(las)<minlat or min(las)>maxlat or max(los)<minlon or min(los)>maxlon:continue
            sp=b.simplify_ring(ring,2)
            for ty in range(max(0,(min(las)-minlat)//size),(min(max(las),maxlat)-minlat)//size+1):
                for tx in range(max(0,(min(los)-minlon)//size),(min(max(los),maxlon)-minlon)//size+1):
                    part=b.clip_poly(sp,minlat+ty*size,minlon+tx*size,minlat+(ty+1)*size,minlon+(tx+1)*size)
                    if len(part)<3:continue
                    encoded=bytearray([9])
                    if b.enc_pts(part,ty,tx,size,minlat,minlon,encoded):extras[(ty<<16)|tx].append(encoded)
    for key,areas in extras.items():
        old=zlib.decompress(tiles[key]) if key in tiles else b'\0\0\0\0';p=area_count_offset(old);count=struct.unpack_from('<H',old,p)[0]
        assert count+len(areas)<65536
        raw=old[:p]+struct.pack('<H',count+len(areas))+old[p+2:]+b''.join(areas)
        assert raw[:p]==old[:p];unchanged_lines+=1;tiles[key]=zlib.compress(raw,9);added+=len(areas)
    levels.append((size,tiles))
headerlen=36+12*nlevels;body=bytearray();indexes=[]
for size,tiles in levels:
    rows=[]
    for key,blob in sorted(tiles.items()):rows.append((key,headerlen+len(body),len(blob)));body+=blob
    indexes.append(rows)
indexbytes=bytearray();offsets=[]
for rows in indexes:
    offsets.append((headerlen+len(body)+len(indexbytes),len(rows)))
    for row in rows:indexbytes+=struct.pack('<III',*row)
header=b'AZMP'+struct.pack('<HHiiiiIII',version,nlevels,minlat,minlon,maxlat,maxlon,headerlen+len(body)+len(indexbytes),nameslen,namescount)
for (size,_),(off,count) in zip(levels,offsets):header+=struct.pack('<III',size,off,count)
OUT.write_bytes(header+body+indexbytes+data[namesoff:namesoff+nameslen])
assert len(header)==headerlen
report={'passed':True,'originalPreserved':str(SRC),'output':str(OUT),'parkingRings':len(rings),'addedAreaParts':added,'modifiedTilesWithOriginalLineBytesVerified':unchanged_lines,'areaKind':9}
(OUT.parent/'surface-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
