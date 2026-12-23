"""Conservative Census-name enrichment; preserve OSM geometry and routing costs.
Only previously unnamed lines matching one named Census road at three aligned
sample points within 10 metres are changed. No road geometry is invented.
"""
from pathlib import Path
from collections import defaultdict,Counter
import json,struct,zlib,math,hashlib
BASE=Path('D:/AzeraMapBuild/out');OUT=BASE/'fort-gordon';OUT.mkdir(exist_ok=True)
source=json.loads((BASE/'surfaces/fort-gordon-census-roads.json').read_text())
X=111320*math.cos(math.radians(33.42));Y=110540
bins=defaultdict(list)
def xy(lat,lon):return ((lon+82.14)*X,(lat-33.42)*Y)
for f in source['features']:
 name=f['properties'].get('NAME')
 if not name:continue
 lines=[f['geometry']['coordinates']] if f['geometry']['type']=='LineString' else f['geometry']['coordinates']
 for line in lines:
  pts=[xy(la,lo) for lo,la,*_ in line]
  for a,b in zip(pts,pts[1:]):
   dx=b[0]-a[0];dy=b[1]-a[1];l2=dx*dx+dy*dy
   if not l2:continue
   row=(a,b,dx,dy,l2,name)
   for ix in range(math.floor((min(a[0],b[0])-10)/40),math.floor((max(a[0],b[0])+10)/40)+1):
    for iy in range(math.floor((min(a[1],b[1])-10)/40),math.floor((max(a[1],b[1])+10)/40)+1):bins[ix,iy].append(row)
def match(pts):
 if len(pts)<2 or not(33.39<pts[0][0]<33.45 and -82.18<pts[0][1]<-82.10):return None
 q=[xy(*p) for p in pts];lengths=[math.dist(a,b) for a,b in zip(q,q[1:])];total=sum(lengths)
 if total<15:return None
 names=[]
 for fraction in (.2,.5,.8):
  d=total*fraction;j=0
  while j<len(lengths)-1 and d>lengths[j]:d-=lengths[j];j+=1
  a,b=q[j:j+2];l=lengths[j]
  if not l:return None
  x=a[0]+(b[0]-a[0])*d/l;y=a[1]+(b[1]-a[1])*d/l;ux=(b[0]-a[0])/l;uy=(b[1]-a[1])/l;best=100;found=None
  for a,b,dx,dy,l2,name in bins[math.floor(x/40),math.floor(y/40)]:
   if (ux*dx+uy*dy)**2<.94**2*l2:continue
   t=max(0,min(1,((x-a[0])*dx+(y-a[1])*dy)/l2));dd=(x-a[0]-t*dx)**2+(y-a[1]-t*dy)**2
   if dd<best:best=dd;found=name
  if not found:return None
  names.append(found)
 return names[0] if len(set(names))==1 else None
def var(b,p):
 v=s=0
 while True:
  c=b[p];p+=1;v|=(c&127)<<s
  if c<128:return v,p
  s+=7
def unzz(v):return (v>>1)^-(v&1)
m=(BASE/'surfaces/GA.azmap').read_bytes();version,nlev=struct.unpack_from('<HH',m,4);minlat,minlon,maxlat,maxlon=struct.unpack_from('<iiii',m,8);no,nl,nc=struct.unpack_from('<III',m,24);names=zlib.decompress(m[no:no+nl]).decode('utf-8').split('\0');assert len(names)==nc
ids={n:i for i,n in enumerate(names)}
def nameid(s):
 if s not in ids:ids[s]=len(names);names.append(s)
 return ids[s]
def unnamed(i):return i>=len(names) or not names[i].strip()
levels=[];mapchanges=Counter();routechanges=Counter();maxraw=0;checked=0
for lev in range(nlev):
 size,io,ic=struct.unpack_from('<III',m,36+12*lev);tiles={}
 for i in range(ic):
  key,off,n=struct.unpack_from('<III',m,io+12*i);blob=m[off:off+n];ty=key>>16;tx=key&65535;la0=minlat+ty*size;lo0=minlon+tx*size
  if la0<33450000 and la0+size>33390000 and lo0< -82100000 and lo0+size> -82180000:
   raw=bytearray(zlib.decompress(blob));before=bytes(raw);p=2;patch=[]
   for line in range(struct.unpack_from('<H',raw)[0]):
    cls=raw[p];nid=int.from_bytes(raw[p+1:p+4],'little');at=p+1;p+=4;n,p=var(raw,p);x=y=0;pts=[]
    for j in range(n):
     a,p=var(raw,p);b,p=var(raw,p);x+=unzz(a);y+=unzz(b);pts.append(((la0+y*size/4096)/1e6,(lo0+x*size/4096)/1e6))
    if cls<=8 and unnamed(nid):
     name=match(pts)
     if name:raw[at:at+3]=nameid(name).to_bytes(3,'little');patch.append(at);mapchanges[name]+=1
   masked=bytearray(raw)
   for at in patch:masked[at:at+3]=before[at:at+3]
   assert bytes(masked)==before;checked+=1;maxraw=max(maxraw,len(raw));blob=zlib.compress(raw,9) if patch else blob
  tiles[key]=blob
 levels.append((size,tiles))
