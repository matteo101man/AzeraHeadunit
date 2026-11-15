"""Explicitly started paired PC desktop/file client (Windows, PySide6).
Install the pinned UI dependency on D:; no privileged service or firewall edits.
"""
from pathlib import Path
import argparse, os, queue, socket, struct, sys, tempfile, threading, time
UI=Path(os.environ.get('AZERA_PC_UI','D:/AzeraEmulators/pc-ui'))
if UI.is_dir():sys.path.insert(0,str(UI))
from PySide6.QtCore import Qt, QThread, Signal, QTimer, QMimeData, QUrl
from PySide6.QtGui import QImage, QPixmap, QDrag
from PySide6.QtWidgets import QApplication, QMainWindow, QWidget, QVBoxLayout, QHBoxLayout, QPushButton, QLabel, QLineEdit, QTreeWidget, QTreeWidgetItem, QFileDialog, QProgressBar, QMessageBox
from channel import Channel
from client import Client

class Worker(QThread):
    event=Signal(str,object)
    def __init__(self,key,address,port):
        super().__init__();self.key,self.address,self.port=key,address,port
        self.commands=queue.Queue(maxsize=128);self.stopping=threading.Event();self.cancelled=threading.Event();self.client=None
    def submit(self,name,*args):
        try:self.commands.put_nowait((name,args))
        except queue.Full:self.stopping.set();self.event.emit('error','Input queue full; disconnecting to release held input.')
    def run(self):
        sock=None
        try:
            with socket.socket() as listener:
                listener.bind((self.address,self.port));listener.listen(1);listener.settimeout(.3)
                self.event.emit('status',f'Waiting for CE at {self.address}:{self.port}. Start AzeraPC.exe on the headunit.')
                while not self.stopping.is_set():
                    try:sock,peer=listener.accept();break
                    except socket.timeout:continue
                else:return
                if sock is not None:
                    self.client=Client(Channel(sock,self.key));self.event.emit('connected',peer[0]);last=0
                    while not self.stopping.is_set():
                        try:name,args=self.commands.get(timeout=.05)
                        except queue.Empty:name,args='',()
                        if name:
                            try:
                                if name in ('upload','download','drag'):
                                    self.cancelled.clear();self.event.emit('busy',True)
                                    progress=lambda n,total:self.event.emit('progress',(n,total))
                                    if name=='upload':self.client.upload(*args,progress,self.cancelled.is_set)
                                    else:self.client.download(*args,progress,self.cancelled.is_set)
                                    self.event.emit('transferred',(name,args))
                                else:
                                    value=getattr(self.client,name)(*args)
                                    if name=='list':self.event.emit('listing',(args[0],value))
                            except (OSError,ValueError) as e:
                                self.event.emit('error',str(e))
                                if not self.client.channel.ready:raise
                            finally:
                                if name in ('upload','download','drag'):self.event.emit('busy',False)
                        if time.monotonic()-last>=1:
                            self.event.emit('frame',self.client.capture());last=time.monotonic()
        except Exception as e:self.event.emit('error',str(e))
        finally:
            if self.client:
                try:self.client.close()
                except Exception as error:self.event.emit('error','Session cleanup: '+str(error));self.client.channel.close()
            if sock is not None:sock.close()
            self.event.emit('stopped',None)

