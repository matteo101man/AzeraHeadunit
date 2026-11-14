"""Render actual ARM K.K. meshes driven by a generated digital test song."""
from pathlib import Path
import hashlib,json,math,struct,wave,copy
from PIL import Image,ImageDraw,ImageFont
HERE=Path(__file__).resolve().parent
scope={"__file__":str(HERE/'validate-spectrum.py')}
source=(HERE/'validate-spectrum.py').read_text()
exec(compile(source[:source.index('cases=[];codec=original_codec()')],str(HERE/'validate-spectrum.py'),'exec'),scope)
class PreviewUI(scope['MusicUI']):
 def hook(self,u,address,size,data):
  if self.shims[address]!='BitBlt':return super().hook(u,address,size,data)
  api=scope['ns']['ns'];a=[u.reg_read(r) for r in api['REGS']]
  height,source,sx,sy,rop=self.words(u.reg_read(api['UC_ARM_REG_SP']),5)
  assert rop==0x00cc0020
  dx=a[1] if a[1]<0x80000000 else a[1]-0x100000000
  dy=a[2] if a[2]<0x80000000 else a[2]-0x100000000
  width=a[3];commands=[]
  for original in self.dcs[source]['commands']:
   c=copy.deepcopy(original);bounds=c.get('clip',[sx,sy,sx+width,sy+height])
   clipped=[max(sx,bounds[0]),max(sy,bounds[1]),min(sx+width,bounds[2]),min(sy+height,bounds[3])]
   if clipped[2]<=clipped[0] or clipped[3]<=clipped[1]:continue
   if 'rect' in c:
    r=c['rect']
    if r[2]<=clipped[0] or r[0]>=clipped[2] or r[3]<=clipped[1] or r[1]>=clipped[3]:continue
    c['rect']=[r[0]+dx-sx,r[1]+dy-sy,r[2]+dx-sx,r[3]+dy-sy]
   if 'points' in c:c['points']=[[px+dx-sx,py+dy-sy] for px,py in c['points']]
   c['clip']=[clipped[0]+dx-sx,clipped[1]+dy-sy,clipped[2]+dx-sx,clipped[3]+dy-sy];commands.append(c)
  if a[0]==77:self.commands=commands
  elif width==800 and height==480:self.dcs[a[0]]['commands']=commands
  else:self.dcs[a[0]]['commands'].extend(commands)
  u.reg_write(api['UC_ARM_REG_R0'],1);u.reg_write(api['UC_ARM_REG_PC'],u.reg_read(api['UC_ARM_REG_LR']))
x=PreviewUI();RATE=44100;duration=4.0
def sample(t):
 if t<.32 or t>3.35:return 0
 beat=(t-.32)%.46;note=[220,277.18,329.63,293.66][int((t-.32)/.46)%4]
 kick=math.exp(-beat*26)*math.sin(2*math.pi*90*t)*11000
 guitar=math.exp(-beat*9)*(math.sin(2*math.pi*note*t)+.45*math.sin(2*math.pi*note*2*t)+.2*math.sin(2*math.pi*note*4*t))*5000
 return max(-32767,min(32767,round(kick+guitar)))
pcm=[sample(i/RATE) for i in range(int(duration*RATE))]
with wave.open(str(HERE/'spectrum-test-song.wav'),'wb') as w:
 w.setnchannels(1);w.setsampwidth(2);w.setframerate(RATE);w.writeframes(struct.pack('<'+'h'*len(pcm),*pcm))
fonts={}
def font(size,bold=False):
 key=(size,bold)
 if key not in fonts:fonts[key]=ImageFont.truetype('C:/Windows/Fonts/tahomabd.ttf' if bold else 'C:/Windows/Fonts/tahoma.ttf',size)
 return fonts[key]
