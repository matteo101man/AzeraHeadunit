from pathlib import Path
import hashlib, json, re, sqlite3, sys

src = Path('E:/Azera-capture-results/Run00000001')
out = Path(__file__).parent / 'device-results/car-capture-20261013'
raw = out / 'Run00000001'
out.mkdir(parents=True, exist_ok=True)
manifest = []
for p in sorted((raw if '--analyze-only' in sys.argv else src).rglob('*')):
    if not p.is_file():
        continue
    data = p.read_bytes()
    relative = p.relative_to(raw if '--analyze-only' in sys.argv else src)
    target = raw / relative
    target.parent.mkdir(parents=True, exist_ok=True)
    if target.exists() and target.read_bytes() != data:
        raise RuntimeError(f'Existing evidence differs: {target}')
    if not target.exists():
        target.write_bytes(data)
    assert hashlib.sha256(target.read_bytes()).digest() == hashlib.sha256(data).digest()
    manifest.append(dict(path=relative.as_posix(), bytes=len(data), sha256=hashlib.sha256(data).hexdigest()))
(out / 'manifest.json').write_text(json.dumps(manifest, indent=2), encoding='utf-8')

def decode(p):
    b = p.read_bytes()
    return b.decode('utf-16') if b.startswith((b'\xff\xfe', b'\xfe\xff')) else b.decode('utf-8', errors='replace')

report = decode(raw / 'capture-report.txt')
markers = [l for l in report.splitlines() if '[AZERA-CAPTURE]' in l or 'logging not enabled' in l or l.startswith('SUMMARY')]
(out / 'markers.txt').write_text('\n'.join(markers), encoding='utf-8')
steps = []
for l in markers:
    m = re.search(r'tick=(\d+) STEP (BEGIN|DONE|SKIPPED|PROBLEM): (.+)', l)
    if not m: continue
    tick, kind, name = m.groups()
    if kind == 'BEGIN': steps.append(dict(name=name, begin_tick=int(tick)))
    else: steps[-1].update(result=kind, end_tick=int(tick), duration_ms=int(tick)-steps[-1]['begin_tick'])
(out / 'steps.json').write_text(json.dumps(steps, indent=2), encoding='utf-8')
changes = []
before = {p.relative_to(raw/'before-DiskA3').as_posix(): p for p in (raw/'before-DiskA3').rglob('*') if p.is_file()}
after = {p.relative_to(raw/'after-DiskA3').as_posix(): p for p in (raw/'after-DiskA3').rglob('*') if p.is_file()}
for k in sorted(before.keys() | after.keys()):
    a, b = before.get(k), after.get(k)
    if a and b and a.read_bytes() == b.read_bytes(): continue
    changes.append(dict(path=k, status='changed' if a and b else 'added' if b else 'missing_after', before_bytes=a.stat().st_size if a else None, after_bytes=b.stat().st_size if b else None))
(out/'changes.json').write_text(json.dumps(changes, indent=2), encoding='utf-8')
logs = []
for p in sorted((raw/'after-DiskA3/debug_log').glob('debug*.txt')):
    t = decode(p)
    if '[AZERA-CAPTURE]' in t:
        logs.append(p)
        (out/(p.stem+'.decoded.txt')).write_text(t, encoding='utf-8')
        chunks = re.split(r'(?=\[AZERA-CAPTURE\][^\r\n]*STEP BEGIN:)', t)
        segments = out/'segments'
        segments.mkdir(exist_ok=True)
        for chunk in chunks:
            m = re.search(r'STEP BEGIN: ([^\r\n]+)', chunk)
            if m:
                name = re.sub(r'[^a-z0-9]+', '-', m[1].lower()).strip('-')
                if name == 'aux': name = 'aux-input'  # AUX is a Windows device name.
                (segments/(name+'.txt')).write_text(chunk, encoding='utf-8')
