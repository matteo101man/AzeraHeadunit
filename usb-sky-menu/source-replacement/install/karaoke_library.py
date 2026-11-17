"""Build the G Market Karaoke library (copy the result to <stick>\\Karaoke or \\DiskA3\\Karaoke).

  python karaoke_library.py import-ultrastar SRC DEST
      UltraStar song folders (e.g. the Creative Commons songs from
      github.com/UltraStar-Deluxe/songs) -> DEST/<Artist - Title>/{song.txt,audio.mp3,license.txt}.
      Audio is transcoded to 128 kb/s MP3 (the head unit has no Vorbis decoder and
      MP3 decodes cheaply in fixed point); video/cover/background references are
      dropped (images on the stick upset the factory media scan); every song keeps
      its license.txt and DEST/CREDITS.txt lists them all.

  python karaoke_library.py import-music SRC DEST
      Your own music: for each audio file, reads title/artist/duration (ffprobe),
      asks LRCLIB (lrclib.net, a free open database of time-synced lyrics) for
      synced lyrics, and writes DEST/"Artist - Title".lrc + .mp3. Songs without
      synced lyrics are skipped and listed. Only title/artist/album/duration are
      sent to lrclib.net.

Needs ffmpeg/ffprobe (FFMPEG / FFPROBE env, PATH, or the ImageMagick bundle).
"""
from pathlib import Path
import json, os, re, shutil, subprocess, sys, time, urllib.parse, urllib.request

def tool(name):
    env = os.environ.get(name.upper())
    if env and Path(env).exists(): return env
    found = shutil.which(name)
    if found: return found
    bundled = Path(r'C:\Program Files\ImageMagick-7.1.0-Q16-HDRI') / (name + '.exe')
    if bundled.exists(): return str(bundled)
    sys.exit(f'{name} not found (set {name.upper()})')

AUDIO = {'.mp3', '.ogg', '.m4a', '.aac', '.flac', '.wav', '.opus', '.wma'}
SAFE = re.compile(r'[\\/:*?"<>|]')

def transcode(src, dst):
    dst.parent.mkdir(parents=True, exist_ok=True)
    r = subprocess.run([tool('ffmpeg'), '-hide_banner', '-loglevel', 'error', '-y', '-i', str(src), '-vn', '-map_metadata', '-1',
                        '-ac', '2', '-ar', '44100', '-codec:a', 'libmp3lame', '-b:a', '128k', str(dst)])
    return r.returncode == 0 and dst.exists() and dst.stat().st_size > 1000

def header(raw, key):
    m = re.search(rb'^#' + key + rb':(.*?)\r?$', raw, re.M | re.I)
    return m.group(1).strip() if m else b''

def import_ultrastar(src, dest):
    src, dest = Path(src), Path(dest); dest.mkdir(parents=True, exist_ok=True); credits = []; done = 0
    for txt in sorted(src.rglob('*.txt')):
        if txt.name.lower() not in ('song.txt', 'duet.txt'): continue
        folder = txt.parent; raw = txt.read_bytes()
        audio_name = (header(raw, rb'AUDIO') or header(raw, rb'MP3')).decode('utf-8', 'replace')
        audio = folder / audio_name if audio_name else None
        if not audio or not audio.exists():
            cands = [p for p in folder.iterdir() if p.suffix.lower() in AUDIO and not p.stem.lower().startswith('instrumental')]
            audio = cands[0] if cands else None
        if not audio: print('skip (no audio):', folder.name); continue
        out = dest / SAFE.sub('_', folder.name)
        if not transcode(audio, out / 'audio.mp3'): print('skip (transcode failed):', folder.name); continue
        lines = [l for l in raw.split(b'\n') if not re.match(rb'#(MP3|AUDIO|VIDEO|COVER|BACKGROUND|VIDEOGAP|VOCALS|INSTRUMENTAL)\s*:', l, re.I)]
        head = b'#MP3:audio.mp3' + (b'\r' if raw.find(b'\r\n') >= 0 else b'')
        # keep the header block together: insert after the last leading '#' line
        i = 0
        while i < len(lines) and lines[i].startswith(b'#'): i += 1
        lines.insert(i, head)
        (out / 'song.txt').write_bytes(b'\n'.join(lines))
        lic = folder / 'license.txt'
        if lic.exists(): shutil.copyfile(lic, out / 'license.txt'); credits.append(f'== {folder.name}\r\n' + lic.read_text('utf-8', 'replace').strip().replace('\n', '\r\n'))
        else: credits.append(f'== {folder.name}\r\n(no license.txt in source)')
        done += 1; print('ok', folder.name)
    (dest / 'CREDITS.txt').write_text('Karaoke songs and their licenses\r\n\r\n' + '\r\n\r\n'.join(credits) + '\r\n', encoding='utf-8')
    print(f'{done} songs -> {dest}')

def probe(path):
    r = subprocess.run([tool('ffprobe'), '-v', 'error', '-show_entries', 'format=duration:format_tags=title,artist,album', '-of', 'json', str(path)], capture_output=True, text=True)
    if r.returncode: return None
    fmt = json.loads(r.stdout).get('format', {}); tags = {k.lower(): v for k, v in fmt.get('tags', {}).items()}
    title, artist = tags.get('title'), tags.get('artist')
    if not title or not artist:                                           # fall back to "Artist - Title" file names
        m = re.match(r'\s*(.+?)\s+-\s+(.+?)\s*$', Path(path).stem)
        if m: artist, title = artist or m.group(1), title or m.group(2)
    return title, artist, tags.get('album', ''), float(fmt.get('duration', 0) or 0)

def lrclib(title, artist, album, duration):
    q = {'track_name': title, 'artist_name': artist}
    if album: q['album_name'] = album
    if duration: q['duration'] = str(int(round(duration)))
    req = urllib.request.Request('https://lrclib.net/api/get?' + urllib.parse.urlencode(q), headers={'User-Agent': 'karaoke-library-importer/1.0'})
    try:
        with urllib.request.urlopen(req, timeout=20) as r: data = json.load(r)
    except Exception: return None
    return data.get('syncedLyrics') or None

def import_music(src, dest):
    src, dest = Path(src), Path(dest); dest.mkdir(parents=True, exist_ok=True); missing = []; done = 0
    for f in sorted(p for p in src.rglob('*') if p.suffix.lower() in AUDIO):
        info = probe(f)
        if not info or not info[0] or not info[1]: missing.append(f'{f.name}: no title/artist tags'); continue
        title, artist, album, dur = info
        lyrics = lrclib(title, artist, album, dur); time.sleep(0.3)               # be polite to the free service
        if not lyrics: missing.append(f'{artist} - {title}: no synced lyrics on LRCLIB'); continue
        base = SAFE.sub('_', f'{artist} - {title}')
        if not transcode(f, dest / (base + '.mp3')): missing.append(f'{base}: transcode failed'); continue
        (dest / (base + '.lrc')).write_text(f'[ti:{title}]\r\n[ar:{artist}]\r\n' + lyrics.replace('\r\n', '\n').replace('\n', '\r\n') + '\r\n', encoding='utf-8')
        done += 1; print('ok', base)
    print(f'{done} songs -> {dest}')
    if missing: print('skipped:\n  ' + '\n  '.join(missing))

if __name__ == '__main__':
    if len(sys.argv) != 4 or sys.argv[1] not in ('import-ultrastar', 'import-music'): sys.exit(__doc__)
    (import_ultrastar if sys.argv[1] == 'import-ultrastar' else import_music)(sys.argv[2], sys.argv[3])
