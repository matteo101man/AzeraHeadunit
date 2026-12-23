"""Author the lightweight, faceted HG Azera mesh. No runtime floating point.

Coordinates are centimetres: x right, y toward the bonnet, z up.
Black paint, long swept cabin, chrome beltline and HG wraparound lamps follow
the supplied Azera photograph; broad shaded surfaces match the K.K. scene.
"""
from pathlib import Path
from math import sin, cos, pi, sqrt

faces = []
part = 0
def face(color, *v):
    faces.append((color, [tuple(round(c) for c in p) for p in v], part))

def shade(*v):
    # Gentle cel shading from surface normals keeps curved panels legible.
    a,b,c=v[:3];u=[b[i]-a[i] for i in range(3)];w=[c[i]-a[i] for i in range(3)]
    n=[u[1]*w[2]-u[2]*w[1],u[2]*w[0]-u[0]*w[2],u[0]*w[1]-u[1]*w[0]]
    length=sqrt(sum(x*x for x in n)) or 1
    lit=abs(n[2])/length*.65+abs(n[0])/length*.18+abs(n[1])/length*.10
    face('CP_BODY%d'%min(7,round(lit*9)),*v)

def interp(y, controls):
    for i in range(len(controls)-1):
        if controls[i][0]<=y<=controls[i+1][0]:
            a=controls[max(0,i-1)];b=controls[i];c=controls[i+1];d=controls[min(len(controls)-1,i+2)]
            t=(y-b[0])/(c[0]-b[0])
            return tuple(.5*((2*b[k])+(-a[k]+c[k])*t+(2*a[k]-5*b[k]+4*c[k]-d[k])*t*t+(-a[k]+3*b[k]-3*c[k]+d[k])*t*t*t) for k in range(1,len(b)))
    return controls[0][1:] if y<controls[0][0] else controls[-1][1:]

# Smooth longitudinal loft and crowned transverse sections. Extra samples at the
# bumper corners and wheel arches round the silhouette without runtime curves.
ys=[-247,-239,-228,-210,-193,-190,-180,-163,-147,-130,-120,-117,-85,-40,0,40,85,117,120,130,147,163,180,190,193,210,228,239,247]
controls=[(-247,78,76),(-228,88,85),(-176,93,88),(-70,93,88),(80,92,85),(176,91,82),(228,83,72),(247,69,59)]
ts=[-1,-.94,-.80,-.5,0,.5,.80,.94,1]
rings=[]
for y in ys:
    width,top=interp(y,controls)
    # Curved bumper plan: the middle projects farther than the corners.
    end=max(0,(abs(y)-210)/37);sign=-1 if y<0 else 1
    rings.append([(width*t,y-sign*20*abs(t)**3*end,top-14*abs(t)**3) for t in ts])
for a,b in zip(rings,rings[1:]):
    for j in range(len(ts)-1): shade(a[j],b[j],b[j+1],a[j+1])
# Sculpted doors and round wheel openings. Lower flank curves inward at the sill.
for sign in (-1,1):
    for i,(ya,yb) in enumerate(zip(ys,ys[1:])):
        def bottom(y):
            d=min(abs(y+155),abs(y-155))
            return 35+sqrt(max(0,38**2-d*d)) if d<38 else 23
        a=rings[i][0 if sign<0 else -1];b=rings[i+1][0 if sign<0 else -1]
        za,zb=bottom(ya),bottom(yb)
        ma=(sign*(abs(a[0])+1),a[1],max(za,54));mb=(sign*(abs(b[0])+1),b[1],max(zb,54))
        shade(a,b,mb,ma)
        shade(ma,mb,(sign*(abs(b[0])-4),b[1],zb),(sign*(abs(a[0])-4),a[1],za))
# Rounded bumper faces follow the curved end sections instead of one flat box.
for index in (0,-1):
    ring=rings[index]
    for j in range(len(ts)-1):
        a,b=ring[j:j+2]
        for lo,hi in ((23,39),(39,54),(54,None)):
            za=a[2] if hi is None else hi;zb=b[2] if hi is None else hi
            shade((a[0]*.96,a[1]+(2 if index==0 else -2),lo),(b[0]*.96,b[1]+(2 if index==0 else -2),lo),(b[0],b[1],zb),(a[0],a[1],za))

# A gently domed roof flowing into curved front and rear glass.
cabin_controls=[(-168,80,88),(-136,75,117),(-94,68,139),(-45,66,146),(20,66,145),(52,68,135),(92,75,107),(121,80,85)]
cabin_y=[-168,-148,-128,-108,-94,-74,-50,-28,-18,-8,12,32,52,72,92,108,121]
cabin=[]
for y in cabin_y:
    w,z=interp(y,cabin_controls)
    cabin.append([(t*w,y,z+4*(1-t*t)) for t in [-1,-.85,-.5,0,.5,.85,1]])