class Screen(QLabel):
    input=Signal(str,object)
    def __init__(self):
        super().__init__('CE desktop will appear after pairing.');self.setAlignment(Qt.AlignmentFlag.AlignCenter)
        self.setFocusPolicy(Qt.FocusPolicy.StrongFocus);self.setMinimumSize(400,240);self.dimensions=(0,0);self.image=None
    def frame(self,value):
        w,h,pixels=value;self.dimensions=(w,h)
        self.image=QImage(pixels,w,h,w*2,QImage.Format.Format_RGB16).copy();self.refresh()
    def refresh(self):
        if self.image:self.setPixmap(QPixmap.fromImage(self.image).scaled(self.size(),Qt.AspectRatioMode.KeepAspectRatio,Qt.TransformationMode.FastTransformation))
    def resizeEvent(self,e):super().resizeEvent(e);self.refresh()
    def point(self,e):
        w,h=self.dimensions
        if not w or not h:return None
        scale=min(self.width()/w,self.height()/h);x=(e.position().x()-(self.width()-w*scale)/2)/scale;y=(e.position().y()-(self.height()-h*scale)/2)/scale
        return (int(x),int(y)) if 0<=x<w and 0<=y<h else None
    def mousePressEvent(self,e):
        self.setFocus();p=self.point(e)
        if p and e.button() in (Qt.MouseButton.LeftButton,Qt.MouseButton.RightButton):self.input.emit('pointer',(1 if e.button()==Qt.MouseButton.LeftButton else 3,*p))
    def mouseReleaseEvent(self,e):
        p=self.point(e)
        if p and e.button() in (Qt.MouseButton.LeftButton,Qt.MouseButton.RightButton):self.input.emit('pointer',(2 if e.button()==Qt.MouseButton.LeftButton else 4,*p))
        elif not p:self.input.emit('release',())
    def mouseMoveEvent(self,e):
        p=self.point(e)
        if p and e.buttons():self.input.emit('pointer',(0,*p))
    def keyPressEvent(self,e):
        if not e.isAutoRepeat() and 0<e.nativeVirtualKey()<256:self.input.emit('key',(True,e.nativeVirtualKey()));e.accept()
    def keyReleaseEvent(self,e):
        if not e.isAutoRepeat() and 0<e.nativeVirtualKey()<256:self.input.emit('key',(False,e.nativeVirtualKey()));e.accept()
    def focusOutEvent(self,e):self.input.emit('release',());super().focusOutEvent(e)

class Files(QTreeWidget):
    dropped=Signal(object);dragRequested=Signal(object)
    def __init__(self):
        super().__init__();self.setHeaderLabels(['CE file / folder','Bytes']);self.setAcceptDrops(True);self.setDragEnabled(True)
    def dragEnterEvent(self,e):
        if e.mimeData().hasUrls():e.acceptProposedAction()
    def dragMoveEvent(self,e):
        if e.mimeData().hasUrls():e.acceptProposedAction()
    def dropEvent(self,e):
        paths=[u.toLocalFile() for u in e.mimeData().urls() if u.isLocalFile()]
        if paths:self.dropped.emit(paths);e.acceptProposedAction()
    def startDrag(self,_):
        selected=self.currentItem()
        if selected and not selected.data(0,Qt.ItemDataRole.UserRole)['directory']:self.dragRequested.emit(selected.data(0,Qt.ItemDataRole.UserRole))

