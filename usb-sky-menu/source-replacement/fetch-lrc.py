"""Fetch timed lyrics (.lrc) for karaoke songs from LRCLIB (lrclib.net, free, no account).

  python fetch-lrc.py "C:/path/Artist - Title (Karaoke Version).mp3" [more files or folders]
  python fetch-lrc.py FILE --list            show the candidates, write nothing
  python fetch-lrc.py FILE --pick 2          use candidate 2 from --list
  python fetch-lrc.py FILE --id 7300734      use that LRCLIB entry
  python fetch-lrc.py FILE --offset 1500     lyrics 1.5 s earlier (negative = later)
  python fetch-lrc.py FILE --force           overwrite an existing .lrc

The song name comes from the file name "Artist - Title.mp3"; "(Karaoke Version)",
"(Instrumental)" and similar tags are stripped for the search. The .lrc is written
next to the audio with the same name (what G Market's Karaoke page looks for),
UTF-8, with an [offset:] line you can edit later. The lyrics are never printed.

Karaoke versions are re-recordings: if the intro is a different length, the lines
will be early or late by a constant amount. Sing one line, note how far off it is,
then rerun with --offset (or edit the [offset:...] line in the .lrc).
"""
from pathlib import Path
import argparse, json, re, struct, sys, urllib.parse, urllib.request

TAGS = re.compile(r'\s*[\(\[][^\)\]]*(karaoke|instrumental|backing|minus one|no vocals?|lyrics?|version|cover|audio|video)[^\)\]]*[\)\]]'
                  r'|\s+with lyrics( on screen)?\s*$|\s+(official )?(lyric )?video\s*$', re.I)
VARIANT = re.compile(r'acoustic|live|demo|remix|drumless|instrumental|karaoke|unplugged|session|edit\b|mix\b', re.I)
AUDIO = {'.mp3', '.m4a', '.aac', '.flac', '.wav'}
AGENT = 'gmarket-karaoke-fetch/1.0 (personal karaoke lyrics)'

def mp3_seconds(path):
    """Length of an MP3 (Xing/Info/VBRI frame count, else constant bitrate estimate)."""
    data = Path(path).read_bytes(); i = 0
    if data[:3] == b'ID3':
        i = 10 + ((data[6] & 127) << 21 | (data[7] & 127) << 14 | (data[8] & 127) << 7 | (data[9] & 127))
    rates = {3: [0,32,40,48,56,64,80,96,112,128,160,192,224,256,320], 2: [0,8,16,24,32,40,48,56,64,80,96,112,128,144,160]}
    srs = {3: [44100,48000,32000], 2: [22050,24000,16000], 0: [11025,12000,8000]}
    while i + 4 < len(data):
        h = struct.unpack('>I', data[i:i+4])[0]
        if (h >> 21) == 0x7ff and (h >> 17) & 3 == 1:   # Layer III
            ver = (h >> 19) & 3; br = (h >> 12) & 15; sr = (h >> 10) & 3
            if ver != 1 and 0 < br < 15 and sr < 3: break
        i += 1
    else:
        return None
    rate = srs[ver][sr]; kbps = rates[3 if ver == 3 else 2][br]; mono = (h >> 6) & 3 == 3
    spf = 1152 if ver == 3 else 576
    side = (17 if mono else 32) if ver == 3 else (9 if mono else 17)
    x = data[i+4+side:i+4+side+16]
    if x[:4] in (b'Xing', b'Info') and struct.unpack('>I', x[4:8])[0] & 1:
        return struct.unpack('>I', x[8:12])[0] * spf / rate
    v = data[i+36:i+36+18]
    if v[:4] == b'VBRI':
        return struct.unpack('>I', v[14:18])[0] * spf / rate
    end = len(data) - (128 if data[-128:-125] == b'TAG' else 0)
    return (end - i) * 8 / (kbps * 1000)

def search_text(q):
    req = urllib.request.Request('https://lrclib.net/api/search?' + urllib.parse.urlencode({'q': q}), headers={'User-Agent': AGENT})
    with urllib.request.urlopen(req, timeout=20) as r:
        return [c for c in json.load(r) if c.get('syncedLyrics')]

