"""Fetch official Windows SDK tools to D:, verify repository SHA1 before unpacking."""
from pathlib import Path
import hashlib, json, subprocess, urllib.request, xml.etree.ElementTree as ET, zipfile
ROOT = Path('D:/AzeraEmulators')
downloads = ROOT / 'downloads'
downloads.mkdir(parents=True, exist_ok=True)
index = downloads / 'repository2-3.xml'
if not index.exists():
    urllib.request.urlretrieve('https://dl.google.com/android/repository/repository2-3.xml', index)
repo = ET.parse(index).getroot()
package = next(p for p in repo if p.attrib.get('path') == 'cmdline-tools;latest')
archive = next(a for a in package.findall('archives/archive') if a.findtext('host-os') == 'windows')
name = archive.findtext('complete/url')
expected = archive.findtext('complete/checksum')
size = int(archive.findtext('complete/size'))
assert '/' not in name and '\\' not in name
target = downloads / name
if not target.exists() or target.stat().st_size != size:
    print('Downloading official command-line tools', name, size, flush=True)
    subprocess.run(['curl.exe', '--fail', '--silent', '--show-error',
                    '--connect-timeout', '10', '--max-time', '300', '--continue-at', '-',
                    '--output', str(target),
                    'https://dl.google.com/android/repository/' + name], check=True)
assert target.stat().st_size == size
assert hashlib.sha1(target.read_bytes()).hexdigest() == expected
destination = ROOT / 'sdk/cmdline-tools/latest'
destination.mkdir(parents=True, exist_ok=True)
with zipfile.ZipFile(target) as z:
    for info in z.infolist():
        parts = Path(info.filename).parts
        assert parts[0] == 'cmdline-tools' and '..' not in parts
        if len(parts) < 2 or info.is_dir(): continue
        out = destination.joinpath(*parts[1:])
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_bytes(z.read(info))
result = {'archive': name, 'sha1': expected, 'size': size,
          'sdk': str(ROOT / 'sdk'), 'source': 'https://dl.google.com/android/repository/repository2-3.xml'}
(ROOT / 'tools-install.json').write_text(json.dumps(result, indent=2)+'\n')
print(json.dumps(result))
