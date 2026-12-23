"""PC-side admin for the G Market cloud (uses your gcloud sign-in; never handles API keys).

  python cloudctl.py --project P add-car KEYFILE [--name "Azera"]   register a car key (stores only its SHA-256)
  python cloudctl.py --project P publish-update FILE.azup VERSION    upload a signed update and point /update/latest at it
  python cloudctl.py --project P push-music FOLDER                    upload songs + .lrc (ASCII names only) to music/
  python cloudctl.py --project P set-jamendo CLIENT_ID               enable Jamendo (CC music) for the assistant (free key: devportal.jamendo.com)
  python cloudctl.py --project P pull-logs [DEST]                     download uploaded car logs (default Desktop/AzeraCarLogs/cloud)
  python cloudctl.py --project P status                               show today's OpenAI budget use and car list

gcloud lives in D:/AzeraTools/google-cloud-sdk. Run `gcloud auth login` once.
"""
from pathlib import Path
import argparse, hashlib, json, os, subprocess, sys, urllib.parse, urllib.request, datetime

GCLOUD = os.environ.get('GCLOUD', r'D:\AzeraTools\google-cloud-sdk\bin\gcloud.cmd')
AUDIO = {'.mp3', '.m4a', '.aac', '.flac', '.wav', '.lrc'}

def gcloud(*args, capture=True):
    r = subprocess.run([GCLOUD, *args], capture_output=capture, text=True)
    if r.returncode: sys.exit(f'gcloud {" ".join(args[:3])}... failed:\n{r.stderr}')
    return r.stdout.strip() if capture else ''

def token():
    # gcloud's own credential store did not save on this PC; fall back to the saved sign-in (ADC) file.
    r = subprocess.run([GCLOUD, 'auth', 'print-access-token'], capture_output=True, text=True)
    if r.returncode == 0 and r.stdout.strip(): return r.stdout.strip()
    adc = Path(os.environ['APPDATA']) / 'gcloud' / 'legacy_credentials'
    files = list(adc.glob('*/adc.json'))
    if not files: sys.exit('no gcloud sign-in found: run gcloud auth login')
    env = {**os.environ, 'GOOGLE_APPLICATION_CREDENTIALS': str(files[0])}
    r = subprocess.run([GCLOUD, 'auth', 'application-default', 'print-access-token'], capture_output=True, text=True, env=env)
    if r.returncode: sys.exit('could not get an access token: ' + r.stderr)
    return r.stdout.strip()

def fs(project, method, path, body=None):
    url = f'https://firestore.googleapis.com/v1/projects/{project}/databases/(default)/documents/{path}'
    req = urllib.request.Request(url, data=json.dumps(body).encode() if body is not None else None, method=method,
                                 headers={'Authorization': f'Bearer {token()}', 'Content-Type': 'application/json'})
    with urllib.request.urlopen(req, timeout=30) as r: return json.load(r)

def val(v):
    if isinstance(v, bool): return {'booleanValue': v}
    if isinstance(v, int): return {'integerValue': str(v)}
    return {'stringValue': str(v)}

def bucket(project): return f'gs://{project}.firebasestorage.app'

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--project', required=True); sub = ap.add_subparsers(dest='cmd', required=True)
    p = sub.add_parser('add-car'); p.add_argument('keyfile'); p.add_argument('--name', default='Azera')
    p = sub.add_parser('publish-update'); p.add_argument('file'); p.add_argument('version')
    p = sub.add_parser('push-music'); p.add_argument('folder')
    p = sub.add_parser('set-jamendo'); p.add_argument('client_id')
    p = sub.add_parser('pull-logs'); p.add_argument('dest', nargs='?', default=str(Path.home() / 'Desktop/AzeraCarLogs/cloud'))
    sub.add_parser('status')
    a = ap.parse_args(); P = a.project
    if a.cmd == 'add-car':
        key = Path(a.keyfile).read_text().strip().lower()
        if len(key) != 64 or any(c not in '0123456789abcdef' for c in key): sys.exit('key file must hold 64 hex characters')
        h = hashlib.sha256(key.encode()).hexdigest()
        fs(P, 'PATCH', f'cars/{h}', {'fields': {'enabled': val(True), 'name': val(a.name)}}); print(f'car registered ({h[:12]}...)')
    elif a.cmd == 'publish-update':
        f = Path(a.file); data = f.read_bytes(); sha = hashlib.sha256(data).hexdigest(); obj = f'updates/GMarket-{a.version}.azup'
        if data[:5] != b'AZUP1': sys.exit('not a signed .azup bundle')
        gcloud('storage', 'cp', str(f), f'{bucket(P)}/{obj}', capture=False)
        fs(P, 'PATCH', 'meta/update', {'fields': {'version': val(a.version), 'size': val(len(data)), 'sha256': val(sha), 'object': val(obj)}})
        print(f'update {a.version} published ({len(data)} bytes)')
    elif a.cmd == 'push-music':
        for f in sorted(Path(a.folder).iterdir()):
            if f.suffix.lower() not in AUDIO: continue
            if not all(32 <= ord(c) < 127 for c in f.name): print(f'skip {f.name!r}: rename to plain letters first (accented names froze the car)'); continue
            sha = hashlib.sha256(f.read_bytes()).hexdigest()
            gcloud('storage', 'cp', '--custom-metadata', f'sha256={sha}', str(f), f'{bucket(P)}/music/{f.name}', capture=False); print('uploaded', f.name)
    elif a.cmd == 'set-jamendo':
        if not all(c.isalnum() for c in a.client_id) or not 4 <= len(a.client_id) <= 40: sys.exit('that does not look like a Jamendo client id')
        fs(P, 'PATCH', 'meta/config?updateMask.fieldPaths=jamendo_client_id', {'fields': {'jamendo_client_id': val(a.client_id)}})
        print('Jamendo enabled for the assistant')
    elif a.cmd == 'pull-logs':
        Path(a.dest).mkdir(parents=True, exist_ok=True)
        gcloud('storage', 'rsync', '--recursive', f'{bucket(P)}/logs', a.dest, capture=False); print('logs in', a.dest)
    elif a.cmd == 'status':
        day = datetime.datetime.utcnow().strftime('%Y-%m-%d')
        try: b = fs(P, 'GET', f'budget/{day}').get('fields', {})
        except Exception: b = {}
        print('today OpenAI use:', {k: v.get('integerValue') for k, v in b.items()}, '(caps: voice 40, chat 80, translate 100)')
        cars = fs(P, 'GET', 'cars').get('documents', [])
        for c in cars: print('car', c['name'].rsplit('/', 1)[1][:12], c['fields'].get('name', {}).get('stringValue'), c['fields'].get('enabled'))

if __name__ == '__main__':
    main()
