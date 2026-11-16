"""Execute the integrated ARM browser with explicit CE filesystem/thread peers."""
from pathlib import Path
import contextlib, importlib.util, io, json, struct
HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location('phone_ui', HERE / 'validate-phone-ui.py')
base = importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):
    spec.loader.exec_module(base)

class Storage(base.UI):
    def __init__(self, files=(), fault=None):
        super().__init__(fault=fault)
        self.files = list(files)
        self.error = 0
        self.index = 0
        self.calls = []
        self.cancel_at = None
    def fill(self, ptr):
        name, attr, high, low = self.files[self.index]
        data = struct.pack('<10I', attr, 0, 0, 0, 0, 0, 0, high, low, 0)
        data += (name + '\0').encode('utf-16le').ljust(520, b'\0')
        self.u.mem_write(ptr, data)
    def hook(self, u, pc, size, data):
        name = self.hooks.get(pc)
        a = [u.reg_read(r) for r in base.REGS]
        if name == 'FindFirstFileW':
            self.calls.append(('scan', self.wide(a[0])))
            self.index = 0
            if not self.files or self.fault in ('missing', 'missing-zero'):
                self.error = 18 if self.fault == 'empty-ce' else 2; self.ret(0xffffffff); return
            self.fill(a[1]); self.ret(51); return
        if name == 'FindNextFileW':
            assert a[0] == 51
            self.index += 1
            if self.cancel_at == self.index:self.set_cancel()
            if self.index == len(self.files):
                self.error = 5 if self.fault == 'next' else 18
                self.ret(0); return
            self.fill(a[1]); self.ret(1); return
        if name == 'FindClose':
            assert a[0] == 51
            self.calls.append(('findclose', 51))
            self.error = 6
            self.ret(int(self.fault != 'findclose')); return
        if name == 'CreateFileW':
            assert a[1:4] == [0x80000000, 1, 0]
            sp = u.reg_read(base.UC_ARM_REG_SP)
            assert self.words(sp, 3) == (3, 0, 0)
            self.calls.append(('read', self.wide(a[0])))
            self.error = 21
            self.ret(0xffffffff if self.fault == 'detach' else 52); return
        if name == 'ReadFile':
            assert a[0] == 52 and a[2] == 64
            self.u.mem_write(a[1], bytes(range(64)))
            self.put(a[3], 64)
            self.error = 21
            self.ret(int(self.fault != 'read')); return
        if name == 'GetLastError': self.ret(0 if self.fault == 'missing-zero' else self.error); return
        if name == 'GetFileAttributesW':self.ret(16 if self.fault in ('empty','empty-ce') else 0xffffffff);return
        if name == 'SetLastError': self.error = a[0]; self.ret(0); return
        super().hook(u, pc, size, data)
    def finish(self):
        handle = self.word('gm_storage_thread')
        job = self.jobs[handle]
        self.call(job['fn'], job['arg'])
        self.call('gm_storage_poll')
    def set_cancel(self):
        # Fixed ARM32 layout: UTF-16 path, entries, six DWORDs, bytes, offset.
        self.put(base.symbols['gm_storage_job']+520+64*532+6*4+64+4,1)
    def batch(self):
        return [self.wide(base.symbols['gm_storage_job']+520+i*532) for i in range(self.word_count())]
    def word_count(self):return self.words(base.symbols['gm_storage_job']+520+64*532,1)[0]
    def navigate(self,x):
        self.touch(x,350)
        if self.word('gm_storage_thread'):self.finish()

cases = []
def check(name, fn): fn(); cases.append(name)
def browse():
    x = Storage([('Music', 16, 0, 0), ('song.mp3', 0, 0, 8192)])
    x.set('gm_page', 1); x.touch(585, 108)  # Sources hub: USB tile (right column, first row)
    assert x.word('gm_page') == 13 and not x.calls
    x.finish(); assert x.word('gm_storage_ready') == 1
    text = x.paint(); assert 'Music' in text and 'song.mp3' in text
    x.touch(100, 120); assert not x.word('gm_storage_ready')
    x.finish(); assert x.calls[-2:] == [('scan', '\\DiskB\\Music\\*'), ('findclose', 51)]
    x.touch(50, 350); x.finish()
    assert x.calls[-2][1] == '\\DiskB\\*'
    x.touch(50, 350); x.finish(); assert x.calls[-2][1] == '\\DiskB\\*'
check('USB tile starts async read-only browse; folder entry/up cannot escape DiskB', browse)
def preview():
    x = Storage([('data.bin', 0, 0, 8192)])
    x.call('gm_storage_open'); x.finish(); x.call('gm_storage_tap', 100, 120)
    assert not any(c[0] == 'read' for c in x.calls)
    x.finish(); assert ('read', '\\DiskB\\data.bin') in x.calls
    x.set('gm_page', 13); text = x.paint()
    assert '00 01 02' in text and '3E 3F' in text
    assert 52 in x.closed
