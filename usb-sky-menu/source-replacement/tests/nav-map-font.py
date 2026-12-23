"""Rasterize host-only text for the software GDI visual regression harness.
The device still uses its own DrawTextW; these glyphs are preview approximations.
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

def write_font(path):
    rows=[];pixels=[]
    for variant in (0,1):
        for size in (10,11,12,13,14,16,18,20,22,24,26):
            for bold in (0,1):
                source=('C:/Windows/Fonts/comicbd.ttf' if bold else 'C:/Windows/Fonts/comic.ttf') if variant==0 else str(Path(__file__).resolve().parents[3]/'analysis/firmware/os-extracted/fs/Windows'/('HDB.ttf' if bold else 'HDR.ttf'))
                font=ImageFont.truetype(source,size)
                for code in range(32,127):
                    width=max(1,round(font.getlength(chr(code))))
                    im=Image.new('L',(width,size+6));ImageDraw.Draw(im).text((0,-2),chr(code),font=font,fill=255)
                    rows.append((variant,size,bold,code,width,size+6,len(pixels)))
                    pixels.extend(im.getdata())
    content=('typedef struct {int variant,size,bold,code,w,h,off;} HOST_GLYPH;\n'
        'static const HOST_GLYPH host_glyphs[]={'+','.join('{%s}'%','.join(map(str,r)) for r in rows)+'};\n'
        'static const unsigned char host_font[]={'+','.join(map(str,pixels))+'};\n')
    if not path.exists() or path.read_text()!=content:path.write_text(content)
