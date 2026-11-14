"""Download the official xtool release; probe Apple's SDK archive without credentials."""
from pathlib import Path
import hashlib,json,time,urllib.error,urllib.parse,urllib.request
OUT=Path('D:/AzeraEmulators/ios-tools');OUT.mkdir(parents=True,exist_ok=True)
def request(url,method='GET'):
    return urllib.request.urlopen(urllib.request.Request(url,method=method,headers={'User-Agent':'AzeraHeadunit-iOS-lab','Accept':'application/vnd.github+json' if url.startswith('https://api.github.com/') else '*/*'}),timeout=30)
with request('https://api.github.com/repos/xtool-org/xtool/releases/latest') as response:release=json.load(response)
asset=next(a for a in release['assets'] if a['name']=='xtool-x86_64.AppImage')
assert 0<asset['size']<=1024*1024*1024
target=OUT/(release['tag_name']+'-'+asset['name']);digest=asset.get('digest','') or ''
if not target.is_file() or target.stat().st_size!=asset['size']:
    part=target.with_suffix('.part');count=0;last=time.monotonic()
    with request(asset['browser_download_url']) as response,part.open('wb') as stream:
        while chunk:=response.read(1024*1024):
            stream.write(chunk);count+=len(chunk)
            if time.monotonic()-last>15:print('Downloaded xtool',count,'/',asset['size'],'bytes',flush=True);last=time.monotonic()
    assert count==asset['size'];part.replace(target)
actual=hashlib.sha256(target.read_bytes()).hexdigest()
if digest:assert digest=='sha256:'+actual,'Official release digest mismatch'
result={'downloaded':True,'release':release['tag_name'],'releaseURL':release['html_url'],'published':release['published_at'],
    'path':str(target),'bytes':asset['size'],'sha256':actual,'officialDigestVerified':bool(digest),'observed':time.time()}
sdk='https://download.developer.apple.com/Developer_Tools/Xcode_27.1/Xcode_27.1_Apple_silicon.xip'
try:
    with request(sdk,'HEAD') as response:
        final=urllib.parse.urlparse(response.url)
        result['appleDownloadProbe']={'requestedURL':sdk,'status':response.status,'finalHost':final.hostname,'finalPath':final.path,
            'contentType':response.headers.get('Content-Type'),'contentLength':response.headers.get('Content-Length')}
except urllib.error.HTTPError as error:result['appleDownloadProbe']={'requestedURL':sdk,'status':error.code,'error':error.reason}
except Exception as error:result['appleDownloadProbe']={'error':type(error).__name__+': '+str(error)}
(OUT/'bootstrap.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
