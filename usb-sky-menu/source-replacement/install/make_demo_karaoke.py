"""Generate a public-domain demo karaoke song: "Twinkle Twinkle Little Star"
(traditional melody and lyrics), synthesized here, with an UltraStar .txt whose
timing is computed from the same note list, so lyrics and audio match exactly.

  python make_demo_karaoke.py OUT_DIR      -> OUT_DIR/Traditional - Twinkle Twinkle Little Star/{song.txt,song.wav}
"""
from pathlib import Path
import math, os, shutil, struct, subprocess, sys, wave

BPM = 240                 # UltraStar beats: 15000/BPM = 62.5 ms each; a quarter note = 8 beats = 500 ms
GAP = 2000                # ms of intro before the first note
RATE = 22050
C, D, E, F, G, A = 60, 62, 64, 65, 67, 69
LINES = [  # (syllable, midi note, quarters); a leading space starts a new word
    [("Twin", C, 1), ("kle ", C, 1), ("twin", G, 1), ("kle ", G, 1), ("lit", A, 1), ("tle ", A, 1), ("star", G, 2)],
    [("How ", F, 1), ("I ", F, 1), ("won", E, 1), ("der ", E, 1), ("what ", D, 1), ("you ", D, 1), ("are", C, 2)],
    [("Up ", G, 1), ("a", G, 1), ("bove ", F, 1), ("the ", F, 1), ("world ", E, 1), ("so ", E, 1), ("high", D, 2)],
    [("Like ", G, 1), ("a ", G, 1), ("dia", F, 1), ("mond ", F, 1), ("in ", E, 1), ("the ", E, 1), ("sky", D, 2)],
    [("Twin", C, 1), ("kle ", C, 1), ("twin", G, 1), ("kle ", G, 1), ("lit", A, 1), ("tle ", A, 1), ("star", G, 2)],
    [("How ", F, 1), ("I ", F, 1), ("won", E, 1), ("der ", E, 1), ("what ", D, 1), ("you ", D, 1), ("are", C, 2)],
]
CHORDS = [[C, G, F, C, F, C, G, C], [F, C, G, C, F, C, G, C], [C, F, C, G, C, F, C, G], [C, F, C, G, C, F, C, G],
          [C, G, F, C, F, C, G, C], [F, C, G, C, F, C, G, C]]   # one chord root per half note

def hz(m): return 440.0 * 2 ** ((m - 69) / 12)

def build(out_dir):
    song = Path(out_dir) / 'Traditional - Twinkle Twinkle Little Star'; song.mkdir(parents=True, exist_ok=True)
    txt = ['#TITLE:Twinkle Twinkle Little Star', '#ARTIST:Traditional', '#MP3:song.wav', f'#BPM:{BPM}', f'#GAP:{GAP}', '#LANGUAGE:English', '#GENRE:Demo']
    beat = 0; notes = []
    for li, line in enumerate(LINES):
        for text, midi, q in line:
            length = q * 8
            txt.append(f': {beat} {length - 1} {midi - 60} {text}')
            notes.append((beat, length, midi)); beat += length
        if li + 1 < len(LINES): txt.append(f'- {beat}')
    txt.append('E')
    (song / 'song.txt').write_text('\r\n'.join(txt) + '\r\n', encoding='utf-8')
    ms_per_beat = 15000 / BPM
    total = int((GAP + beat * ms_per_beat + 1500) / 1000 * RATE)
    buf = [0.0] * total
    for start, length, midi in notes:                       # lead: soft square-ish voice with an envelope
        s0 = int((GAP + start * ms_per_beat) / 1000 * RATE); n = int(length * ms_per_beat / 1000 * RATE * 0.92); f = hz(midi + 12)
        for i in range(n):
            env = min(1, i / 400) * (1 - i / n) ** 0.6
            t = i / RATE
            buf[s0 + i] += 0.30 * env * (math.sin(2 * math.pi * f * t) + 0.35 * math.sin(4 * math.pi * f * t) + 0.15 * math.sin(6 * math.pi * f * t))
    half = 8 * ms_per_beat / 1000                            # pad: root + fifth per quarter note, plus a little kick on each beat
    for li, roots in enumerate(CHORDS):
        for k, root in enumerate(roots):
            s0 = int((GAP / 1000 + (li * 8 + k) * half) * RATE); n = int(half * RATE)
            for i in range(n):
                t = i / RATE; env = 0.6 + 0.4 * math.exp(-t * 3)
                buf[s0 + i] += 0.10 * env * (math.sin(2 * math.pi * hz(root - 12) * t) + 0.7 * math.sin(2 * math.pi * hz(root - 5) * t))
            for kick in (0, n // 2):
                for i in range(int(0.12 * RATE)):
                    t = i / RATE; buf[s0 + kick + i] += 0.35 * math.exp(-t * 30) * math.sin(2 * math.pi * (110 - 300 * t) * t)
    peak = max(abs(x) for x in buf) or 1
    with wave.open(str(song / 'song.wav'), 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE)
        w.writeframes(b''.join(struct.pack('<h', int(x / peak * 26000)) for x in buf))
    # MP3 when an encoder is available: keeps .wav off the stick (the factory USB
    # media scan has choked on non-music files before) and is ~10x smaller.
    ffmpeg = os.environ.get('FFMPEG') or shutil.which('ffmpeg') or r'C:\Program Files\ImageMagick-7.1.0-Q16-HDRI\ffmpeg.exe'
    audio = 'song.wav'
    if ffmpeg and Path(ffmpeg).exists():
        r = subprocess.run([ffmpeg, '-hide_banner', '-loglevel', 'error', '-y', '-i', str(song / 'song.wav'), '-codec:a', 'libmp3lame', '-b:a', '96k', str(song / 'song.mp3')])
        if r.returncode == 0: (song / 'song.wav').unlink(); audio = 'song.mp3'
    txt[2] = '#MP3:' + audio
    (song / 'song.txt').write_bytes(('\r\n'.join(txt) + '\r\n').encode('utf-8'))
    return song

if __name__ == '__main__':
    print(build(sys.argv[1] if len(sys.argv) > 1 else 'build/usb/Karaoke'))