def search(artist, title):
    q = urllib.parse.urlencode({'artist_name': artist, 'track_name': title})
    req = urllib.request.Request('https://lrclib.net/api/search?' + q, headers={'User-Agent': AGENT})
    with urllib.request.urlopen(req, timeout=20) as r:
        return [c for c in json.load(r) if c.get('syncedLyrics')]

def one(path, a):
    path = Path(path); out = path.with_suffix('.lrc')
    if ' - ' not in path.stem:
        print(f'skip {path.name}: name it "Artist - Title{path.suffix}"'); return
    artist, title = (TAGS.sub('', x).strip() for x in path.stem.split(' - ', 1))
    secs = mp3_seconds(path) if path.suffix.lower() == '.mp3' else None
    if out.exists() and not a.force and not a.list:
        print(f'skip {path.name}: {out.name} already there (--force to replace)'); return
    # Names are often "Title - Artist": try both orders, then a free-text search.
    found = search(artist, title)
    if not found:
        found = search(title, artist)
        if found: artist, title = title, artist
    if not found:
        found = search_text(f'{artist} {title}')
    if not found:
        print(f'{path.name}: no timed lyrics on LRCLIB for "{artist}" / "{title}"'); return
    # Karaoke tracks follow the studio recording: rank acoustic/live/remix/etc. last,
    # then by how close the length is (karaoke files often add a count-in and silence).
    odd = lambda c: bool(VARIANT.search(f'{c.get("trackName")} {c.get("albumName")}')) and not VARIANT.search(title)
    found.sort(key=lambda c: (odd(c), abs((c.get('duration') or 0) - secs) if secs else 0))
    print(f'{path.name}: audio {secs:.1f} s' if secs else f'{path.name}:')
    for n, c in enumerate(found[:8], 1):
        lines = sum(1 for l in c['syncedLyrics'].splitlines() if l.strip())
        first = re.search(r'\[(\d+):(\d+(?:\.\d+)?)\]', c['syncedLyrics'])
        first = f'first line {int(first[1]) * 60 + float(first[2]):.1f} s' if first else ''
        print(f'  {n}. {c.get("artistName")} - {c.get("trackName")} [{c.get("albumName")}]  {c.get("duration")} s  {lines} lines  {first}  (id {c.get("id")})')
    if a.list: return
    if a.id:
        req = urllib.request.Request(f'https://lrclib.net/api/get/{a.id}', headers={'User-Agent': AGENT})
        with urllib.request.urlopen(req, timeout=20) as r: c = json.load(r)
        found.insert(0, c)
    else:
        c = found[min(max(a.pick, 1), len(found)) - 1]
    if secs and abs((c.get('duration') or 0) - secs) > 4:
        print(f'  note: lengths differ by {abs(c["duration"] - secs):.0f} s; the karaoke intro may differ, check the timing')
    body = '\n'.join(l for l in c['syncedLyrics'].splitlines() if l.strip())
    head = f'[ar:{c.get("artistName")}]\n[ti:{c.get("trackName")}]\n[offset:{a.offset}]\n[re:LRCLIB id {c.get("id")}]\n'
    out.write_text(head + body + '\n', encoding='utf-8-sig', newline='\r\n')
    print(f'  wrote {out.name} (candidate {found.index(c) + 1}, offset {a.offset} ms)')

def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('paths', nargs='+'); p.add_argument('--list', action='store_true')
    p.add_argument('--pick', type=int, default=1); p.add_argument('--offset', type=int, default=0)
    p.add_argument('--force', action='store_true'); p.add_argument('--id', type=int, help='use this LRCLIB id')
    a = p.parse_args(); sys.stdout.reconfigure(errors='replace')
    for raw in a.paths:
        r = Path(raw)
        for f in (sorted(x for x in r.iterdir() if x.suffix.lower() in AUDIO) if r.is_dir() else [r]):
            try: one(f, a)
            except Exception as e: print(f'{f.name}: {e}')

if __name__ == '__main__':
    main()