def raster(commands):
 im=Image.new('RGB',(800,552),'#e0f4f7');d=ImageDraw.Draw(im)
 for c in commands:
  layer=Image.new('RGBA',im.size,(0,0,0,0));d=ImageDraw.Draw(layer) if 'clip' in c else ImageDraw.Draw(im)
  kind=c['kind'];rect=c.get('rect');fill=c.get('fill');line=max(1,c.get('lineWidth',1))
  if rect and (rect[2]<=rect[0] or rect[3]<=rect[1]):continue
  if kind in ('Rectangle','RoundRect','Ellipse'):
   args={'fill':fill,'outline':c.get('stroke'),'width':line}
   if kind=='Rectangle':d.rectangle(rect,**args)
   elif kind=='Ellipse':d.ellipse(rect,**args)
   else:d.rounded_rectangle(rect,radius=min(c.get('ellipse',[16])[0]//2,(rect[2]-rect[0])//2,(rect[3]-rect[1])//2),**args)
  elif kind=='Polygon':d.polygon([tuple(p) for p in c['points']],fill=fill,outline=c.get('stroke'))
  elif kind=='text':
   f=font(c['font']['height'],c['font'].get('weight',400)>500)
   center=bool(c['flags']&1);xp=(rect[0]+rect[2])/2 if center else rect[0]
   yp=(rect[1]+rect[3])/2;d.text((xp,yp),c['text'],font=f,fill=c['color'],anchor='mm' if center else 'lm')
  if 'clip' in c:
   clip=c['clip'];box=(max(0,clip[0]),max(0,clip[1]),min(800,clip[2]),min(480,clip[3]))
   if box[2]>box[0] and box[3]>box[1]:
    cropped=layer.crop(box);im.paste(cropped,box[:2],cropped)
 d=ImageDraw.Draw(im)
 d.rectangle((0,480,800,552),fill='#14263a')
 labels=['Bass','Low mid','Mid','High mid','Treble','Air']
 for i,value in enumerate(x.bands()):
  left=16+i*94;d.rectangle((left,503,left+76,527),fill='#254259')
  d.rectangle((left,527-value*24/255,left+76,527),fill='#51d6c2' if i<2 else '#68aefa')
  d.text((left+38,489),labels[i],font=font(11),fill='#e1eef5',anchor='mm')
 d.text((16,540),'Generated PCM test song · actual ARM spectrum and poses · approximate CE raster',font=font(12),fill='#b8cedc',anchor='lm')
 return im
frames=[];states=[]
for n in range(100):
 t=n*.04;x.clock_ms=3000+round(t*1000)
 if n%2==0:
  start=round(t*RATE);block=pcm[start:start+1024];block+=([0]*(1024-len(block)))
  x.u.mem_write(0x710000,struct.pack('<1024h',*block))
  x.invoke('music_analyze',0x710000,1024,RATE,1,x.clock_ms)
 x.invoke('music_animate',x.clock_ms)
 x.put(x.address('frame'),n)
 # Recording vector GDI over an overwritten bitmap should not retain old
 # raster commands. The real CE bitmap is restored by the ARM paint callback.
 gaze=x.words(x.address('gaze_pose.0' if 'gaze_pose.0' in scope['ns']['symbols'] else 'gaze_pose'),3)[0]
 if gaze in x.dcs:x.dcs[gaze]['commands']=[]
 x.paint();frames.append(raster(x.commands))
 states.append({'ms':round(t*1000),'strum':x.word('music_strum'),'bands':list(x.bands())})
 if n%25==0:print('Rendered',n,'frames',flush=True)
frames[19].save(HERE/'spectrum-guitar-preview.png')
frames[0].save(HERE/'spectrum-guitar-preview.gif',save_all=True,append_images=frames[1:],duration=40,loop=0,optimize=False)
closeups=[f.crop((430,232,620,410)).resize((570,534),Image.Resampling.NEAREST) for f in frames]
closeups[0].save(HERE/'spectrum-guitar-closeup.gif',save_all=True,append_images=closeups[1:],duration=40,loop=0,optimize=False)
report={'scene_sha256':hashlib.sha256(scope['DLL'].read_bytes()).hexdigest(),
 'generated_pcm':True,'real_song_or_bluetooth_test':False,'frames':states,
 'method':'Actual compiled ARM FFT and 3D mesh; GDI commands rasterized approximately on PC'}
(HERE/'spectrum-preview.json').write_text(json.dumps(report,indent=2)+'\n')
print('Preview saved',flush=True)
