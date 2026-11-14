"""Reproducible synthetic speech ring stream; never uses the PC microphone."""
from pathlib import Path
import wave,struct,json,hashlib
HERE=Path(__file__).resolve().parent;OFF=HERE.parent/'nuance-offline'
def pcm(path):
    with wave.open(str(path),'rb') as w:
        assert (w.getnchannels(),w.getsampwidth(),w.getframerate())==(1,2,16000)
        raw=w.readframes(w.getnframes())
    return list(struct.unpack('<'+'h'*(len(raw)//2),raw))
files=[OFF/'fixtures/stop-music.wav',OFF/'jarvis.wav',OFF/'help.wav']
stop,wake,other=[pcm(p) for p in files]
samples=[0]*16000+stop+[0]*32000+wake+[0]*16000+stop+[0]*32000+other+[0]*112000
(HERE/'fixture-stream.h').write_text('static const short fixture_stream[]={\n'+','.join(map(str,samples))+'\n};\n',encoding='utf-8')
(HERE/'fixture-audio-validation.json').write_text(json.dumps(dict(order=['unarmed stop','Hey Jarvis','armed stop','unrelated help','silence'],rate=16000,samples=len(samples),files=[dict(path=str(p),sha256=hashlib.sha256(p.read_bytes()).hexdigest()) for p in files]),indent=2)+'\n')
