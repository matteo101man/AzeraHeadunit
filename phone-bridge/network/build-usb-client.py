"""Build a combined BLE/Wi-Fi/network CE USB client in an isolated output."""
from pathlib import Path
HERE=Path(__file__).resolve().parent;CE=HERE/'ce';ROOT=HERE.parents[1]
code=(HERE.parent/'ce/build-ce.py').read_text()
code=code.replace('HERE=Path(__file__).resolve().parent',f'HERE=Path({str(CE)!r})')
code=code.replace('ROOT=HERE.parents[1]',f'ROOT=Path({str(ROOT)!r})')
code=code.replace("OUT=HERE.parent/'dist'",f"OUT=Path({str(HERE/'dist/usb-client')!r})")
code=code.replace("(HERE/'ce_abi.h').read_text()",f"Path({str(HERE.parent/'ce/ce_abi.h')!r}).read_text()")
start=code.index('for source,output,entry,exports in [');end=code.index(']:',start)+2
code=code[:start]+"for source,output,entry,exports in [('driver.c','AzeraBridgeNet.dll','DllEntry',['USBDeviceAttach','AzeraNetworkState'])]:"+code[end:]
exec(compile(code,str(CE/'packer.py'),'exec'),{'__file__':str(HERE/'build-usb-client.py')})
