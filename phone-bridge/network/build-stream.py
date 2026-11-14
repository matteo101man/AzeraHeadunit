"""Reuse the ROM-checked CE packer for an isolated network stream prototype."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
code=(HERE.parent/'ce/build-ce.py').read_text()
code=code.replace('HERE=Path(__file__).resolve().parent',f'HERE=Path({str(HERE)!r})')
code=code.replace("OUT=HERE.parent/'dist'","OUT=HERE/'dist'")
start=code.index('for source,output,entry,exports in [')
end=code.index(']:',start)+2
exports=['AZN_Init','AZN_Deinit','AZN_Open','AZN_Close','AZN_Read','AZN_Write','AZN_Seek','AZN_IOControl','AZN_PowerUp','AZN_PowerDown']
code=code[:start]+"for source,output,entry,exports in [('stream.c','AzeraNetStream.dll','DllEntry',"+repr(exports)+")]:"+code[end:]
exec(compile(code,str(HERE/'packer.py'),'exec'),{'__file__':str(HERE/'build-stream.py')})