summary = dict(files=len(manifest), bytes=sum(x['bytes'] for x in manifest), steps=steps, changes=changes, marker_logs=[p.name for p in logs])
db = []
for name in ('PBDB.dat', 'RCCALL.dat', 'RCRCV.dat', 'RCMISS.dat'):
    versions = {}
    for phase in ('before', 'after'):
        p = raw / (phase+'-DiskA3') / 'Bluetooth' / name
        conn = sqlite3.connect(p.resolve().as_uri()+'?mode=ro', uri=True)
        conn.execute('PRAGMA query_only=ON')
        tables = []
        for table, sql in conn.execute("SELECT name,sql FROM sqlite_master WHERE type='table'"):
            quoted = '"'+table.replace('"','""')+'"'
            tables.append(dict(table=re.sub(r'[0-9a-fA-F]{12}', '<selected-phone>', table), rows=conn.execute('SELECT count(*) FROM '+quoted).fetchone()[0], schema=re.sub(r'[0-9a-fA-F]{12}', '<selected-phone>', sql)))
        versions[phase] = dict(integrity=conn.execute('PRAGMA integrity_check').fetchone()[0], tables=tables)
        conn.close()
    db.append(dict(file=name, versions=versions))
summary['databases'] = db
identities = []
for relative in ('GMarket-v2/AzeraScene.dll', 'GMarket-v2/AzeraDesktop.exe', 'GMarketBT/btNeoP.exe', 'GMarketBT/ABH.dll', 'GMarketRecovery/GMarketManage.exe'):
    p = raw/'after-DiskA3'/relative
    current = Path('usb-sky-menu/GMarket-v2-candidate') / relative.split('/')[-1]
    if relative.startswith('GMarketBT/'):
        current = Path('usb-sky-menu/GMarket-v2-candidate/BluetoothOwner') / p.name
    digest = hashlib.sha256(p.read_bytes()).hexdigest()
    identities.append(dict(file=relative, sha256=digest, current_candidate_match=hashlib.sha256(current.read_bytes()).hexdigest()==digest if current.exists() else None))
summary['installed_identities'] = identities
for p in sorted((out/'segments').glob('*.txt')):
    kept, seen = [], set()
    for l in p.read_text(encoding='utf-8').splitlines():
        l = l.strip()
        if not l or any(x in l for x in ('IsCardDecodingComplete', 'current coord', 'AT*PIND?', '*PIND:', '[LDRX]OK')):
            continue
        norm = re.sub(r'\[\d\d:\d\d:\d\d\.\d+\]|\[HCS [^]]+\]|\[SysMag[^]]+\]', '', l)
        if norm in seen: continue
        seen.add(norm)
        kept.append(l)
    p.with_suffix('.compact').write_text('\n'.join(kept), encoding='utf-8')
    # Ordered serial events for future recorded-response tests. Redact private identities.
    events = []
    for line in p.read_text(encoding='utf-8').splitlines():
        m = re.search(r'\[(\d\d:\d\d:\d\d\.\d+)\]\[(LDTX|LDRX)\](.+)', line)
        if not m: continue
        timestamp, direction, payload = m.groups()
        if payload.startswith(('AT*PIND?', '*PIND:', 'OK')): continue
        payload = re.sub(r'ATD[^;]+;', 'ATD<phone-number>;', payload)
        payload = re.sub(r"(\*PLCC:[^']*')[^']*(',\d+,')[^']*'", r"\1<contact>\2<phone-number>'", payload)
        payload = re.sub(r'[0-9A-Fa-f]{12}', '<phone-address>', payload)
        if payload.startswith('*PLPD:'):
            payload = re.sub(r"'[^']*'", "'<phone-name>'", payload)
        events.append(dict(time=timestamp, direction=direction, payload=payload))
    fixture = out/'recorded-events'
    fixture.mkdir(exist_ok=True)
    (fixture/(p.stem+'.json')).write_text(json.dumps(dict(step=p.stem, provenance='physical factory log; passive observation; not a GMarket control test', events=events), indent=2), encoding='utf-8')
(out/'summary.json').write_text(json.dumps(summary, indent=2), encoding='utf-8')
print(json.dumps({k:v for k,v in summary.items() if k in ('files','bytes','databases','installed_identities')}, indent=2))
