"""Independent integer planar-YUV to packed RGB565 reference for captured pixels."""
import struct
def rgb565(yuv,w,h,full=0,matrix=2):
 assert len(yuv)==w*h*3//2 and not (w%2 or h%2)
 ys=256 if full else 298
 if matrix==1:rv,gu,gv,bu=(403,48,120,475) if full else (459,55,136,541)
 else:assert matrix in [2,5,6];rv,gu,gv,bu=(359,88,183,454) if full else (409,100,208,516)
 out=bytearray();n=w*h;clip=lambda p:max(0,min(255,p))
 for row in range(h):
  for col in range(w):
   chroma=(row//2)*(w//2)+col//2;u=yuv[n+chroma]-128;v=yuv[n+n//4+chroma]-128;luma=ys*(yuv[row*w+col]-(0 if full else 16));r=clip((luma+rv*v+128)>>8);g=clip((luma-gu*u-gv*v+128)>>8);b=clip((luma+bu*u+128)>>8);out.extend(struct.pack('<H',((r>>3)<<11)|((g>>2)<<5)|(b>>3)))
 return bytes(out)
def bitmap(data,w=800,h=480):
 assert len(data)==w*h*2
 return struct.pack('<2sIHHI',b'BM',66+len(data),0,0,66)+struct.pack('<IiiHHIIiiIIIII',40,w,-h,1,16,3,len(data),0,0,0,0,0xf800,0x7e0,0x1f)+data
