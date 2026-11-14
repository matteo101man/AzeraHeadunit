"""Drive the original CE firmware through the emulator's virtual peripherals."""
from pathlib import Path
import importlib.util, threading, time, uuid

ROOT=Path(__file__).resolve().parents[2]
TOOLS=ROOT/'analysis/emulator-tools'
HOST=TOOLS/'cerf-source/build/Release/Win32'
spec=importlib.util.spec_from_file_location('azera_boot',TOOLS/'test_azera_boot.py')
boot=importlib.util.module_from_spec(spec)
spec.loader.exec_module(boot)

class NativePreview:
    def __init__(self):
        self.lock=threading.RLock()
        self.thread=None
        self.cancel=threading.Event()
        self.control=None
        self.started=0
        self.sequence=0
        self.error=None
        self.report=None
        self.mode="firmware"
        self.image=HOST/'devices/azera-test/live_state.png'
        self.log=HOST/'azera-boot.log'

    def running(self):
        return self.thread is not None and self.thread.is_alive()

    def status(self):
        with self.lock:
            # The shared framebuffer may be replaced by an independent boot
            # test after this preview stops. Only stream our live session.
            fresh=self.running() and self.image.exists() and self.image.stat().st_mtime>=self.started
            return dict(running=self.running(),elapsed=round(time.time()-self.started,1) if self.started else 0,
                        imageReady=bool(self.started and fresh),error=self.error,
                        mode=self.mode,screenWidth=800,screenHeight=480,
                        verifiedScreens=['Radio','Sound','Clock Setting','Caution / Agree'] if self.mode=='firmware' else ['Animated sky menu'],navigationVerified=False,
                        simulatedCarHardware=self.mode=='firmware',readonlyMaps=self.mode=='firmware',
                        nativePcmHostMirror=True,
                        report=self.report)

    def start(self,mode="firmware"):
        if mode not in ("firmware","homebrew"): raise ValueError("Unknown native preview mode")
        with self.lock:
            if self.running():
                if mode!=self.mode: raise ValueError("Stop the current preview before changing modes")
                return self.status()
            # Avoid sharing the device checkout with a separate running boot test.
            import psutil
            for process in psutil.process_iter(['name','exe']):
                if (process.info['name'] or '').lower()=='cerf.exe':
                    try:
                        if Path(process.info['exe']).resolve()==(HOST/'cerf.exe').resolve():
                            raise ValueError('Close the other Azera emulator run before starting this preview')
                    except (TypeError,OSError): pass
            self.cancel=threading.Event()
            self.mode=mode
            self.started=time.time();self.sequence=0;self.error=None;self.report=None
            self.control=TOOLS/f'azera-interactive-control-{uuid.uuid4().hex}.txt'
            self.control.write_text('')
            self.thread=threading.Thread(target=self._run,daemon=True)
            self.thread.start()
            if self.mode=="firmware": threading.Thread(target=self._initial_radio,args=(self.cancel,),daemon=True).start()
            return self.status()

    def _run(self):
        try:
            safe=ROOT/'usb-sky-menu'/'AzeraSafeMenu-v1'
            preview=ROOT/'usb-sky-menu'/'source-safe-scene'/'preview'
            candidate=ROOT/'usb-sky-menu'/'AzeraSkyMenu-v10'
            if not (candidate/'MatMessage.dll').is_file():candidate=ROOT/'usb-sky-menu'/'AzeraSkyMenu-v9'
            if not (candidate/'MatMessage.dll').is_file():candidate=ROOT/'usb-sky-menu'/'AzeraSkyMenu-v8'
            if not (candidate/'MatMessage.dll').is_file():candidate=ROOT/'usb-sky-menu'/'AzeraSkyMenu-v7'
            if not (candidate/'MatMessage.dll').is_file():candidate=ROOT/'usb-sky-menu'/'AzeraSkyMenu-v6'
            if not (candidate/'MatMessage.dll').is_file():candidate=ROOT/'usb-sky-menu'/'AzeraSkyMenu-v5'
            if not (candidate/'MatMessage.dll').is_file():candidate=ROOT/'usb-sky-menu'/'AzeraSkyMenu-v4'
            if self.mode=='firmware' and (safe/'AzeraScene.dll').is_file():candidate=safe
            if self.mode=='homebrew' and (preview/'AzeraSkyMenu.exe').is_file():candidate=preview
            current=ROOT/'usb-sky-menu/source-local/preview'
            if self.mode=='homebrew' and (current/'AzeraSkyMenu.exe').is_file() and (current/'AzeraScene.dll').is_file():candidate=current
            self.report=boot.run(tag='interactive-'+self.mode,guest_additions=True,application=True,seconds=600,
                startup='homebrew' if self.mode=='homebrew' else 'controller-plugin',
                readonly_maps=self.mode=='firmware',micom_preview=self.mode=='firmware',control_path=self.control,
                cancel_event=self.cancel,pcm_preview=True,
                homebrew_folder=candidate if (candidate/'MatMessage.dll').is_file() or (candidate/'AzeraSkyMenu.exe').is_file() else None,
                ce_helper=(ROOT/'usb-ce-access/AzeraCEAccess-v1/AzeraDesktop.exe') if self.mode=='firmware' and candidate.name=='AzeraSkyMenu-v10' else None)
        except Exception as exc: self.error=str(exc)

    def _initial_radio(self,cancel):
        if not cancel.wait(65) and cancel is self.cancel and self.running():
            try: self.command('RADIO')
            except Exception as exc: self.error=str(exc)

    def stop(self):
        self.cancel.set()
        if self.thread: self.thread.join(timeout=7)
        return self.status()

    def command(self,action,x=None,y=None):
        with self.lock:
            if not self.running(): raise ValueError('Start the firmware preview first')
            if action not in ('RADIO','NAVI','CLOCK','PENDOWN','PENUP'): raise ValueError('Unknown emulated input')
            if self.mode=='homebrew' and action in ('RADIO','NAVI','CLOCK'): raise ValueError('Use the native app touch buttons in homebrew mode')
            if action.startswith('PEN'):
                if type(x) is not int or type(y) is not int or not (0<=x<800 and 0<=y<480):
                    raise ValueError('Touch coordinates must be within the 800 × 480 screen')
            self.sequence+=1
            seq=self.sequence
            line=f'{seq} {action}'
            if action.startswith('PEN'): line+=f' {x} {y}'
            pending=self.control.with_suffix('.pending')
            pending.write_text(line+'\n');pending.replace(self.control)
            # Await the peripheral's acknowledgement before a subsequent pen-up
            # overwrites the mailbox. This is input delivery, not OEM success.
            marker=f'Azera emulated input sequence={seq} action={action}'
            deadline=time.monotonic()+5
            while time.monotonic()<deadline and self.running():
                if self.log.exists() and marker in self.log.read_text(errors='replace')[-100000:]:
                    return dict(delivered=True,sequence=seq)
                self.cancel.wait(.05)
            raise ValueError('Emulated input has not been acknowledged yet')

    def tap(self,x,y):
        with self.lock:
            self.command('PENDOWN',x,y)
            # Give the slower emulated CE input thread time to observe pen
            # down, including during a first-pose cache warmup.
            self.cancel.wait(.5)
            return self.command('PENUP',x,y)

preview=NativePreview()
