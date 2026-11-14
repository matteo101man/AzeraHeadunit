"""Small illustrated settings companions, drawn at 4x for clean CE alpha edges."""
from pathlib import Path
from PIL import Image, ImageDraw

OUT=Path(__file__).resolve().parent/'assets/aero-v2'
S=4
INK='#4875ab'; BLUE='#97cce2'; LIGHT='#d9f0f6'; CREAM='#fff9e0'; WHITE='#fffff7'

def make(name,draw):
    image=Image.new('RGBA',(128*S,128*S)); d=ImageDraw.Draw(image)
    def box(b,fill,outline=INK,width=3,radius=0):
        b=tuple(round(v*S) for v in b)
        if radius:d.rounded_rectangle(b,radius*S,fill,outline,width*S)
        else:d.ellipse(b,fill,outline,width*S)
    def line(points,fill=INK,width=3):
        d.line([(round(x*S),round(y*S)) for x,y in points],fill,width*S,joint='curve')
    def poly(points,fill,outline=INK,width=3):
        pts=[(round(x*S),round(y*S)) for x,y in points];d.polygon(pts,fill);d.line(pts+[pts[0]],outline,width*S,joint='curve')
    draw(box,line,poly)
    image.resize((128,128),Image.Resampling.LANCZOS).save(OUT/(name+'.png'))

def sound(b,l,p):
    p([(20,48),(43,48),(70,26),(70,102),(43,80),(20,80)],BLUE)
    p([(25,52),(44,52),(64,35),(64,59),(44,60),(25,60)],LIGHT,LIGHT,1)
    l([(31,54),(43,54),(60,40)],WHITE,3)
    for x,y in [(83,48),(95,35)]:
        l([(x,y),(x+8,64),(x,128-y)],INK,5)
        l([(x-1,y),(x+6,64),(x-1,128-y)],LIGHT,2)

def clock(b,l,p):
    b((18,18,110,110),BLUE);b((25,24,103,102),CREAM,WHITE,2)
    for x,y,xx,yy in [(64,31,64,37),(64,91,64,97),(32,64,38,64),(90,64,96,64)]:l([(x,y),(xx,yy)],BLUE,2)
    l([(64,40),(64,64),(80,75)],INK,3);b((61,61,67,67),INK,INK,1)
    l([(35,35),(43,29),(54,26)],WHITE,3)

def display(b,l,p):
    b((16,22,112,89),BLUE,radius=9);b((23,29,105,80),CREAM,WHITE,2,radius=4)
    l([(30,38),(57,38)],WHITE,4);l([(64,90),(64,100)],INK,6)
    b((42,101,86,109),BLUE,radius=3);l([(47,103),(79,103)],WHITE,2)

def information(b,l,p):
    b((18,18,110,110),BLUE);b((25,24,103,102),CREAM,WHITE,2)
    b((59,38,69,48),INK,INK,1);b((59,56,69,85),BLUE,radius=4)
    l([(61,59),(61,79)],WHITE,2);l([(35,35),(43,29),(54,26)],WHITE,3)

def wireless(b,l,p):
    # A small access point gives Wi-Fi the same physical, illustrated weight as the radio.
    b((29,78,99,106),BLUE,radius=8);b((34,82,94,91),LIGHT,LIGHT,1,radius=4)
    l([(39,79),(39,65)],INK,3);l([(89,79),(89,65)],INK,3)
    for span,y in [(42,32),(29,47),(15,62)]:
        l([(64-span,y+11),(64-span//2,y),(64,y-4),(64+span//2,y),(64+span,y+11)],INK,5)
        l([(64-span,y+9),(64-span//2,y-2),(64,y-6),(64+span//2,y-2),(64+span,y+9)],LIGHT,2)
    b((58,95,63,100),CREAM,CREAM,1);b((69,95,74,100),CREAM,CREAM,1)

for name,draw in [('sound',sound),('clock',clock),('display',display),('information',information),('wireless',wireless)]:make(name,draw)
print('Drew five matched settings illustrations')
