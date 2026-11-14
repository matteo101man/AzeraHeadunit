"""Install the verified xtool AppImage in the task's private Linux directory."""
from pathlib import Path
import hashlib,json,os,subprocess
metadata=json.loads(Path('/mnt/d/AzeraEmulators/ios-tools/bootstrap.json').read_text())
archive=Path(metadata['path'].replace('D:\\','/mnt/d/').replace('\\','/'))
assert hashlib.sha256(archive.read_bytes()).hexdigest()==metadata['sha256'] and metadata['officialDigestVerified']
root=Path('/opt/vphone/azera-ios-tools')/metadata['release'];root.mkdir(parents=True,exist_ok=True)
os.chmod(archive,0o755)
app=root/'squashfs-root/AppRun'
if not app.is_file():
    with (root/'extraction.log').open('w') as log:subprocess.run([str(archive),'--appimage-extract'],cwd=root,stdout=log,stderr=subprocess.STDOUT,check=True,timeout=120)
wrapper=root/'xtool'
wrapper.write_text('#!/bin/bash\nset -euo pipefail\nexport PATH=/opt/vphone/toolchains/swift-6.4.1-RELEASE-ubuntu24.04/usr/bin:$PATH\nexec '+str(app)+' "$@"\n')
wrapper.chmod(0o755)
version=subprocess.run([str(wrapper),'--version'],capture_output=True,text=True,check=True,timeout=30)
help=subprocess.run([str(wrapper),'sdk','install','--help'],capture_output=True,text=True,check=True,timeout=30)
new=subprocess.run([str(wrapper),'new','--help'],capture_output=True,text=True,check=True,timeout=30)
(root/'sdk-install-help.txt').write_text(help.stdout);(root/'new-help.txt').write_text(new.stdout)
report={'installed':True,'version':version.stdout.strip(),'wrapper':str(wrapper),'archiveSHA256':metadata['sha256'],
        'officialDigestVerified':True,'appleCredentialsUsed':False,'sdkInstalled':False}
Path('/mnt/d/AzeraEmulators/ios-tools/install.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2));print(help.stdout);print(new.stdout)
