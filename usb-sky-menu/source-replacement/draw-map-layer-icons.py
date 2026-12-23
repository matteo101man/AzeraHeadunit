"""Slim antialiased day/night map glyphs for the layer comparison."""
from pathlib import Path
import math
from PIL import Image,ImageDraw
OUT=Path(__file__).parent/'assets/navigation-slim';OUT.mkdir(exist_ok=True)
parts=[]
for theme,color in enumerate(('#4e6b75','#c5dfe3')):
    for icon in range(13):
        im=Image.new('RGBA',(512,512));d=ImageDraw.Draw(im)
        def line(p,w=6):d.line([(x*4,y*4) for x,y in p],fill=color,width=w*4,joint='curve')
        def ellipse(box,w=6):d.ellipse(tuple(x*4 for x in box),outline=color,width=w*4)
        if icon in (0,4):
            line([(18,34),(46,24),(81,34),(110,24),(110,96),(81,106),(46,96),(18,106),(18,34)],5)
            line([(46,26),(46,94)],4);line([(81,36),(81,103)],4)
            if icon==0:ellipse((62,40,84,62),5);line([(73,62),(73,76)],5)
        elif icon in (1,2):
            ellipse((19,16,86,83));line([(77,76),(107,106)],8);line([(37,49),(68,49)],5)
            if icon==1:line([(52,34),(52,65)],5)
        elif icon==3:
            ellipse((29,29,99,99),5)
            for p in [[(64,13),(64,38)],[(64,90),(64,115)],[(13,64),(38,64)],[(90,64),(115,64)]]:line(p,5)
            ellipse((59,59,69,69),4)
        elif icon==5:
            line([(24,39),(64,17),(104,39),(104,87),(64,111),(24,87),(24,39),(64,62),(104,39)],5)
            line([(64,62),(64,110)],5)
        elif icon==6:d.rounded_rectangle((104,104,408,408),radius=40,outline=color,width=24)
        elif icon==7:
            line([(27,26),(101,64),(27,102),(43,64),(27,26)],6)
        elif icon==8:
            line([(15,58),(64,19),(113,58)],6);line([(29,49),(29,108),(99,108),(99,49)],5);line([(54,106),(54,77),(75,77),(75,106)],5)
        elif icon==9:
            d.rounded_rectangle((68,152,444,404),radius=32,outline=color,width=20);line([(31,38),(99,14)],5);ellipse((29,55,67,93),5);line([(80,62),(97,62)],5);line([(80,81),(97,81)],5)
        elif icon==10:
            d.rounded_rectangle((144,56,368,456),radius=36,outline=color,width=20);line([(52,25),(76,25)],4);line([(54,101),(74,101)],4)
        elif icon==11:
            ellipse((32,32,96,96),5);ellipse((52,52,76,76),5)
            for a in range(0,360,45):
                rad=a*math.pi/180;line([(64+32*math.cos(rad),64+32*math.sin(rad)),(64+46*math.cos(rad),64+46*math.sin(rad))],7)
        else:
            d.rounded_rectangle((76,192,436,384),radius=24,outline=color,width=20);line([(30,49),(43,24),(86,24),(100,49)],5);line([(34,71),(49,71)],5);line([(79,71),(94,71)],5);line([(29,96),(29,108)],8);line([(100,96),(100,108)],8)
        image=im.resize((32,32),Image.Resampling.LANCZOS)
        image.save(OUT/('%d-%d.png'%(theme,icon)))
        values=[]
        for r,g,b,a in image.transpose(Image.Transpose.FLIP_TOP_BOTTOM).getdata():values.append((a<<24)|(((r*a+127)//255)<<16)|(((g*a+127)//255)<<8)|((b*a+127)//255))
        parts.append('static const U32 gm_slim_%d_%d[1024]={%s};'%(theme,icon,','.join(str(x)+'u' for x in values)))
parts.append('static const U32*const gm_slim_pixels[2][13]={'+','.join('{'+','.join('gm_slim_%d_%d'%(t,i) for i in range(13))+'}' for t in range(2))+'};')
(OUT/'packed.h').write_text('/* Generated slim day/night glyphs. */\n'+'\n'.join(parts)+'\n')
print('Drew slim day/night map controls')