for i,(a,b) in enumerate(zip(cabin,cabin[1:])):
    glass=cabin_y[i]<-108 or cabin_y[i]>=52
    for j in range(6):
        if glass: face('CP_GLASS',a[j],b[j],b[j+1],a[j+1])
        else: shade(a[j],b[j],b[j+1],a[j+1])
for sign in (-1,1):
    for i,(a,b) in enumerate(zip(cabin,cabin[1:])):
        ya,yb=cabin_y[i:i+2];pa=a[0 if sign<0 else -1];pb=b[0 if sign<0 else -1]
        shade((pa[0],ya,86),(pb[0],yb,86),pb,pa)
        if ya>=-148 and yb<=108 and not (ya>=-18 and yb<=-8):
            face('CP_GLASS',(pa[0]+sign,ya,92),(pb[0]+sign,yb,92),(pb[0]+sign,yb,max(92,pb[2]-5)),(pa[0]+sign,ya,max(92,pa[2]-5)))
for sign in [-1,1]:
    # Single chrome window surround and rocker strip; body crease and handles.
    face('CP_CHROME',(sign*81,-157,87),(sign*81,116,87),(sign*81,116,91),(sign*81,-157,91))
    face('CP_CHROME',(sign*94,-189,28),(sign*94,185,28),(sign*94,172,32),(sign*94,-177,32))
    for y in (-78,62):
        face('CP_CHROME',(sign*94,y-13,75),(sign*94,y+12,75),(sign*94,y+12,78),(sign*94,y-13,78))
    face('CP_MID',(sign*80,94,90),(sign*110,81,90),(sign*110,97,103),(sign*83,105,103))
    # Round low-poly tyres and inset alloy rims (20 segments with a clean alloy ring).
    for cy in (-155,155):
        part = (1 if sign < 0 else 3) + (1 if cy > 0 else 0)
        for j in range(20):
            a=j*pi/10;b=(j+1)*pi/10
            y0,z0=cy+34*cos(a),35+34*sin(a);y1,z1=cy+34*cos(b),35+34*sin(b)
            face('CP_MID' if j%5==0 else 'CP_TIRE',(sign*80,y0,z0),(sign*99,y0,z0),(sign*99,y1,z1),(sign*80,y1,z1))
            face('CP_TIRE',(sign*100,cy,35),(sign*100,y0,z0),(sign*100,y1,z1))
            face('CP_CHROME' if j%4 in (0,1) else 'CP_ALLOY',(sign*101,cy,35),(sign*101,cy+24*cos(a),35+24*sin(a)),(sign*101,cy+24*cos(b),35+24*sin(b)))
    part = 0
    # Swept rear lamps and their side wraps.
    face('CP_TAIL',(sign*76,-230,48),(sign*30,-247,55),(sign*31,-247,65),(sign*76,-230,63))
    face('CP_TAIL',(sign*77,-230,48),(sign*91,-212,60),(sign*91,-207,71),(sign*77,-230,63))
    face('CP_LAMP',(sign*65,244,48),(sign*29,244,51),(sign*70,230,65),(sign*83,215,68))
    # Rear exhaust tips.
    face('CP_CHROME',(sign*67,-236,24),(sign*47,-244,24),(sign*47,-244,30),(sign*67,-236,30))
face('CP_CHROME',(-32,-248,53),(32,-248,53),(32,-248,56),(-32,-248,56))
face('CP_PLATE',(-23,-248,31),(23,-248,31),(23,-248,44),(-23,-248,44))
face('CP_CHROME',(-7,-248,61),(7,-248,61),(7,-248,65),(-7,-248,65))
# Hyundai's broad chrome grille and three horizontal bars.
face('CP_TIRE',(-41,248,28),(41,248,28),(52,248,49),(-52,248,49))
for z in (32,38,44):
    face('CP_CHROME',(-39,249,z),(39,249,z),(43,249,z+2),(-43,249,z+2))

# Articulated dark axles: suspension follows the hubs, front beam steers gently.
for cy,part in ((-155,5),(155,6)):
    face('CP_DARK',(-90,cy-5,32),(90,cy-5,32),(90,cy+5,32),(-90,cy+5,32))
part=0
out=Path(__file__).parent/'ui/nav-car-mesh.h'
out.write_text('/* Generated by build-nav-car.py; true 3D faceted Azera HG. */\n'
    'static const GM_CAR_FACE gm_car_faces[]={\n'+''.join(
    ' {%d,%s,{%s},%d},\n'%(len(v),c,','.join('{%d,%d,%d}'%p for p in v),part) for c,v,part in faces)+'};\n')
print(f'{len(faces)} faces -> {out}')
