"""Recover ordered phoneme conversion data from the preserved factory image."""
from pathlib import Path
import hashlib,json,struct,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
source=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe'
pe=pefile.PE(str(source));base=pe.OPTIONAL_HEADER.ImageBase;data=pe.get_memory_mapped_image()
def string(address):
 offset=address-base
 assert 0<=offset<len(data)
 raw=data[offset:offset+128];end=raw.find(b'\0');assert end>=0
 return raw[:end]
def literal(raw):return '"'+''.join('\\%03o'%b for b in raw)+'"'
lines=['/* Recovered constant data, not callable factory code. */',
 'typedef struct {const char *from,*to;} GM_PHONEME_MAP;']
counts={}
for language,address in (('enu',0x58878),('frc',0x58aa8),('spm',0x59040)):
 pairs=[]
 for i in range(512):
  left,right=struct.unpack_from('<II',data,address-base+i*8)
  if left==0:break
  a,b=string(left),string(right);assert a
  pairs.append((a,b))
 else:raise AssertionError('Unterminated phoneme table')
 counts[language]=len(pairs)
 lines.append('static const GM_PHONEME_MAP gm_phoneme_'+language+'[]={')
 lines.extend('{'+literal(a)+','+literal(b)+'},' for a,b in pairs)
 lines.append('{0,0}};')
for name,address in (('prefix',0x548d8),('suffix',0x548d0)):
 lines.append('static const char gm_phoneme_'+name+'[]='+literal(string(address))+';')
header=HERE/'runtime/speech-tables.h';header.write_text('\n'.join(lines)+'\n')
report={'originalVoiceSHA256':hashlib.sha256(source.read_bytes()).hexdigest(),
 'tablesSHA256':hashlib.sha256(header.read_bytes()).hexdigest(),'entryCounts':counts,
 'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest()}
(HERE/'runtime/speech-tables-provenance.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
