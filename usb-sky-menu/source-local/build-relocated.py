"""Build copies for redirected startup; originals are never modified."""
from pathlib import Path
import hashlib,json,struct,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
OUT=HERE.parent/'GMarket-v2-candidate/RelocatedBluetooth';OUT.mkdir(exist_ok=True)
files={};patches=[]
def patch(source,old,new,name):
    original=source.read_bytes();a=old.encode('utf-16le')+bytes(2);b=new.encode('utf-16le')+bytes(2)
    assert len(b)<=len(a) and original.count(a)==1
    offset=original.index(a);data=bytearray(original);data[offset:offset+len(a)]=b+bytes(len(a)-len(b))
    patches.append({'file':name,'sourceSHA256':hashlib.sha256(original).hexdigest(),'offset':offset,'before':old,'after':new})
    files[name]=bytes(data);return data
data=patch(ROOT/'analysis/firmware/os-extracted/fs/Windows/AutoStartUp.exe',r'\DiskA\Application\UComH_New.EXE',r'\DiskA3\GMarketBT\UComH_New.exe','AutoStartUp.exe')
pe=pefile.PE(data=data);offset=pe.get_offset_from_rva(0x1eb4)
assert struct.unpack('<I',data[offset:offset+4])[0]>>24==0xeb
data[offset:offset+4]=bytes.fromhex('0000a0e1');files['AutoStartUp.exe']=bytes(data)
patches.append({'file':'AutoStartUp.exe','offset':offset,'patch':'skip factory .up handoff in relocated copy only'})
patch(ROOT/'My Device/DiskA/application/BT/HGaPcomH.exe','./DiskA/application/BT/btNeoP.exe','/DiskA3/GMarketBT/btNeoP.exe','HGaPcomH.exe')
files['UComH_New.exe']=(ROOT/'My Device/DiskA/application/UComH_New.exe').read_bytes()
config=(ROOT/'My Device/DiskA/application/systemCfg.xml').read_bytes();needle=b'\\DiskA\\Application\\Bt\\HGaPcomH.exe'
assert config.count(needle)==1
files['systemCfg.xml']=config.replace(needle,b'\\DiskA3\\GMarketBT\\HGaPcomH.exe')
for name in ('btNeoP.exe','ABH.dll'):files[name]=(ROOT/'analysis/prototypes/bt-owner-bridge/candidate'/name).read_bytes()
for name in ('BTDB.dll','sqlite.dll'):files[name]=(ROOT/'My Device/DiskA/application/BT'/name).read_bytes()
for name in ('osapi.dll','ewclass.dll','hmi.dll','gfile.dll','zlibce600.dll','lpngce.dll'):files[name]=(ROOT/'My Device/DiskA/Shared'/name).read_bytes()
header='/* Hash-gated copies for the redirected startup chain. */\n';rows=[]
for index,(name,data) in enumerate(files.items()):
    (OUT/name).write_bytes(data)
    header+=f'static const unsigned char gm_relocated_{index}[] __attribute__((aligned(8)))={{'+','.join(map(str,data))+'};\n'
    rows.append(f'{{L("{name}"),gm_relocated_{index},sizeof gm_relocated_{index}}}')
header+='static const GMFile gm_relocated_files[]={'+','.join(rows)+'};\n'
header+='static const unsigned char gm_factory_config[] __attribute__((aligned(8)))={'+','.join(map(str,config))+'};\n'
(HERE/'relocated-payload.h').write_text(header)
(OUT/'build-validation.json').write_text(json.dumps({'passed':True,'patches':patches,'controllerConfigUsesModuleDirectory':{'function':'UComH_New 0x19878','getModuleFileNameCall':'0x198B8'},'files':[{'name':name,'bytes':len(data),'sha256':hashlib.sha256(data).hexdigest()} for name,data in files.items()],'physicalBootTested':False},indent=2)+'\n')
print('Prepared relocated startup chain:',len(files),'files')
