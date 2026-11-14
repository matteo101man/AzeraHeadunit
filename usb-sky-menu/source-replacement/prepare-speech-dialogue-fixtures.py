"""Exact extra grammar copy paths for the disposable native VDE probe."""
from pathlib import Path
import hashlib,json
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
factory=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK'
ppl=json.loads((HERE.parent/'GMarket-replacement-v1-candidate/speech-ppl-fixtures.json').read_text())
exclude=set(ppl['files'])|{'data/enu/speechpak/cnc/utf8lew2config.bin','data/enu/speechpak/cnc/utf8leprompts.bin','data/enu/speechpak/vad/spawords.dcb'}
exclude={n.lower() for n in exclude}
paths=sorted(p for p in (factory/'data/ENU/speechpak').rglob('*') if p.is_file() and p.relative_to(factory).as_posix().lower() not in exclude)
def wide(s):return '(const unsigned short*)L'+json.dumps(s)
relative=[p.relative_to(factory).as_posix() for p in paths]
header='/* Generated emulator-only extra grammar paths. */\n'
header+=f'#define GM_DIALOGUE_FIXTURE_COUNT {len(paths)}u\n'
for name,prefix in (('sources','\\DiskB\\grammar\\'),('destinations','\\DiskA\\Application\\ASR\\Nuance\\SpeechPAK\\')):
 header+='static const unsigned short*const gm_dialogue_'+name+'[]={\n'+',\n'.join(wide(prefix+n.replace('/','\\')) for n in relative)+'};\n'
(HERE/'speech-dialogue-fixtures.h').write_text(header)
report={'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'headerSHA256':hashlib.sha256((HERE/'speech-dialogue-fixtures.h').read_bytes()).hexdigest(),
 'files':{n:{'sha256':hashlib.sha256(p.read_bytes()).hexdigest(),'bytes':p.stat().st_size} for n,p in zip(relative,paths)}}
(HERE.parent/'GMarket-replacement-v1-candidate/speech-dialogue-fixtures.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'files':len(paths),'bytes':sum(p.stat().st_size for p in paths)},indent=2))
