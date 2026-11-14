"""Build disposable registration discovery helper, without installing it."""
from pathlib import Path
HERE=Path(__file__).resolve().parent;CE=HERE/'ce';ROOT=HERE.parents[1]
code=(HERE.parent/'ce/build-ce.py').read_text().replace('HERE=Path(__file__).resolve().parent',f'HERE=Path({str(CE)!r})').replace('ROOT=HERE.parents[1]',f'ROOT=Path({str(ROOT)!r})')
code=code.replace("OUT=HERE.parent/'dist'",f"OUT=Path({str(HERE/'dist/registration-probe')!r})")
code=code.replace("(HERE/'ce_abi.h').read_text()",f"Path({str(HERE.parent/'ce/ce_abi.h')!r}).read_text()")
code=code.replace("(HERE/source).read_text()",f"(HERE/source).read_text()+'\\n'+Path({str(HERE/'native-register-probe.c')!r}).read_text()")
start=code.index('for source,output,entry,exports in [');end=code.index(']:',start)+2
code=code[:start]+"for source,output,entry,exports in [('register-probe.c','AzeraRegisterProbe.dll','DllEntry',['AZS_Init','AZS_Deinit','AZS_Open','AZS_Close','AZS_IOControl'])]:"+code[end:]
exec(compile(code,str(CE/'registration-probe-packer.py'),'exec'),{'__file__':str(HERE/'build-register-probe.py')})
