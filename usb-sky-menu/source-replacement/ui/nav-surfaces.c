#include "../assets/road-surfaces/packed.h"
/* World-anchored hardball road markings, asphalt texture & parking stalls.
 * Hardball paved roads (cls 0..7) get crisp double-yellow or dashed-yellow
 * centerlines and white shoulder edge lines clipped cleanly to the drawn
 * asphalt width; cls 8 service/parking lanes remain unmarked to stand apart. */
static H gm_surface_ink[18];static int gm_surface_ink_style=-1,gm_surface_grains,gm_surface_paint,gm_surface_parking_count;
static POINT gm_surface_ring[256];
static void gm_surface_begin(void){int i,night=gm_map_style==2,sk=gm_map_style?1+night:0;gm_surface_grains=gm_surface_paint=gm_surface_parking_count=0;
 if(gm_surface_ink_style==sk)return;
 for(i=0;i<18;i++){if(gm_surface_ink[i]){DeleteObject(gm_surface_ink[i]);gm_surface_ink[i]=0;}}
 for(i=0;i<8;i++){int t=gm_map_style?i-4:i*2-8;U32 road=gm_theme(GM_T_ROAD),park=gm_theme(GM_T_PARKING);gm_surface_ink[i]=CreatePen(0,1,rgb((road&255)+t,((road>>8)&255)+t,((road>>16)&255)+t));gm_surface_ink[i+8]=CreatePen(0,1,rgb((park&255)+t,((park>>8)&255)+t,((park>>16)&255)+t));}
 gm_surface_ink[16]=CreatePen(0,1,night?GM_MAP_RGB(184,198,206):GM_MAP_RGB(242,245,240));
 gm_surface_ink[17]=CreatePen(0,1,night?GM_MAP_RGB(218,178,68):GM_MAP_RGB(246,202,58));
 gm_surface_ink_style=sk;
}
static void gm_surface_end(void){}
static int gm_surface_line(H dc,const GM_MAP_CAM*k,long long r0,long long z0,long long r1,long long z1,int ink){POINT p[2];H op;
 if(!gm_surface_ink[ink]||(z0<GM_MAP_NEAR&&z1<GM_MAP_NEAR)||(z0>5000&&z1>5000))return 0;
 if(z0<GM_MAP_NEAR){r0=r1+(r0-r1)*(z1-GM_MAP_NEAR)/(z1-z0);z0=GM_MAP_NEAR;}
 if(z1<GM_MAP_NEAR){r1=r0+(r1-r0)*(z0-GM_MAP_NEAR)/(z0-z1);z1=GM_MAP_NEAR;}
 p[0].x=gm_map_proj_x(k,r0,z0);p[0].y=gm_map_proj_y(k,z0);p[1].x=gm_map_proj_x(k,r1,z1);p[1].y=gm_map_proj_y(k,z1);
 if((p[0].x<0&&p[1].x<0)||(p[0].x>=GM_MAP_W&&p[1].x>=GM_MAP_W)||(p[0].y>=GM_MAP_H&&p[1].y>=GM_MAP_H)||(p[0].x==p[1].x&&p[0].y==p[1].y))return 0;
 op=SelectObject(dc,gm_surface_ink[ink]);Polyline(dc,p,2);SelectObject(dc,op);return 1;
}
static void gm_surface_dot(H dc,const GM_MAP_CAM*k,long long r,long long z,U32 seed,int parking){POINT p[2];H op;int x,y,ink;
 if(gm_surface_grains>=400||z<GM_MAP_NEAR||z>2400)return;
 x=gm_map_proj_x(k,r,z);y=gm_map_proj_y(k,z);if(x<1||x>=GM_MAP_W-1||y<GM_MAP_HORIZON||y>=GM_MAP_H)return;
 ink=(parking?gm_surface_parking:gm_surface_asphalt)[seed&4095]+(parking?8:0);if(!gm_surface_ink[ink])return;
 p[0].x=x;p[0].y=y;p[1].x=x+1;p[1].y=y;op=SelectObject(dc,gm_surface_ink[ink]);Polyline(dc,p,2);SelectObject(dc,op);gm_surface_grains++;
}
/* True world-space shoulder edge offset (dm) matching the 3D perspective road quad. */
static long long gm_surface_edge_off(const GM_MAP_CAM*k,int width,long long dr,long long dz,long long len,long long z){
 long long w_scr;
 if(z<GM_MAP_NEAR)z=GM_MAP_NEAR;
 /* Estimate projected screen width accounting for foreshortening on horizontal cross-streets */
 {long long adr=dr<0?-dr:dr,adz=dz<0?-dz:dz;
  long long wx=(long long)GM_MAP_F*width/z;
  long long wy=(long long)GM_MAP_F*width*k->height/(z*z+1);
  w_scr=(wx*adz+wy*adr)/(len?len:1);}
 if(w_scr<8)return 0;
 return width>12?width/2-5:0;
}
static void gm_surface_road3d(H dc,const GM_MAP_CAM*k,int la0,int lo0,int la1,int lo1,int cls){
 long long r0,z0,r1,z1,dx,dy,len,ax,ay,nearest=0,dr,dz;int q,j,width,qbegin,qend;U32 seed=(U32)la0*1664525u^(U32)lo0;
 gm_map_to_cam(k,la0,lo0,&r0,&z0);gm_map_to_cam(k,la1,lo1,&r1,&z1);
 if((z0<GM_MAP_NEAR&&z1<GM_MAP_NEAR)||(z0>4200&&z1>4200))return;
 dx=((long long)(lo1-lo0)*((18239LL*k->cosq)>>14))>>14;dy=((long long)(la1-la0)*18111LL)>>14;ax=dx<0?-dx:dx;ay=dy<0?-dy:dy;len=ax>ay?ax+ay/2:ay+ax/2;if(len<2)return;
 width=gm_map_road_dm[cls];dr=r1-r0;dz=z1-z0;
 {long long den=dr*dr+dz*dz,t=den?(-r0*dr-(z0-k->dist)*dz)*1024/den:0;if(t<0)t=0;if(t>1024)t=1024;nearest=len*t/1024;}
#ifdef GM_MAP_HOST
 if(!gm_aerial_visible){
  qbegin=nearest>1800?(int)(nearest-1800):0;qbegin=qbegin/36*36+18;qend=nearest+1800<len?(int)(nearest+1800):(int)len;
  for(q=qbegin;q<qend&&gm_surface_grains<400;q+=36)for(j=0;j<2;j++){
   long long r=r0+dr*q/len,z=z0+dz*q/len,rr,zz;U32 h=seed^(U32)(q*2654435761u+j*2246822519u);int off=(int)(h%(U32)width)-width/2,sx,sy,px,py,w;
   if(z<GM_MAP_NEAR||z>2600)continue;rr=r+dz*off/len;zz=z-dr*off/len;if(zz<GM_MAP_NEAR)continue;
   sx=gm_map_proj_x(k,r,z);sy=gm_map_proj_y(k,z);px=gm_map_proj_x(k,rr,zz);py=gm_map_proj_y(k,zz);w=(int)((long long)GM_MAP_F*width/z);if(w<5)continue;
   if((px-sx)*(px-sx)+(py-sy)*(py-sy)>(w/2-2)*(w/2-2))continue;
   gm_surface_dot(dc,k,rr,zz,h,0);
  }
 }
#endif
 /* Paint hardball roads (cls 0..7); leave cls 8 service/parking aisles unmarked. */
 if(cls>7)return;
#ifdef GM_MAP_HOST
 #define GM_SURF_STEP 84
 #define GM_SURF_CAP 1600
 #define GM_SURF_RANGE 4600
#else
 #define GM_SURF_STEP 120
 #define GM_SURF_CAP 320
 #define GM_SURF_RANGE 2600
#endif
 qbegin=nearest>GM_SURF_RANGE?(int)(nearest-GM_SURF_RANGE):0;qbegin=qbegin/GM_SURF_STEP*GM_SURF_STEP;qend=nearest+GM_SURF_RANGE<len?(int)(nearest+GM_SURF_RANGE):(int)len;
 if(cls<=5){
  /* Arterial & main hardball roads: double solid yellow centerline + crisp white edge lines */
  for(q=qbegin;q<qend&&gm_surface_paint<GM_SURF_CAP;q+=GM_SURF_STEP){
   long long t=q+GM_SURF_STEP<len?q+GM_SURF_STEP:len;
   long long ra=r0+dr*q/len,za=z0+dz*q/len,rb=r0+dr*t/len,zb=z0+dz*t/len;
   long long zmid=(za+zb)/2;
   if(za<GM_MAP_NEAR&&zb<GM_MAP_NEAR)continue;
   if(zmid<2400){
    long long dy0=3;
    gm_surface_paint+=gm_surface_line(dc,k,ra+dz*dy0/len,za-dr*dy0/len,rb+dz*dy0/len,zb-dr*dy0/len,17);
    gm_surface_paint+=gm_surface_line(dc,k,ra-dz*dy0/len,za+dr*dy0/len,rb-dz*dy0/len,zb+dr*dy0/len,17);
   }else{
    gm_surface_paint+=gm_surface_line(dc,k,ra,za,rb,zb,17);
   }
   if(zmid<2600){
    long long e0=gm_surface_edge_off(k,width,dr,dz,len,za),e1=gm_surface_edge_off(k,width,dr,dz,len,zb);
    if(e0&&e1){
     gm_surface_paint+=gm_surface_line(dc,k,ra+dz*e0/len,za-dr*e0/len,rb+dz*e1/len,zb-dr*e1/len,16);
     gm_surface_paint+=gm_surface_line(dc,k,ra-dz*e0/len,za+dr*e0/len,rb-dz*e1/len,zb+dr*e1/len,16);
    }
   }
  }
 }else{
  /* Collector & local hardball base roads (cls 6..7): dashed yellow centerline + crisp white edge lines */
  for(q=qbegin;q<qend&&gm_surface_paint<GM_SURF_CAP;q+=GM_SURF_STEP){
   long long td=q+(GM_SURF_STEP/2)<len?q+(GM_SURF_STEP/2):len,ts=q+GM_SURF_STEP<len?q+GM_SURF_STEP:len;
   long long ra=r0+dr*q/len,za=z0+dz*q/len,rd=r0+dr*td/len,zd=z0+dz*td/len,rb=r0+dr*ts/len,zb=z0+dz*ts/len;
   if(za<GM_MAP_NEAR&&zb<GM_MAP_NEAR)continue;
   gm_surface_paint+=gm_surface_line(dc,k,ra,za,rd,zd,17);
   if((za+zb)/2<2200){
    long long e0=gm_surface_edge_off(k,width,dr,dz,len,za),e1=gm_surface_edge_off(k,width,dr,dz,len,zb);
    if(e0&&e1){
     gm_surface_paint+=gm_surface_line(dc,k,ra+dz*e0/len,za-dr*e0/len,rb+dz*e1/len,zb-dr*e1/len,16);
     gm_surface_paint+=gm_surface_line(dc,k,ra-dz*e0/len,za+dr*e0/len,rb-dz*e1/len,zb+dr*e1/len,16);
    }
   }
  }
 }
#undef GM_SURF_STEP
#undef GM_SURF_CAP
#undef GM_SURF_RANGE
}
static int gm_surface_inside(int x,int y,const POINT*p,int n){int i,j=n-1,inside=0;
 for(i=0;i<n;j=i++)if((p[i].y>y)!=(p[j].y>y)&&x<(long long)(p[j].x-p[i].x)*(y-p[i].y)/(p[j].y-p[i].y)+p[i].x)inside=!inside;return inside;
}
static void gm_surface_parking3d(H dc,const GM_MAP_CAM*k,const POINT*world,int n){
 long long rr[260],zz[260],clipr[520],clipz[520];POINT p[520],local[256];int i,j,m=0,minx,maxx,miny,maxy,gx,gy,best=0;long long longest=0,ux,uy,L;H br,pn,ob,op;
 if(n<3||n>256)return;
 for(i=0;i<n;i++){gm_map_to_cam(k,world[i].y,world[i].x,&rr[i],&zz[i]);local[i].x=(int)((long long)(world[i].x-world[0].x)*11132*k->cosq/(10000LL*16384));local[i].y=(int)((long long)(world[i].y-world[0].y)*11054/10000);}
 /* Clip the footprint at the near plane so a lot extending behind the camera
  * remains a lot, rather than disappearing as the vehicle drives through it. */
 for(i=0;i<n;i++){j=(i+1)%n;if(zz[i]>=GM_MAP_NEAR){clipr[m]=rr[i];clipz[m++]=zz[i];}
  if((zz[i]>=GM_MAP_NEAR)!=(zz[j]>=GM_MAP_NEAR)){clipr[m]=rr[i]+(rr[j]-rr[i])*(GM_MAP_NEAR-zz[i])/(zz[j]-zz[i]);clipz[m++]=GM_MAP_NEAR;}}
 if(m<3)return;for(i=0;i<m;i++){p[i].x=gm_map_proj_x(k,clipr[i],clipz[i]);p[i].y=gm_map_proj_y(k,clipz[i]);}
 if(!gm_map_onscreen(p,m))return;br=CreateSolidBrush(gm_theme(GM_T_PARKING));pn=CreatePen(0,1,gm_theme(GM_T_BORDER));
 if(br&&pn){ob=SelectObject(dc,br);op=SelectObject(dc,pn);Polygon(dc,p,m);SelectObject(dc,op);SelectObject(dc,ob);}if(br)DeleteObject(br);if(pn)DeleteObject(pn);gm_surface_parking_count++;
 minx=maxx=world[0].x;miny=maxy=world[0].y;
 for(i=0;i<n;i++){long long dx=local[(i+1)%n].x-local[i].x,dy=local[(i+1)%n].y-local[i].y,len=dx*dx+dy*dy;
  if(len>longest){longest=len;best=i;}if(world[i].x<minx)minx=world[i].x;if(world[i].x>maxx)maxx=world[i].x;if(world[i].y<miny)miny=world[i].y;if(world[i].y>maxy)maxy=world[i].y;}
 if((maxx-minx)/48<120&&(maxy-miny)/48<120)for(gy=miny;gy<=maxy&&gm_surface_grains<400;gy+=48)for(gx=minx;gx<=maxx&&gm_surface_grains<400;gx+=48){long long r,z;if(gm_surface_inside(gx,gy,world,n)){gm_map_to_cam(k,gy,gx,&r,&z);gm_surface_dot(dc,k,r,z,(U32)gx*1664525u^(U32)gy,1);}}
 ux=local[(best+1)%n].x-local[best].x;uy=local[(best+1)%n].y-local[best].y;
 {long long ax=ux<0?-ux:ux,ay=uy<0?-uy:uy;L=ax>ay?ax+ay/2:ay+ax/2;}if(L<1)return;
 {int smin=0,smax=0,tmin=0,tmax=0,s,t;
  for(i=0;i<n;i++){int a=(int)((local[i].x*ux+local[i].y*uy)/L),b=(int)((-local[i].x*uy+local[i].y*ux)/L);if(a<smin)smin=a;if(a>smax)smax=a;if(b<tmin)tmin=b;if(b>tmax)tmax=b;}
  if(smax-smin>6000||tmax-tmin>6000)return;
  for(t=tmin+15;t<tmax&&gm_surface_paint<1600;t+=130)for(s=smin+10;s<smax&&gm_surface_paint<1600;s+=27){int x0=(int)((s*ux-t*uy)/L),y0=(int)((s*uy+t*ux)/L),x1=(int)((s*ux-(t+48)*uy)/L),y1=(int)((s*uy+(t+48)*ux)/L);long long r0,z0,r1,z1;
   if(!gm_surface_inside(x0,y0,local,n)||!gm_surface_inside(x1,y1,local,n)||!gm_surface_inside((x0+x1)/2,(y0+y1)/2,local,n))continue;
   gm_map_to_cam(k,world[0].y+(int)((long long)y0*10000/11054),world[0].x+(int)((long long)x0*10000*16384/(11132*k->cosq)),&r0,&z0);
   gm_map_to_cam(k,world[0].y+(int)((long long)y1*10000/11054),world[0].x+(int)((long long)x1*10000*16384/(11132*k->cosq)),&r1,&z1);
   gm_surface_paint+=gm_surface_line(dc,k,r0,z0,r1,z1,16);
  }
 }
}
