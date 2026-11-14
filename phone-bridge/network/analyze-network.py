"""Read-only ROM input -> isolated Ghidra CE network corpus, with unwind seeds."""
from pathlib import Path
import hashlib,json,os,shutil,struct,subprocess,sys,time
ROOT=Path(__file__).resolve().parents[2];HERE=Path(__file__).resolve().parent/'re'
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
BASE=ROOT/'analysis/bluetooth-re'
tool=BASE/'tools/ghidra_12.1.4_PUBLIC/support/analyzeHeadless.bat'
assert tool.is_file()
for folder in ['seeds','inputs','scripts','projects','logs']: (HERE/folder).mkdir(parents=True,exist_ok=True)
for name in ['SeedCeFunctions.java','ExportCeCorpus.java']:shutil.copyfile(BASE/name,HERE/'scripts'/name)
maps=json.loads((BASE/'ordinal-maps.json').read_text())
(HERE/'ordinal-maps.json').write_text(json.dumps(maps))
env=os.environ.copy();env['JAVA_HOME']=r'C:\Program Files\Microsoft\jdk-21.0.12.101-hotspot';env['GHIDRA_HEADLESS_MAXMEM']='2G'
records=[]
for name in sys.argv[1:] or ['ppp.dll','unimodem.dll','asyncmac.dll']:
    assert name in ['ppp.dll','unimodem.dll','asyncmac.dll']
    path=ROOT/'analysis/firmware/os-extracted/fs/Windows'/name
    pe=pefile.PE(str(path));base=pe.OPTIONAL_HEADER.ImageBase;seeds=[];imports=[]
    for s in pe.sections:
        if s.Name.rstrip(b'\0')!=b'.pdata':continue
        data=s.get_data()[:s.Misc_VirtualSize]
        for i in range(0,len(data)-7,8):
            start,packed=struct.unpack_from('<II',data,i);width=4 if packed&(1<<30) else 2
            valid=any(t.Characteristics&0x20000000 and base+t.VirtualAddress<=(start&~1)<base+t.VirtualAddress+t.Misc_VirtualSize for t in pe.sections)
            if start:seeds.append(dict(address=hex(start&~1),packed=hex(packed),length=((packed>>8)&0x3fffff)*width,thumb=width==2,in_executable_section=valid))
    for dll in getattr(pe,'DIRECTORY_ENTRY_IMPORT',[]):
        for e in dll.imports:
            imports.append(dict(iat=hex(e.address),name=e.name.decode() if e.name else maps.get(dll.dll.decode().lower(),{}).get(str(e.ordinal))))
    (HERE/'seeds'/f'{name}.json').write_text(json.dumps(seeds))
    (HERE/'inputs'/f'{name}.json').write_text(json.dumps(dict(imports=imports,sha256=hashlib.sha256(path.read_bytes()).hexdigest(),path=str(path))))
    command=[str(tool),str(HERE/'projects'),'AzeraNetwork','-import',str(path),'-overwrite','-scriptPath',str(HERE/'scripts'),
        '-preScript','SeedCeFunctions.java',str(HERE),'-postScript','ExportCeCorpus.java',str(HERE),'-max-cpu','3','-analysisTimeoutPerFile','240']
    log=HERE/'logs'/f'{name}.log';start=time.time();print('Analyzing',name,flush=True)
    with log.open('w',encoding='utf-8') as out:result=subprocess.run(command,env=env,stdout=out,stderr=subprocess.STDOUT)
    records.append(dict(module=name,exitCode=result.returncode,seconds=round(time.time()-start,2),log=str(log),command=command))
    (HERE/'run-validation.json').write_text(json.dumps(records,indent=2))
    if result.returncode or not (HERE/'corpus'/name/'coverage.json').exists():raise SystemExit('Analysis failed: '+str(log))
    print('Exported',name,flush=True)
