import urllib.request,json,time,hashlib,io
from pathlib import Path
from PIL import Image
base='http://127.0.0.1:8765'
def post(path,data):
    req=urllib.request.Request(base+path,json.dumps(data).encode(),{'Content-Type':'application/json'},method='POST')
    return json.loads(urllib.request.urlopen(req,timeout=10).read())
def screen():return urllib.request.urlopen(base+'/api/firmware/screen.png',timeout=10).read()
records=[]
for name,y in [('AM',72),('FM',154),('SAT',236),('MEDIA',318),('SETUP',400),('FM',154)]:
    down=post('/api/firmware/input',{'action':'PENDOWN','x':116,'y':y});time.sleep(.65);result=post('/api/firmware/input',{'action':'PENUP','x':116,'y':y});time.sleep(.65);raw=screen();im=Image.open(io.BytesIO(raw)).convert('RGB')
    pixel=im.getpixel((31,y));assert pixel[1]>220 and pixel[2]>220,(name,pixel)
    records.append({'selection':name,'nativeInput':result,'highlightPixel':pixel})
Path('desktop-emulator/azera-kk-final-preview.png').write_bytes(screen())
title=set();character=set();full=set()
for i in range(32):
    raw=screen();im=Image.open(io.BytesIO(raw)).convert('RGB');title.add(hashlib.sha256(im.crop((245,80,715,222)).tobytes()).hexdigest());character.add(hashlib.sha256(im.crop((465,230,610,425)).tobytes()).hexdigest());full.add(hashlib.sha256(raw).hexdigest());time.sleep(.07)
assert len(title)>1 and len(character)>1
report={'nativeWindowsCEFirmware':True,'actualArmExeSha256':hashlib.sha256(Path('usb-sky-menu/AzeraSkyMenu/AzeraSkyMenu.exe').read_bytes()).hexdigest(),'nativeTouchSelections':records,'sampleCount':32,'distinctNativeFrames':len(full),'distinctRadioCrops':len(title),'distinctCharacterCrops':len(character),'scene':'Native low-poly K.K. Slider with looping strum, elapsed-time RADIO animation, drifting clouds','physicalHeadunitTested':False,'audibleSoundVerified':False,'finalSelected':'FM'}
Path('usb-sky-menu/kk-native-firmware-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
