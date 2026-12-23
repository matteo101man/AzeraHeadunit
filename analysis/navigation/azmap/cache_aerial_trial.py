"""Cache a bounded USGS orthoimage for an offline hybrid-layer trial.
The original vector map and routing files are unchanged. Image age/resolution
are those of the USGS service; this is not current satellite imagery.
"""
from pathlib import Path
import urllib.request,urllib.parse,json,struct,hashlib,requests
from requests.adapters import HTTPAdapter
from urllib3.util.retry import Retry
session=requests.Session();session.mount("https://",HTTPAdapter(max_retries=Retry(total=3,backoff_factor=1)))
from PIL import Image
OUT=Path('D:/AzeraMapBuild/out/surfaces');OUT.mkdir(exist_ok=True)
base='https://imagery.nationalmap.gov/arcgis/rest/services/USGSNAIPImagery/ImageServer/exportImage'
params={'bbox':'-82.1620,33.4030,-82.1280,33.4310','bboxSR':4326,'imageSR':4326,'size':'3072,2530','format':'jpg','f':'pjson','interpolation':'RSP_BilinearInterpolation','renderingRule':json.dumps({'rasterFunction':'NaturalColor'})}
url=base+'?'+urllib.parse.urlencode(params)
r=session.get(url,timeout=45);r.raise_for_status();meta=r.json()
r=session.get(meta["href"],timeout=45);r.raise_for_status();photo=r.content
(OUT/'fort-gordon-aerial.jpg').write_bytes(photo)
im=Image.open(OUT/'fort-gordon-aerial.jpg').convert('RGB');w,h=im.size;e=meta['extent']
pixels=bytearray(w*h*2)
for i,(r,g,b) in enumerate(im.getdata()):struct.pack_into('<H',pixels,i*2,((r>>3)<<11)|((g>>2)<<5)|(b>>3))
header=b'AZAR'+struct.pack('<HHiiii',w,h,*[round(e[k]*1e6) for k in ('xmin','ymin','xmax','ymax')])
out=OUT/'fort-gordon-aerial.azr';out.write_bytes(header+pixels)
record=dict(source=url,service='USGS The National Map / USDA NAIP orthoimagery',extent=e,width=w,height=h,format='AZAR RGB565 little endian, north-to-south rows',bytes=out.stat().st_size,sha256=hashlib.sha256(out.read_bytes()).hexdigest(),limitations='Bounded historical imagery trial; source date varies. No network is used by the navigation renderer.')
(OUT/'aerial-provenance.json').write_text(json.dumps(record,indent=2)+'\n');print(json.dumps(record),flush=True)
