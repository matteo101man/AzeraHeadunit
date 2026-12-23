"""Fetch a bounded public Census road-name reference, for offline enrichment."""
from pathlib import Path
import requests,json,hashlib
root='https://tigerweb.geo.census.gov/arcgis/rest/services/TIGERweb/Transportation/MapServer/8'
params=dict(f='geojson',where='1=1',geometry='-82.18,33.39,-82.10,33.45',geometryType='esriGeometryEnvelope',inSR=4326,outSR=4326,spatialRel='esriSpatialRelIntersects',outFields='*',resultRecordCount=5000)
r=requests.get(root+'/query',params=params,timeout=60);r.raise_for_status();data=r.json();assert data['type']=='FeatureCollection' and data['features'] and not data.get('exceededTransferLimit')
out=Path('D:/AzeraMapBuild/out/surfaces');out.mkdir(exist_ok=True)
(out/'fort-gordon-census-roads.json').write_text(json.dumps(data))
(out/'census-road-provenance.json').write_text(json.dumps(dict(service=root,query=r.url,source='U.S. Census Bureau TIGERweb, Local Roads, January 1 2026',features=len(data['features']),runtimeNetworkRequired=False),indent=2))
print(len(data['features']),'road features')
