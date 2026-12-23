"""Exercise every G Market cloud endpoint (cloud/API.md) against the emulator or production.

  python test_api.py --emulator              # seeds a test car key in the Firestore emulator
  python test_api.py --base https://us-central1-<project>.cloudfunctions.net/api --key-file car-key.txt

Never prints lyrics. Voice is tested only when --voice-wav is given (it costs a few cents).
"""
import argparse, json, os, secrets, struct, sys, time, urllib.error, urllib.parse, urllib.request, hashlib

def call(base, key, method, path, body=None, headers=None, ip='8.8.8.8'):
    h = {'X-Car-Key': key, 'X-Forwarded-For': ip, **(headers or {})}
    req = urllib.request.Request(base + path, data=body, method=method, headers=h)
    try:
        with urllib.request.urlopen(req, timeout=120) as r: return r.status, dict(r.headers), r.read()
    except urllib.error.HTTPError as e: return e.code, dict(e.headers), e.read()

def kv(b): return dict(l.split('=', 1) for l in b.decode('utf-8', 'replace').splitlines() if '=' in l)

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--emulator', action='store_true'); ap.add_argument('--base'); ap.add_argument('--key-file')
    ap.add_argument('--project', default='demo-gmarket'); ap.add_argument('--voice-wav')
    a = ap.parse_args(); ok = True
    if a.emulator:
        base = f'http://127.0.0.1:5001/{a.project}/us-central1/api'
        key = secrets.token_hex(32); car = hashlib.sha256(key.encode()).hexdigest()
        doc = json.dumps({'fields': {'enabled': {'booleanValue': True}, 'name': {'stringValue': 'test car'}}}).encode()
        urllib.request.urlopen(urllib.request.Request(f'http://127.0.0.1:8085/v1/projects/{a.project}/databases/(default)/documents/cars?documentId={car}',
            data=doc, method='POST', headers={'Content-Type': 'application/json', 'Authorization': 'Bearer owner'}), timeout=20).read()
    else:
        base = a.base.rstrip('/'); key = open(a.key_file).read().strip()

    def check(name, cond, info=''):
        nonlocal ok; ok &= bool(cond); print(f"{'PASS' if cond else 'FAIL'} {name} {info}")

    s, _, b = call(base, '0' * 64, 'GET', '/ping'); check('unknown key rejected', s == 401, s)
    s, _, b = call(base, key, 'GET', '/ping'); check('ping', s == 200 and kv(b).get('ok') == '1', b[:60])
    s, _, b = call(base, key, 'GET', '/time'); t = kv(b); check('time', s == 200 and abs(int(t.get('utc', 0)) - time.time()) < 120 and 'tz' in t, {k: t.get(k) for k in ('tz', 'tz_offset_min')})
    s, _, b = call(base, key, 'GET', '/weather'); w = kv(b); check('weather (or hourly limit reached)', (s == 200 and 'temp_f' in w and 'text' in w) or (s == 429 and w.get('error') == 'rate'), {k: w.get(k) for k in ('city', 'temp_f', 'text', 'error')})
    q = urllib.parse.urlencode({'artist': 'Radiohead', 'title': 'Creep', 'duration': 239})
    s, _, b = call(base, key, 'GET', '/lyrics?' + q); lines = [l for l in b.decode('utf-8-sig', 'replace').splitlines() if l.startswith('[0')]
    check('lyrics (English, synced)', s == 200 and len(lines) > 10 and '{' not in ''.join(lines), f'{len(lines)} lines')
    t0 = time.time(); s2, _, b2 = call(base, key, 'GET', '/lyrics?' + q); check('lyrics cached', s2 == 200 and b2 == b, f'{time.time() - t0:.2f}s')
    s, _, b = call(base, key, 'GET', '/art?' + urllib.parse.urlencode({'artist': 'Radiohead', 'title': 'Creep', 'size': 96}))
    head, _, px = b.partition(b'\n'); check('art rgb565 96x96', s == 200 and head == b'w=96 h=96' and len(px) == 96 * 96 * 2, f'{len(px)} bytes')
    s, _, b = call(base, key, 'GET', '/radio'); st = [l for l in b.decode().splitlines() if l.startswith('station=')]
    check('radio list', s == 200 and len(st) >= 1 and all('|http://' in l for l in st), f'{len(st)} stations')
    s, _, b = call(base, key, 'GET', '/update/latest'); check('update/latest answers', s in (200, 404), s)
    s, _, b = call(base, key, 'POST', '/logs?name=test.txt', body=b'hello from the test\r\n'); check('logs upload', s == 200, b[:40])
    s, _, b = call(base, key, 'POST', '/logs?name=../evil', body=b'x'); check('logs bad name rejected', s == 400, s)
    s, _, b = call(base, key, 'GET', '/music/manifest'); check('music manifest', s == 200, f'{len(b)} bytes')
    s, _, b = call(base, key, 'GET', '/podcasts'); check('podcasts removed', s == 404, s)
    s, _, b = call(base, key, 'GET', '/radio/countries'); cl = [l for l in b.decode('utf-8', 'replace').splitlines() if l.startswith('country=')]
    check('radio countries', s == 200 and len(cl) >= 20 and all(len(l.split('|')) == 5 and len(l[8:10]) == 2 for l in cl), f'{len(cl)} countries')
    s, _, b = call(base, key, 'GET', '/radio/stations?country=FR'); sl = [l for l in b.decode('utf-8', 'replace').splitlines() if l.startswith('station=')]
    check('radio stations FR (http, 6 fields)', s == 200 and len(sl) >= 5 and all('|http://' in l and len(l.split('|')) == 6 for l in sl), f'{len(sl)} stations')
    s, _, b = call(base, key, 'GET', '/radio/stations?country=France'); check('radio stations rejects bad country', s == 400, s)
    s, _, b = call(base, key, 'GET', '/radio/stations?country=FR&offset=10&limit=10'); pl = b.decode('utf-8', 'replace').splitlines()
    tot = [int(l[6:]) for l in pl if l.startswith('total=')]; ps = [l for l in pl if l.startswith('station=')]
    check('radio stations paged (2.0.17: total, offset 10, 10 stations, none of the first page)', s == 200 and tot and tot[0] >= 20 and len(ps) == 10 and not set(ps) & set(sl[:10]), (tot, len(ps)))
    cc = {l[8:10]: int(l.split('|')[2]) for l in cl}
    check('radio countries count playable stations (2.0.17: every listed country has one)', all(v >= 1 for v in cc.values()) and 'US' in cc, len(cc))
    s, _, b = call(base, key, 'POST', '/chat?rate=16000&conv=zz', body=bytes(32000)); check('chat rejects bad conversation id', s in (400, 503), (s, b[:40]))
    s, _, b = call(base, key, 'GET', '/fetch/file?id=../etc'); check('fetch rejects bad id', s == 400, s)
    s, _, b = call(base, key, 'GET', '/nope'); check('unknown path 404', s in (404,), s)
    s, _, b = call(base, key, 'POST', '/voice?rate=16000', body=b'\0\0' * 100); check('voice rejects tiny audio / missing key', s in (400, 503), (s, b[:40]))
    # rate limit: time is 30/min; burst until 429 (counts the call above)
    from concurrent.futures import ThreadPoolExecutor
    with ThreadPoolExecutor(16) as ex: codes = list(ex.map(lambda _: call(base, key, 'GET', '/time')[0], range(34))); check('rate limit 429 on burst', 429 in codes, codes.count(429))
    if a.voice_wav:
        raw = open(a.voice_wav, 'rb').read(); pcm = raw[44:]
        s, _, b = call(base, key, 'POST', '/voice?rate=16000', body=pcm); head, _, out = b.partition(b'\n')
        check('voice answer (text only)', s == 200 and head.startswith(b'text=') and len(head) <= 5 + 158 * 3 and not out, head[:80])
    print('ALL PASS' if ok else 'SOME FAILED'); sys.exit(0 if ok else 1)

if __name__ == '__main__':
    main()
