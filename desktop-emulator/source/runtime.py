"""Execute homebrew ARM DLL instructions, providing a deliberately small CE API layer.

This runs actual app machine code, not the CE kernel or OEM hardware drivers.
All file operations stay inside an in-memory virtual DiskB; nothing is installed.
Unsupported APIs stop explicitly instead of silently returning success.
"""
from pathlib import Path
import sys, struct, json, importlib.util
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT/'analysis'/'collector-tools'))
import pefile
from unicorn import UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE
from unicorn.arm_const import *
spec = importlib.util.spec_from_file_location('collector_emulation', ROOT/'usb-collector/source/validate.py')
base = importlib.util.module_from_spec(spec)
spec.loader.exec_module(base)

class Runtime(base.Device):
    def __init__(self, dll):
        super().__init__(0x200000, 'normal', dll)
        self.classes = {}
        self.windows = {}
        self.nextwin = 1000
        self.calls = []
        self.painttexts = {}
        self.activepaint = None
        pe = pefile.PE(str(dll))
        symbol = next(s for s in pe.DIRECTORY_ENTRY_EXPORT.symbols if s.name == b'MatM_WndProc')
        self.callback = self.base + symbol.address
        pe.close()
        self.shims[0x50fff0] = 'return'
        self.shims[0x50ffe0] = 'osGetMainFrameWnd'
        self.u.hook_add(UC_HOOK_MEM_READ|UC_HOOK_MEM_WRITE, self.aligned)
        self.call(self.entry, self.base, 1, 0)
        self.u.mem_write(0x71e000, struct.pack('<7I', 42, 0xf, 0, 0, 123, 0, 0))
        self.call(self.callback, 0x71e000)

    def aligned(self, u, access, addr, size, value, data):
        if size in (2, 4, 8) and addr % min(size, 4):
            raise RuntimeError(f'Unaligned ARM access at {addr:#x}, size {size}')

    def hook(self, u, addr, size, data):
        name = self.shims[addr]
        a = [u.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)]
        sp = u.reg_read(UC_ARM_REG_SP)
        ret = 1
        self.calls.append(name)
        if name == 'return':
            u.emu_stop()
            return
        elif name == 'GetModuleHandleW':
            ret = 11 if self.wide(a[0]) == 'osapi.dll' else 0
        elif name == 'GetProcAddressW':
            ret = 0x50ffe0 if a[0] == 11 and self.wide(a[1]) == 'osGetMainFrameWnd' else 0
        elif name == 'osGetMainFrameWnd': ret = 42
        elif name in ('IsWindow', 'IsWindowVisible'): ret = int(a[0] == 42 or a[0] in self.windows)
        elif name == 'GetWindowThreadProcessId':
            self.put(a[1], 111); ret = 10
        elif name == 'GetParent': ret = self.windows.get(a[0], {}).get('parent', 0)
        elif name == 'GetClientRect':
            w, h = (800, 480) if a[0] == 42 else self.windows[a[0]]['rect'][2:]
            u.mem_write(a[1], struct.pack('<4i', 0, 0, w, h))
        elif name == 'RegisterClassW':
            fields = self.words(a[0], 10)
            self.classes[self.wide(fields[9])] = fields[1]
        elif name == 'CreateWindowExW':
            extra = self.words(sp, 8)
            self.nextwin += 1
            ret = self.nextwin
            self.windows[ret] = {'hwnd': ret, 'class': self.wide(a[1]),
                'title': self.wide(a[2]), 'style': a[3], 'rect': list(extra[:4]),
                'parent': extra[4], 'id': extra[5]}
        elif name == 'DefWindowProcW': ret = 0
        elif name == 'DestroyWindow':
            def destroy(h):
                for child in list(self.windows):
                    if self.windows[child]['parent'] == h: destroy(child)
                self.windows.pop(h, None)
                self.painttexts.pop(h, None)
            destroy(a[0])
        elif name == 'SetWindowPos':
            if not self.words(sp, 3)[2] & 2:
                self.windows[a[0]]['rect'][:2] = a[2:4]
        elif name == 'BeginPaint':
            self.activepaint = a[0]; self.painttexts[a[0]] = []; ret = 77
        elif name == 'EndPaint': self.activepaint = None
        elif name == 'SetBkMode': pass
        elif name == 'DrawTextW':
            self.painttexts[self.activepaint].append({'text': self.wide(a[1]),
                'rect': list(self.words(a[3], 4)), 'flags': self.words(sp, 1)[0]})
        elif name == 'CreateFileW':
            path = self.wide(a[0])
            if not path.startswith('\\DiskB\\Azera-menu-runtime-') or a[1] != 0x40000000 or self.words(sp,1)[0] != 1:
                raise RuntimeError('App requested an unsupported file operation: '+path)
            if path in self.files: self.error = 80; ret = 0xffffffff
            else: self.files[path] = b''; ret = self.handle(['write', path, 0])
        elif name == 'WriteFile':
            self.files[self.handles[a[0]][1]] += bytes(u.mem_read(a[1], a[2]))
            self.put(a[3], a[2])
        elif name == 'FlushFileBuffers': pass
        elif name == 'CloseHandle': self.handles.pop(a[0])
        elif name == 'GetLastError': ret = self.error
        else: raise RuntimeError('Unsupported Windows CE API: '+name)
        u.reg_write(UC_ARM_REG_R0, ret & 0xffffffff)
        u.reg_write(UC_ARM_REG_PC, u.reg_read(UC_ARM_REG_LR))

    def call(self, address, *args):
        self.u.reg_write(UC_ARM_REG_SP, 0x71f000)
        self.u.reg_write(UC_ARM_REG_LR, 0x50fff0)
        for register, value in zip((UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3), args):
            self.u.reg_write(register, value)
        self.u.emu_start(address, 0, count=3000000)
        if self.u.reg_read(UC_ARM_REG_PC) != 0x50fff0:
            raise RuntimeError('ARM callback exceeded its instruction limit')
        return self.u.reg_read(UC_ARM_REG_R0)

    def click(self, hwnd):
        window = self.windows.get(hwnd)
        if window is None: raise ValueError('Window no longer exists')
        if window['class'] == 'BUTTON':
            parent = self.windows[window['parent']]
            self.call(self.classes[parent['class']], parent['hwnd'], 0x111, window['id'], hwnd)
        elif window['class'] in self.classes:
            self.call(self.classes[window['class']], hwnd, 0x202, 0, 0)
        return self.snapshot()

    def snapshot(self):
        for hwnd, window in list(self.windows.items()):
            if window['class'] == 'AzeraMenuAppButton':
                self.call(self.classes[window['class']], hwnd, 0xf, 0, 0)
        return {'windows': list(self.windows.values()), 'paint': self.painttexts,
                'apiCalls': len(self.calls), 'virtualLog': '\n'.join(
                    value.decode('utf-16', errors='replace') for path, value in self.files.items()
                    if path.startswith('\\DiskB\\Azera-menu-runtime-')),
                'method': 'Actual ARM DLL instructions; simulated CE window, drawing and file APIs'}