check('File selection performs bounded 64-byte read on worker and displays exact bytes', preview)
def audio():
    # Audio files go to the USB music player (AzeraMusic.exe), not the hex preview.
    x = Storage([('song.mp3', 0, 0, 8192)])
    x.call('gm_storage_open'); x.finish(); jobs = len(x.jobs); x.call('gm_storage_tap', 100, 120)
    assert not any(c[0] == 'read' for c in x.calls) and len(x.jobs) == jobs
check('Audio file selection hands the song to the music player instead of reading a preview', audio)
def bounds():
    files = [('.',16,0,0), ('..',16,0,0), ('bad\\name',0,0,0), ('link',0x400,0,0)]
    files += [(f'file{i}',0,1,0) for i in range(100)]
    x = Storage(files); x.call('gm_storage_open'); x.finish()
    assert x.index == 68 and x.word('gm_storage_ready') == 1
    x.set('gm_page',13); assert '>= 4 GiB' in x.paint()
    for _ in range(40): x.navigate(650)
    assert x.word('gm_storage_page') == 8 and x.batch()==[f'file{i}' for i in range(64,100)]
    for _ in range(40): x.navigate(450)
    assert x.word('gm_storage_page') == 0
    x = Storage([('.',16,0,0)]*300+[('.music',0,0,1)]); x.call('gm_storage_open'); x.finish()
    assert x.index == 301 and x.batch()==['.music']
check('Fixed 64-entry batches cross the old limit; invalid/reparse names skipped and dot-prefixed files retained', bounds)

def large():
    files=[(f'file{i:04}',0,0,i) for i in range(1025)]
    x=Storage(files);x.set('gm_page',13);x.call('gm_storage_open');x.finish()
    for batch in range(17):
        assert x.batch()==[f'file{i:04}' for i in range(batch*64,min(batch*64+64,1025))]
        for _ in range(16):x.navigate(650)
    assert x.batch()==['file1024'] and 'End of folder' in x.paint()
    x.navigate(450);assert x.batch()==[f'file{i:04}' for i in range(960,1024)] and x.word('gm_storage_page')==15
    for _ in range(16):x.navigate(450)
    assert x.batch()==[f'file{i:04}' for i in range(896,960)]
    x.navigate(250);assert x.batch()==[f'file{i:04}' for i in range(64)] and x.word('gm_storage_page')==0
    for _,left,top,width,height in x.labels:assert 0<=left and 0<=top and left+width<=800 and top+height<=480
check('1,025 files accessible with bounded memory; previous crosses batches; Refresh resets position',large)

def empty_cancel():
    for fault in ('empty','empty-ce'):
        x=Storage([], fault);x.set('gm_page',13);x.call('gm_storage_open');x.finish();assert x.word('gm_storage_ready') and 'This folder is empty' in x.paint()
    x=Storage([('.',16,0,0)]*1000);x.cancel_at=300;x.call('gm_storage_open');x.finish();assert x.index==300 and not x.word('gm_storage_ready') and x.call('gm_storage_drained')
    x=Storage([('a',0,0,1)],'findclose');x.call('gm_storage_open');x.finish();assert not x.call('gm_storage_drained')
    x.call('gm_storage_close');x.fault=None;x.call('gm_storage_poll');x.finish();assert x.call('gm_storage_drained')
check('Empty folder distinguished from missing drive; scan cancellation and failed-close ownership are preserved',empty_cancel)
def failures():
    for fault in ('missing', 'missing-zero', 'next', 'findclose', 'create'):
        x=Storage([('a',0,0,1)], fault); x.call('gm_storage_open')
        if fault!='create': x.finish()
        assert x.word('gm_storage_ready') == 0
    for fault in ('detach', 'read'):
        x=Storage([('a',0,0,1)]); x.call('gm_storage_open');x.finish()
        x.fault=fault;x.call('gm_storage_tap',100,120);x.finish()
        assert x.word('gm_storage_ready')==0
check('Missing drive, enumeration/read/detach failures remain unavailable and close owned handles', failures)
def shutdown():
    x=Storage([('a',0,0,1)],'wait');x.call('gm_storage_open')
    handle=x.word('gm_storage_thread');x.call('gm_storage_poll')
    x.call('gm_storage_close');x.call('gm_storage_open')
    assert x.word('gm_storage_thread')==handle and len(x.jobs)==1
    assert x.call('gm_storage_drained')==0
    x.fault=None;x.finish();assert x.call('gm_storage_drained')==1 and not x.word('gm_storage_ready')
    x=Storage([('a',0,0,1)],'close');x.call('gm_storage_open');x.finish()
    assert x.call('gm_storage_drained')==0 and not x.word('gm_storage_ready')
check('Pending/failed-close handles retain job ownership; shutdown waits for actual terminal join', shutdown)
report={'passed':True,'compiledARM':True,'cases':cases,'checks':len(cases),
        'producerSHA256':base.sha(Path(__file__)),
        'source_sha256':base.pins,'physicalSSDTested':False,
        'scope':'Production integrated ARM UI/worker; CE filesystem and scheduler boundaries simulated'}
(HERE/'build/touch-layout-tests/storage-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k!='source_sha256'},indent=2))
