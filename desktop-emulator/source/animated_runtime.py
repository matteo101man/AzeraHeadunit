"""Run the prototype ARM DLL; record its CE GDI drawing for the browser canvas.

The host delivers virtual WM_TIMER messages. Coordinates, animation, selection
and every drawing command are produced by actual ARM callbacks, not JavaScript.
Fonts and rasterization remain browser approximations; no CE kernel is involved.
"""
import struct
import copy
from runtime import Runtime
from unicorn.arm_const import UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP, UC_ARM_REG_PC, UC_ARM_REG_LR
from animated_build import DLL, build

def signed(value):
    return value if value < 0x80000000 else value - 0x100000000

def color(value):
    return '#%02x%02x%02x' % (value & 255, (value >> 8) & 255, (value >> 16) & 255)

class AnimatedRuntime(Runtime):
    def __init__(self):
        self.objects = {
            1: {'kind': 'brush', 'color': '#ffffff'},
            2: {'kind': 'pen', 'color': '#000000', 'width': 1},
            3: {'kind': 'font', 'height': 18, 'weight': 400, 'face': 'Tahoma'},
            4: {'kind': 'bitmap', 'width': 1, 'height': 1},
        }
        self.dcs = {77: self.dc()}
        self.next_object = 0x600000
        self.timers = {}
        self.frames = 0
        self.clock_ms = 1000
        self.audio_events = []
        self.commands = []
        self.api_total = 0
        self.pending_destroy = []
        self.depth = 0
        super().__init__(DLL if DLL.exists() else build())
        home = next(w for w in self.windows.values() if w['class'] == 'AzeraMenuAppButton')
        self.click(home['hwnd'])
        self.paint()

    @staticmethod
    def dc():
        return {'brush': 1, 'pen': 2, 'font': 3, 'bitmap': 4, 'text': '#000000', 'commands': []}

    def allocate(self, object):
        self.next_object += 1
        self.objects[self.next_object] = object
        return self.next_object

    def call(self, address, *args):
        self.depth += 1
        try:
            result = super().call(address, *args)
        finally:
            self.depth -= 1
        if not self.depth:
            while self.pending_destroy:
                callback, hwnd = self.pending_destroy.pop(0)
                self.call(callback, hwnd, 2, 0, 0)
        return result

    def hook(self, u, addr, size, data):
        self.api_total += 1
        name = self.shims[addr]
        a = [u.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)]
        sp = u.reg_read(UC_ARM_REG_SP)
        ret = 1
        if name == 'GetWindowTextW':
            title=self.windows.get(a[0],{}).get('title','Hyundai main frame' if a[0]==42 else '')
            title=title[:max(0,a[2]-1)];self.outwide(a[1],title);ret=len(title)
        elif name == 'GetForegroundWindow':
            ret=getattr(self,'foreground',42)
        elif name == 'GetWindow':
            if a[1]==0: ret=next((h for h,w in self.windows.items() if w.get('parent')==a[0]),0)
            elif a[1]==2:
                siblings=[h for h,w in self.windows.items() if w.get('parent')==self.windows.get(a[0],{}).get('parent')]
                ret=siblings[siblings.index(a[0])+1] if a[0] in siblings and siblings.index(a[0])+1<len(siblings) else 0
            else:raise RuntimeError('Unsupported GetWindow relationship')
        elif name == 'ShowWindow' and a[0] in self.windows:
            ret=int(self.windows[a[0]].get('visible',True))
            self.windows[a[0]]['visible']=a[1]!=0
        elif name == 'IsWindowVisible' and a[0] in self.windows:
            ret=int(self.windows[a[0]].get('visible',True))
        elif name == 'GetWindowThreadProcessId' and a[0] in self.windows:
            self.put(a[1],self.windows[a[0]].get('pid',111));ret=10
        elif name == 'CreateSolidBrush':
            ret = self.allocate({'kind': 'brush', 'color': color(a[0])})
        elif name == 'CreatePen':
            if a[0] != 0: raise RuntimeError('Only solid GDI pens supported')
            ret = self.allocate({'kind': 'pen', 'width': a[1], 'color': color(a[2])})
        elif name == 'CreateFontIndirectW':
            raw = bytes(u.mem_read(a[0], 92))
            height, width, angle, orientation, weight = struct.unpack('<5i', raw[:20])
            if width or angle or orientation: raise RuntimeError('Rotated/fixed-width GDI fonts are not implemented')
            ret = self.allocate({'kind': 'font', 'height': abs(height), 'weight': weight,
                'face': raw[28:].decode('utf-16-le').split('\0')[0]})
        elif name == 'CreateCompatibleDC':
            ret = self.allocate({'kind': 'dc'})
            self.dcs[ret] = self.dc()
        elif name == 'CreateCompatibleBitmap':
            ret = self.allocate({'kind': 'bitmap', 'width': a[1], 'height': a[2]})
        elif name == 'SelectObject':
            kind = self.objects[a[1]]['kind']
            if kind not in ('brush', 'pen', 'font', 'bitmap'): raise RuntimeError('Invalid GDI selection')
            ret = self.dcs[a[0]][kind]
            self.dcs[a[0]][kind] = a[1]
        elif name == 'DeleteObject':
            if any(a[0] in (dc[k] for k in ('brush', 'pen', 'font', 'bitmap')) for dc in self.dcs.values()):
                raise RuntimeError('App deleted a selected GDI object')
            if a[0] <= 4: raise RuntimeError('App deleted a stock GDI object')
            self.objects.pop(a[0])
        elif name == 'DeleteDC':
            self.dcs.pop(a[0]); self.objects.pop(a[0])
        elif name == 'FillRect':
            bounds=self.words(a[1],4)
            if bounds[0]==0 and bounds[1]==0:self.dcs[a[0]]['commands'].clear()
            self.dcs[a[0]]['commands'].append({'kind': 'Rectangle',
                'rect': [signed(x) for x in self.words(a[1], 4)],
                'fill': self.objects[a[2]]['color'], 'stroke': self.objects[a[2]]['color'], 'lineWidth': 0})
        elif name in ('Rectangle', 'RoundRect', 'Ellipse', 'Polygon'):
            dc = self.dcs[a[0]]
            command = {'kind': name, 'fill': self.objects[dc['brush']]['color'],
                'stroke': self.objects[dc['pen']]['color'], 'lineWidth': self.objects[dc['pen']]['width']}
            if name == 'Polygon':
                values = struct.unpack('<'+'i'*a[2]*2, bytes(u.mem_read(a[1], a[2]*8)))
                command['points'] = [list(values[i:i+2]) for i in range(0, len(values), 2)]
            else:
                extra = self.words(sp, 3 if name == 'RoundRect' else 1)
                command['rect'] = [signed(x) for x in a[1:4]+list(extra[:1])]
                if name == 'RoundRect': command['ellipse'] = extra[1:3]
            dc['commands'].append(command)
        elif name == 'SetTextColor':
            dc = self.dcs[a[0]]
            old = dc['text']; dc['text'] = color(a[1])
            ret = int(old[1:3], 16) | int(old[3:5], 16) << 8 | int(old[5:7], 16) << 16
        elif name == 'DrawTextW' and a[0] != 77:
            dc = self.dcs[a[0]]
            dc['commands'].append({'kind': 'text', 'text': self.wide(a[1]),
                'rect': [signed(x) for x in self.words(a[3], 4)], 'flags': self.words(sp, 1)[0],
                'color': dc['text'], 'font': self.objects[dc['font']].copy()})
        elif name == 'BitBlt':
            width = a[3]
            height, source, sx, sy, rop = self.words(sp, 5)
            if rop != 0x00cc0020: raise RuntimeError('Only SRCCOPY blits are supported')
            commands = []
            for original in self.dcs[source]['commands']:
                c = copy.deepcopy(original)
                if 'rect' in c:
                    r=c['rect']
                    if r[2] <= sx or r[0] >= sx+width or r[3] <= sy or r[1] >= sy+height: continue
                    c['rect']=[r[0]+signed(a[1])-sx,r[1]+signed(a[2])-sy,r[2]+signed(a[1])-sx,r[3]+signed(a[2])-sy]
                if 'points' in c:
                    c['points']=[[x+signed(a[1])-sx,y+signed(a[2])-sy] for x,y in c['points']]
                commands.append(c)
            if a[0] == 77: self.commands=commands
            elif width == 800 and height == 480: self.dcs[a[0]]['commands']=commands
            else: self.dcs[a[0]]['commands'].extend(commands)
        elif name == 'PlaySoundW':
            if not hasattr(self,'audio_events'): self.audio_events=[]
            if not a[0]: self.audio_events.append({'stop':True})
            else:
                header=bytes(u.mem_read(a[0],44))
                assert header[:4]==b'RIFF' and header[8:12]==b'WAVE' and header[36:40]==b'data'
                fmt=struct.unpack('<HHIIHH',header[20:36]);assert fmt==(1,1,8000,8000,1,8)
                n=struct.unpack('<I',header[40:44])[0];assert n==960 and a[1]==0 and a[2]==7
                pcm=bytes(u.mem_read(a[0]+44,n));assert max(pcm)>128 and min(pcm)<128
                self.audio_events.append({'stop':False,'data':header+pcm,'flags':a[2]})
        elif name == 'GetTickCount':
            ret=self.clock_ms
        elif name == 'SetTimer':
            if a[3]: raise RuntimeError('Timer procedure callbacks are not implemented')
            self.timers[(a[0], a[1])] = a[2]; ret = a[1]
        elif name == 'KillTimer':
            self.timers.pop((a[0], a[1]), None)
        elif name == 'InvalidateRect':
            if a[1]: raise RuntimeError('Partial invalidation is not implemented')
        else:
            if name == 'BeginPaint' and self.windows.get(a[0], {}).get('class') == 'AzeraMenuAppWindow':
                pass # Cached bitmap drawing persists across paint messages.
            if name == 'DestroyWindow':
                window = self.windows.get(a[0])
                if window and window['class'] == 'AzeraMenuAppWindow':
                    self.pending_destroy.append((self.classes[window['class']], a[0]))
            return super().hook(u, addr, size, data)
        self.calls.append(name)
        u.reg_write(UC_ARM_REG_R0, ret & 0xffffffff)
        u.reg_write(UC_ARM_REG_PC, u.reg_read(UC_ARM_REG_LR))

    def window(self):
        return next((w for w in self.windows.values() if w['class'] == 'AzeraMenuAppWindow'), None)

    def paint(self):
        window = self.window()
        if window: self.call(self.classes[window['class']], window['hwnd'], 0xf, 0, 0)
        # A live animation must not retain every API call indefinitely.
        if len(self.calls) > 2048: self.calls[:] = self.calls[-512:]

    def advance(self, ticks=1):
        if type(ticks) != int or not 1 <= ticks <= 8: raise ValueError('Use 1 to 8 timer ticks')
        for _ in range(ticks):
            self.clock_ms += 40
            for (hwnd, timer), _interval in list(self.timers.items()):
                w = self.windows.get(hwnd)
                if w: self.call(self.classes[w['class']], hwnd, 0x113, timer, 0)
            self.frames += 1
        self.paint()
        return self.scene_snapshot()

    def touch(self, x, y):
        if type(x) != int or type(y) != int or not 0 <= x < 800 or not 0 <= y < 480:
            raise ValueError('Touch must be inside the 800 x 480 screen')
        w = self.window()
        if w: self.call(self.classes[w['class']], w['hwnd'], 0x202, 0, x | y << 16)
        self.paint()
        return self.scene_snapshot()

    def scene_snapshot(self):
        glow = next((c for c in self.commands if c.get('fill') == '#b3fbfa'), None)
        selected = round((glow['rect'][1]+8-40)/82) if glow else 1
        return {'commands': self.commands, 'frame': self.frames, 'open': self.window() is not None,
            'selected': selected,
            'timerMs': 40, 'liveGdiObjects': len(self.objects)-4, 'apiCalls': self.api_total,
            'method': 'Actual ARM WM_TIMER, touch and GDI paint callbacks; browser font/raster approximation',
            'deviceTested': False, 'actionsEnabled': False}