r=(BASE/'GA.azroute').read_bytes();rlat,rlon,tile,nt,idx=struct.unpack_from('<iiIII',r,8);rows=[struct.unpack_from('<III',r,idx+i*12) for i in range(nt)];nodecache={}
def route_raw(ordinal):
 key,off,n=rows[ordinal];return zlib.decompress(r[off:off+n])
def nodes(ordinal):
 if ordinal not in nodecache:
  raw=route_raw(ordinal);nodecache[ordinal]=[struct.unpack_from('<ii',raw,2+i*11) for i in range(struct.unpack_from('<H',raw)[0])]
 return nodecache[ordinal]
rblobs=[]
for ordinal,(key,off,n) in enumerate(rows):
 ty=key>>16;tx=key&65535;la0=rlat+ty*tile;lo0=rlon+tx*tile;blob=r[off:off+n]
 if la0<33450000 and la0+tile>33390000 and lo0< -82100000 and lo0+tile> -82180000:
  raw=bytearray(route_raw(ordinal));before=bytes(raw);ns=nodes(ordinal);nn=len(ns);p=2+nn*11;ne=struct.unpack_from('<H',raw,p)[0];p+=2;starts={};patch=[]
  for ni in range(nn):
   first,count=struct.unpack_from('<HB',raw,2+ni*11+8)
   for e in range(first,first+count):starts[e]=ns[ni]
  for edge in range(ne):
   target=struct.unpack_from('<I',raw,p)[0];nid=int.from_bytes(raw[p+9:p+12],'little');at=p+9;p+=12;n,p=var(raw,p);lat,lon=starts[edge];pts=[(lat/1e6,lon/1e6)]
   for j in range(n):
    a,p=var(raw,p);b,p=var(raw,p);lat+=unzz(a);lon+=unzz(b);pts.append((lat/1e6,lon/1e6))
   end=nodes(target>>16)[target&65535];pts.append((end[0]/1e6,end[1]/1e6))
   if unnamed(nid):
    name=match(pts)
    if name:raw[at:at+3]=nameid(name).to_bytes(3,'little');patch.append(at);routechanges[name]+=1
  masked=bytearray(raw)
  for at in patch:masked[at:at+3]=before[at:at+3]
  assert bytes(masked)==before;blob=zlib.compress(raw,9) if patch else blob
 rblobs.append((key,blob))
headerlen=36+nlev*12;body=bytearray();index=bytearray();levelidx=[]
for size,tiles in levels:
 rows=[]
 for key,blob in sorted(tiles.items()):rows.append((key,headerlen+len(body),len(blob)));body+=blob
 levelidx.append(rows)
for rows in levelidx:
 for row in rows:index+=struct.pack('<III',*row)
nb=zlib.compress('\0'.join(names).encode('utf-8'),9);header=b'AZMP'+struct.pack('<HHiiiiIII',version,nlev,minlat,minlon,maxlat,maxlon,headerlen+len(body)+len(index),len(nb),len(names));at=headerlen+len(body)
for (size,_),rows in zip(levels,levelidx):header+=struct.pack('<III',size,at,len(rows));at+=len(rows)*12
(OUT/'GA.azmap').write_bytes(header+body+index+nb)
body=bytearray();index=bytearray()
for key,blob in rblobs:index+=struct.pack('<III',key,40+len(body),len(blob));body+=blob
header=bytearray(r[:40]);struct.pack_into('<II',header,24,40+len(body),len(names));(OUT/'GA.azroute').write_bytes(header+body+index)
report=dict(passed=True,censusFeatures=len(source['features']),namedCensusFeatures=sum(bool(f['properties'].get('NAME')) for f in source['features']),mapNameChanges=dict(mapchanges),routeNameChanges=dict(routechanges),checkedTiles=checked,maximumCheckedRawBytes=maxraw,allGeometryCostsAndOriginalNameIDsPreserved=True,source='https://tigerweb.geo.census.gov/arcgis/rest/services/TIGERweb/Transportation/MapServer/8',criteria='Previously unnamed only; same name at 20/50/80 percent length, within 10m and 20 degree alignment; minimum 15m length')
(OUT/'road-name-validation.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2),flush=True)
