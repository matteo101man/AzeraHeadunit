"""Small, address-specific corpus queries for resumable analysis."""
from pathlib import Path
import json,argparse
HERE=Path(__file__).resolve().parent
p=argparse.ArgumentParser();p.add_argument('binary');p.add_argument('operation',choices=['function','refs','search','coverage']);p.add_argument('value',nargs='?',default='');a=p.parse_args()
root=HERE/'corpus'/a.binary
if a.operation=='coverage':print((root/'coverage.json').read_text())
elif a.operation=='search':
 for f in (root/'functions').glob('*.c'):
  text=f.read_text()
  if a.value.lower() in text.lower():print(f.stem,text.splitlines()[0])
else:
 address=f'{int(a.value,16):08x}'
 if a.operation=='function':print((root/'functions'/f'{address}.c').read_text())
 else:print((root/'functions'/f'{address}.json').read_text())
