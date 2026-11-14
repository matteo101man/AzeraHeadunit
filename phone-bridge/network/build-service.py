"""Build the UI's asynchronous CE network lifecycle DLL without installing it."""
from pathlib import Path
HERE=Path(__file__).resolve().parent;CE=HERE/'ce';ROOT=HERE.parents[1]
code=(HERE.parent/'ce/build-ce.py').read_text()
code=code.replace('HERE=Path(__file__).resolve().parent',f'HERE=Path({str(CE)!r})').replace('ROOT=HERE.parents[1]',f'ROOT=Path({str(ROOT)!r})')
code=code.replace("OUT=HERE.parent/'dist'",f"OUT=Path({str(HERE/'dist/service')!r})")
code=code.replace("(HERE/'ce_abi.h').read_text()",f"Path({str(HERE.parent/'ce/ce_abi.h')!r}).read_text()")
start=code.index('for source,output,entry,exports in [');end=code.index(']:',start)+2
exports=['AzeraNetworkInit','AzeraNetworkRequest','AzeraNetworkSnapshot','AzeraNetworkClose','AzeraNetworkDrained']
code=code[:start]+"for source,output,entry,exports in [('service.c','AzeraNetwork.dll','DllEntry',"+repr(exports)+")]:"+code[end:]
exec(compile(code,str(CE/'service-packer.py'),'exec'),{'__file__':str(HERE/'build-service.py')})
