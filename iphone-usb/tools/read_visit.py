"""List current-visit archives and flag older numbered files; reads only."""
import argparse,json,struct
from pathlib import Path
from read_mirror import decode
p=argparse.ArgumentParser();p.add_argument('folder',type=Path);a=p.parse_args()
magic,size,tick,device,last=struct.unpack('<5I',(a.folder/'AzeraIPhone-current-runs.bin').read_bytes())
if magic!=0x31565249 or size!=20:raise ValueError('Invalid visit manifest')
rows=[]
for file in sorted(a.folder.glob('AzeraIPhone-run-*-mirror.bin')):
 d=decode(file.read_bytes());identity=d['summary']['visit_identity'];generation=d['summary']['generation']
 current=identity=={'tick':tick,'device':device} and 1<=generation<=last
 rows.append({'mirror':file.name,'generation':generation,'current_visit':current,'transfer':file.name.replace('mirror.bin','transfers.bin'),'connect':d['summary']['usbmux_connect'] if current else None})
print(json.dumps({'visit_tick':tick,'visit_device':device,'last_generation':last,'archives':rows},indent=2))
