"""Build scoped setup helper for explicit installation; never installs it."""
from pathlib import Path
HERE=Path(__file__).resolve().parent;CE=HERE/'ce';ROOT=HERE.parents[1]
code=(HERE.parent/'ce/build-ce.py').read_text().replace('HERE=Path(__file__).resolve().parent',f'HERE=Path({str(CE)!r})').replace('ROOT=HERE.parents[1]',f'ROOT=Path({str(ROOT)!r})')
code=code.replace("OUT=HERE.parent/'dist'",f"OUT=Path({str(HERE/'dist/setup')!r})")
code=code.replace("(HERE/'ce_abi.h').read_text()",f"Path({str(HERE.parent/'ce/ce_abi.h')!r}).read_text()")
start=code.index('for source,output,entry,exports in [');end=code.index(']:',start)+2
code=code[:start]+"for source,output,entry,exports in [('setup.c','AzeraNetworkSetup.dll','DllEntry',['AZS_Init','AZS_Deinit','AZS_Open','AZS_Close','AZS_IOControl']),('setup-ui.c','AzeraNetworkSetup.exe','NetworkSetupEntry',[])]:"+code[end:]
exec(compile(code,str(CE/'setup-packer.py'),'exec'),{'__file__':str(HERE/'build-setup.py')})
