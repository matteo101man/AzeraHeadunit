"""Recognizable simulated-phone dashboard; never substitutes for phone video."""
from pathlib import Path
import hashlib,json
from PIL import Image,ImageDraw,ImageFont

ROOT=Path(__file__).resolve().parents[2]
ASSETS=ROOT/'usb-sky-menu/source-replacement/assets/aero-v2'
FONT=Path('C:/Windows/Fonts/segoeui.ttf');BOLD=Path('C:/Windows/Fonts/segoeuib.ttf')
INK='#285271';EDGE='#91b7cc'

def render(folder):
 folder.mkdir(parents=True,exist_ok=True);inputs=[Path(__file__),FONT,BOLD]
 icons={}
 for name in ['home','phone','radio','settings','car','sound']:
  p=ASSETS/(name+'.png');inputs.append(p);icon=Image.open(p).convert('RGBA');icons[name]=icon.crop(icon.getchannel('A').getbbox())
 def font(n,bold=False):return ImageFont.truetype(str(BOLD if bold else FONT),n)
 for frame in range(6):
  im=Image.new('RGBA',(800,480));d=ImageDraw.Draw(im)
  for y in range(480):
   t=y/479;d.line((0,y,800,y),fill=(int(172+48*t),int(221+17*t),int(234+6*t),255))
  def panel(box,fill='#f4fcff',radius=22):
   x,y,r,b=box;d.rounded_rectangle((x,y+3,r,b+3),radius,fill='#90b8ca');d.rounded_rectangle(box,radius,fill=fill,outline=EDGE,width=2)
   d.rounded_rectangle((x+4,y+3,r-4,y+min(28,(b-y)//3)),max(8,radius-4),fill='#ffffff')
  def icon(name,box):
   x,y,w,h=box;p=icons[name].copy();p.thumbnail((w,h),Image.Resampling.LANCZOS);im.alpha_composite(p,(int(x+(w-p.width)/2),int(y+(h-p.height)/2)))
  panel((12,14,92,464),'#d5f7f5',24)
  icon('car',(23,27,58,58));d.text((26,94),'12:01',fill=INK,font=font(18,True))
  for name,y in [('radio',140),('phone',229),('home',318)]:
   panel((21,y,83,y+68),'#e9ffff',18);icon(name,(28,y+7,48,52))
  for x in [35,49,63]:d.ellipse((x,427,x+6,433),fill='#7db2c4')
  d.text((114,20),'CarPlay preview',fill=INK,font=font(27,True))
  d.rounded_rectangle((548,22,779,52),15,fill='#e8fffa',outline='#91c7c5',width=1)
  d.text((568,27),'SIMULATED PHONE',fill='#38797a',font=font(15,True))
  panel((114,68,526,330),'#f3f6e7')
  tile=Image.new('RGBA',(404,254),'#ecf0df');m=ImageDraw.Draw(tile)
  for box in [(15,37,82,103),(117,12,192,104),(118,169,193,241),(231,170,305,243)]:m.rounded_rectangle(box,12,fill='#cce6c2')
  m.polygon([(318,0),(404,0),(404,254),(332,254),(346,190),(310,128),(340,62)],fill='#a6dce8')
  for x in [95,213,310]:m.line((x,0,x,254),fill='#cdd2c5',width=17);m.line((x,0,x,254),fill='white',width=12)
  for y in [116,158]:m.line((0,y,404,y),fill='#cdd2c5',width=17);m.line((0,y,404,y),fill='white',width=12)
  route=[(95,237),(95,158),(213,158),(213,92),(309,92)]
  m.line(route,fill='#ffffff',width=21,joint='curve');m.line(route,fill='#398fd6',width=13,joint='curve')
  cy=207-frame*2;m.ellipse((72,cy-24,118,cy+22),fill='#c7ebfb');m.polygon([(95,cy-20),(112,cy+15),(95,cy+8),(78,cy+15)],fill='#ffffff',outline='#246db6',width=3)
  mask=Image.new('L',tile.size);ImageDraw.Draw(mask).rounded_rectangle((0,0,403,253),18,fill=255);im.paste(tile,(118,72),mask)
  d=ImageDraw.Draw(im);d.rounded_rectangle((128,82,511,145),16,fill='#f9ffff',outline='#b1ced6',width=1)
  d.line([(152,125),(152,106),(174,106)],fill='#398fd6',width=7);d.polygon([(170,95),(183,106),(170,117)],fill='#398fd6')
  d.text((198,88),'Demo route',fill=INK,font=font(23,True));d.text((199,116),'No live navigation',fill='#628495',font=font(15))
  d.rounded_rectangle((130,281,328,316),12,fill='#faffff',outline='#b1ced6',width=1);d.text((144,287),'Harbor loop',fill=INK,font=font(19,True))
  panel((544,68,779,330))
  d.rounded_rectangle((563,85,760,181),18,fill='#c1e8f0',outline='#9ec8d9',width=1);icon('sound',(620,94,82,78))
  d.text((566,192),'Ocean drive',fill=INK,font=font(23,True));d.text((567,223),'Preview track',fill='#6b8a9c',font=font(17))
  d.ellipse((634,251,689,306),fill='#b7f6ed',outline='#78b6c1',width=2);d.ellipse((640,256,683,276),fill='#f5ffff');d.polygon([(656,265),(656,291),(674,278)],fill=INK)
  d.line((583,267,583,289),fill=INK,width=3);d.polygon([(600,266),(600,290),(584,278)],fill=INK)
  d.line((740,267,740,289),fill=INK,width=3);d.polygon([(722,266),(722,290),(739,278)],fill=INK)
  d.rounded_rectangle((568,316,755,320),2,fill='#d6e7eb');d.rounded_rectangle((568,316,614+frame*3,320),2,fill='#58b9bc')
  panel((114,350,779,461),'#eafaff',24)
  for i,name in enumerate(['home','radio','phone','settings','car']):
   x=129+i*128;panel((x,362,x+108,448),'#defbf9',20);icon(name,(x+18,370,72,70))
  im.convert('RGB').save(folder/f'preview-{frame:02d}.png')
 sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
 meta=dict(simulatedPhone=True,liveNavigation=False,liveMedia=False,visibleLabel='SIMULATED PHONE',width=800,height=480,frames=6,sourceSHA256={str(p.relative_to(ROOT)) if p.is_relative_to(ROOT) else str(p):sha(p) for p in inputs})
 (folder/'preview-artwork.json').write_text(json.dumps(meta,indent=2)+'\n');return meta

if __name__=='__main__':render(ROOT/'carplay-ce/build/phone-preview-artwork')
