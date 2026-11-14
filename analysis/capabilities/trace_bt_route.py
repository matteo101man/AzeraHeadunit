"""Read-only slices, direct call references and pointer tables in original dumps."""
from pathlib import Path
import argparse,sys,struct
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
p=argparse.ArgumentParser();p.add_argument('binary');p.add_argument('kind',choices=['slice','calls','table']);p.add_argument('address',type=lambda x:int(x,16));p.add_argument('end',nargs='?',type=lambda x:int(x,16));args=p.parse_args()
dump=ROOT/'analysis'/f'{args.binary}.arm.txt'
if args.kind=='table':
    original=next((ROOT/'My Device').rglob(args.binary));pe=pefile.PE(str(original));base=pe.OPTIONAL_HEADER.ImageBase
    data=pe.get_data(args.address-base,args.end or 0x100)
    for i in range(0,len(data)-3,4):print(f'{args.address+i:08x}: {struct.unpack_from("<I",data,i)[0]:08x}')
else:
    lines=dump.read_text(encoding='utf-8').splitlines()
    if args.kind=='slice':
        for line in lines:
            if args.address<=int(line[:8],16)<(args.end or args.address+0x100):print(line)
    else:
        for line in lines:
            if line.split(';')[0].rstrip().endswith(f'#0x{args.address:x}'):print(line)