class Window(QMainWindow):
    def __init__(self,key,address,port):
        super().__init__();self.setWindowTitle('Azera PC maintenance');self.resize(1000,850);self.worker=Worker(key,address,port)
        self.worker.event.connect(self.handle_event);self.path='\\';self.busy=False;self.connected=False;self.drag_active=False
        root=QWidget();self.setCentralWidget(root);layout=QVBoxLayout(root)
        self.status=QLabel('Ready. No connection opened.');layout.addWidget(self.status)
        buttons=QHBoxLayout();layout.addLayout(buttons)
        for text,callback in [('Start listening',self.start),('Disconnect',self.stop),('Release held keys',lambda:self.command('release'))]:
            button=QPushButton(text);button.clicked.connect(callback);buttons.addWidget(button)
        self.screen=Screen();self.screen.input.connect(lambda name,args:self.command(name,*args));layout.addWidget(self.screen,2)
        row=QHBoxLayout();layout.addLayout(row);self.address=QLineEdit('\\');row.addWidget(self.address)
        for text,callback in [('Open folder',self.refresh),('Parent',self.parent_folder),('Upload file',self.upload_dialog),('Download',self.download_dialog),('Prepare drag out',self.prepare_drag),('Cancel transfer',lambda:self.worker.cancelled.set())]:
            b=QPushButton(text);b.clicked.connect(callback);row.addWidget(b)
        self.files=Files();self.files.dropped.connect(self.upload_paths);self.files.dragRequested.connect(self.prepare_drag);self.files.itemDoubleClicked.connect(self.open_item);layout.addWidget(self.files,1)
        self.progress=QProgressBar();layout.addWidget(self.progress)
        scratch=Path('D:/AzeraEmulators/pc-drag') if os.name=='nt' else Path(tempfile.gettempdir())/'azera-pc-drag';scratch.mkdir(parents=True,exist_ok=True)
        self.scratch=tempfile.TemporaryDirectory(prefix='session-',dir=scratch)
        QApplication.instance().applicationStateChanged.connect(lambda state:self.command('release') if state!=Qt.ApplicationState.ApplicationActive else None)
    def start(self):
        if not self.worker.isRunning() and not self.worker.stopping.is_set():self.worker.start()
    def stop(self):self.worker.cancelled.set();self.worker.stopping.set();self.status.setText('Disconnecting and releasing remote input…')
    def command(self,name,*args):
        if self.connected and (not self.busy or name=='release'):self.worker.submit(name,*args)
    def refresh(self):self.command('list',self.address.text())
    def parent_folder(self):
        self.address.setText(self.path.rstrip('\\').rsplit('\\',1)[0] or '\\');self.refresh()
    def open_item(self,item,_):
        row=item.data(0,Qt.ItemDataRole.UserRole)
        if row['directory']:self.address.setText(self.remote(row['name']));self.refresh()
    def remote(self,name):return self.path.rstrip('\\')+'\\'+name
    def upload_dialog(self):
        paths,_=QFileDialog.getOpenFileNames(self,'Choose files to upload');self.upload_paths(paths)
    def upload_paths(self,paths):
        if self.busy:return
        for p in paths:
            if Path(p).is_file():self.command('upload',p,self.remote(Path(p).name))
            else:self.status.setText('Drop individual files; recursive folder upload is not enabled.')
    def current_file(self):
        item=self.files.currentItem();return item.data(0,Qt.ItemDataRole.UserRole) if item else None
    def download_dialog(self):
        row=self.current_file()
        if not row or row['directory']:return
        directory=QFileDialog.getExistingDirectory(self,'Download into folder (existing files are preserved)')
        if directory:self.command('download',self.remote(row['name']),str(Path(directory)/row['name']),row['size'])
    def prepare_drag(self,row=None):
        if not isinstance(row,dict):row=self.current_file()
        if not row or row['directory'] or self.busy:return
        folder=Path(self.scratch.name)/str(time.time_ns());folder.mkdir()
        self.command('drag',self.remote(row['name']),str(folder/row['name']),row['size'])
    def handle_event(self,name,value):
        if name=='status':self.status.setText(value)
        elif name=='connected':self.connected=True;self.status.setText('Authenticated CE session from '+value);self.refresh()
        elif name=='frame':self.screen.frame(value)
        elif name=='listing':
            self.path,rows=value;self.address.setText(self.path);self.files.clear()
            for row in rows:
                item=QTreeWidgetItem([row['name']+(' /' if row['directory'] else ''),'' if row['directory'] else str(row['size'])]);item.setData(0,Qt.ItemDataRole.UserRole,row);self.files.addTopLevelItem(item)
        elif name=='busy':self.busy=value
        elif name=='progress':
            n,total=value;self.progress.setValue(int(n*100/max(1,total)))
        elif name=='transferred':
            kind,args=value;self.status.setText('Transfer completed: '+str(args[1]))
            if kind=='drag':
                mime=QMimeData();mime.setUrls([QUrl.fromLocalFile(args[1])]);drag=QDrag(self.files);drag.setMimeData(mime);self.drag_active=True
                try:drag.exec(Qt.DropAction.CopyAction)
                finally:self.drag_active=False
            elif kind=='upload':self.worker.submit('list',self.path)
        elif name=='error':self.status.setText(value)
        elif name=='stopped':self.connected=False;self.status.setText('Session closed. Reopen this window to start a new session.')
    def closeEvent(self,e):
        if self.drag_active:e.ignore();return
        self.stop()
        if self.worker.isRunning():
            e.ignore();QTimer.singleShot(250,self.close);return
        self.scratch.cleanup();e.accept()

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--key-file',required=True);p.add_argument('--listen',default='127.0.0.1');p.add_argument('--port',type=int,default=38941);a=p.parse_args()
    key=Path(a.key_file).read_bytes()
    if len(key)!=32:raise SystemExit('Expected a random 32-byte PC pairing key')
    app=QApplication(sys.argv[:1]);window=Window(key,a.listen,a.port);window.show();sys.exit(app.exec())
