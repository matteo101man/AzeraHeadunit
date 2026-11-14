"""Derive exact factory result keys from matched canonical QDC rows."""
from pathlib import Path
import hashlib,json,re
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];OUT=HERE.parent/'GMarket-replacement-v1-candidate'
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
factory=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/QuickDialogueCreatorData.c'
assert digest(factory)=='24aca870ea02037b7cb0937d9b10a62501a111c7cacf6783a68ceb81a6657236'
partition_path=OUT/'speech-flow-partition.json';partition=json.loads(partition_path.read_text())
assert partition['factorySHA256']==digest(factory) and partition['producerSHA256']==digest(HERE/'prepare-speech-flow.py')
rows=[];lines=['/* Factory matched-row result slot keys. Generated; navigation has no keys. */','static const GM_SLOT_KEYS gm_slot_keys[] = {']
for row in partition['rows']:
 keys=[];m=re.fullmatch(r'>s([0-9]?)\.(.+)<',row['event'])
 if row['allowed'] and m:
  count=int(m[1] or '0')+1;assert count<=2
  keys=['s.'+m[2]]+['s'+str(i)+'.'+m[2] for i in range(1,count)]
 assert all(len(k)<64 for k in keys)
 rows.append({'index':row['index'],'keys':keys})
 lines.append('{'+str(len(keys))+','+','.join(json.dumps(k) for k in keys+['']*(2-len(keys)))+'},')
lines.append('};');header=HERE/'runtime/speech-slot-keys.h';header.write_text('\n'.join(lines)+'\n')
report={'factorySHA256':digest(factory),'partitionSHA256':digest(partition_path),'producerSHA256':digest(Path(__file__)),'headerSHA256':digest(header),'rows':rows,'slottedRows':sum(bool(r['keys']) for r in rows)}
(OUT/'speech-slot-keys-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({'slottedRows':report['slottedRows']}))
