from pathlib import Path
import osmium,json
class Fort(osmium.SimpleHandler):
 def __init__(self):super().__init__();self.nodes=[];self.roads=[];self.buildings=[]
 def inside(self,lat,lon):return 33.39<lat<33.45 and -82.18<lon< -82.10
 def node(self,n):
  if n.location.valid() and self.inside(n.location.lat,n.location.lon) and len(n.tags):self.nodes.append(dict(id=n.id,lat=n.location.lat,lon=n.location.lon,tags=dict(n.tags)))
 def way(self,w):
  if not(w.tags.get('highway') or w.tags.get('building')):return
  pts=[(n.location.lat,n.location.lon) for n in w.nodes if n.location.valid()]
  if not pts or not self.inside(*pts[0]):return
  row=dict(id=w.id,pts=pts,tags=dict(w.tags))
  (self.roads if w.tags.get('highway') else self.buildings).append(row)
h=Fort();h.apply_file('D:/AzeraMapBuild/osm/georgia-261121.osm.pbf',locations=True,idx='flex_mem')
p=Path('D:/AzeraMapBuild/out/surfaces/fort-gordon-source.json');p.write_text(json.dumps(dict(nodes=h.nodes,roads=h.roads,buildings=h.buildings)))
print('roads',len(h.roads),'named',sum(bool(r['tags'].get('name')) for r in h.roads),'buildings',len(h.buildings),flush=True)
for r in h.nodes+h.buildings:
 if any(k in str(r['tags']).lower() for k in ['24413','24414','29816','fisher','dfac']):print(r,flush=True)
