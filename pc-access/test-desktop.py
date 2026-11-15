"""PC UI/TCP acceptance using an explicitly synthetic CE peer.
Native files/GDI/input are covered separately by test-native-session.py.
"""
from pathlib import Path
import json,os,secrets,socket,struct,sys,tempfile,threading,time
os.environ['QT_QPA_PLATFORM']='offscreen'
sys.path.insert(0,'D:/AzeraEmulators/pc-ui')
from PySide6.QtCore import Qt,QMimeData,QPointF,QUrl
from PySide6.QtGui import QDropEvent
from PySide6.QtWidgets import QApplication
import desktop
from channel import Channel
ROOT=Path(__file__).resolve().parent;OUT=ROOT/'build/desktop';OUT.mkdir(parents=True,exist_ok=True)
key=secrets.token_bytes(32);reserve=socket.socket();reserve.bind(('127.0.0.1',0));port=reserve.getsockname()[1];reserve.close()
files={'from-ce.bin':bytes((i*13+5)%256 for i in range(70001))};upload=None;calls=[];failures=[]
def name(raw):return raw.decode('utf-16le').rstrip('\0').split('\\')[-1]
def peer():
 global upload
 try:
  with socket.socket() as sock:
   end=time.monotonic()+20
   while True:
    try:sock.connect(('127.0.0.1',port));break
    except ConnectionRefusedError:
     if time.monotonic()>end:raise
     time.sleep(.05)
   channel=Channel(sock,key,pc=False)
   while True:
    raw=channel.receive();op,seq=struct.unpack_from('<II',raw);body=raw[8:];data=b'';status=0;calls.append(op)
    if op==1:
     rows=[]
     for filename,content in files.items():rows.append(struct.pack('<III',0,0,len(content))+(filename+'\0').encode('utf-16le').ljust(520,b'\0'))
     skip=struct.unpack_from('<I',body)[0];page=rows[skip:skip+32];data=struct.pack('<II',len(page),int(skip+32<len(rows)))+b''.join(page)
    elif op==2:
     offset,cap=struct.unpack_from('<QI',body);data=files[name(body[12:])][offset:offset+cap]
    elif op==3:
     size,token=struct.unpack_from('<QI',body);filename=name(body[12:])
     if filename in files:status=3
     else:upload=[filename,size,token,bytearray()]
    elif op==4:
     token=struct.unpack_from('<I',body)[0];assert upload and upload[2]==token;upload[3].extend(body[4:])
    elif op==5:
     assert upload and len(upload[3])==upload[1];files[upload[0]]=bytes(upload[3]);upload=None
    elif op==6:upload=None
    elif op==7:data=struct.pack('<III',800,480,800*480*2)
    elif op==8:
     offset,cap=struct.unpack('<II',body);data=(b'\x1f\x00'*(800*480))[offset:offset+cap]
    elif op in (9,10,11):pass
    else:raise AssertionError(op)
    channel.send(struct.pack('<IIII',op|0x80000000,seq,status,0)+data)
    if op==11:break
 except Exception as e:failures.append(repr(e))
app=QApplication([]);window=desktop.Window(key,'127.0.0.1',port);errors=[];window.worker.event.connect(lambda n,v: errors.append(v) if n=='error' else None);window.show();window.start();thread=threading.Thread(target=peer,daemon=True);thread.start()
def until(predicate,seconds=20):
 end=time.monotonic()+seconds
 while time.monotonic()<end:
  app.processEvents()
  if predicate():return
  time.sleep(.01)
 raise TimeoutError(window.status.text())
until(lambda:window.files.topLevelItemCount()==1 and window.screen.image is not None)
source=OUT/'drop-from-pc.bin';source.write_bytes(bytes((i*31+7)%256 for i in range(120101)))
mime=QMimeData();mime.setUrls([QUrl.fromLocalFile(str(source.resolve()))]);event=QDropEvent(QPointF(20,20),Qt.DropAction.CopyAction,mime,Qt.MouseButton.LeftButton,Qt.KeyboardModifier.NoModifier)
window.files.dropEvent(event);assert event.isAccepted()
until(lambda:'drop-from-pc.bin' in files and not window.busy and window.files.topLevelItemCount()==2)
assert files['drop-from-pc.bin']==source.read_bytes()
target=OUT/('download-'+secrets.token_hex(4)+'.bin');window.command('download','\\from-ce.bin',str(target),len(files['from-ce.bin']))
until(lambda:target.exists() and not window.busy);assert target.read_bytes()==files['from-ce.bin']
prepared=[]
class Drag:
 def __init__(self,_):pass
 def setMimeData(self,m):prepared.extend(u.toLocalFile() for u in m.urls())
 def exec(self,_):return Qt.DropAction.CopyAction
desktop.QDrag=Drag
row=next(window.files.topLevelItem(i) for i in range(2) if window.files.topLevelItem(i).data(0,Qt.ItemDataRole.UserRole)['name']=='from-ce.bin')
window.files.setCurrentItem(row);window.prepare_drag();until(lambda:bool(prepared) and not window.busy)
assert Path(prepared[0]).read_bytes()==files['from-ce.bin']
window.command('key',True,65);window.command('key',False,65);window.command('pointer',1,200,100);window.command('pointer',2,200,100);window.command('release')
until(lambda:calls.count(9)>=4 and 10 in calls)
window.grab().save(str(OUT/'pc-interface.png'))
window.stop();until(lambda:not window.worker.isRunning());thread.join(5);app.processEvents();assert not failures and not thread.is_alive() and 11 in calls,(failures,calls[-8:],errors,window.status.text())
window.close();app.processEvents()
report=dict(passed=True,realTCP=True,mutualAuthentication=True,syntheticPeer=True,uploadDropEventTested=True,dragOutFileAndMimePrepared=True,nativeOSDragGestureTested=False,uploadedBytes=len(files['drop-from-pc.bin']),downloadedBytes=len(files['from-ce.bin']),desktopRGB565Rendered=True,remoteInputCommandsTested=True,physicalHIDTested=False,failures=failures)
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
