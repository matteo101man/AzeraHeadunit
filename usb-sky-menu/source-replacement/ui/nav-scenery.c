/* Lightweight, depth-sorted 3D scenery from offline building & woodland footprints.
 * Uses Fort Gordon satellite-referenced architectural styles (terracotta-roofed
 * barracks, Eisenhower Med Ctr tower, white Cyber/PX/Commissary complexes,
 * residential quarters), true world-space directional wall shading, crisp parapet
 * trim on convex roofs, and layered conifers with trunks.
 * When gm_map_shader is enabled, applies the 3D Azera's real-time Phong diffuse +
 * clearcoat specular + sky-reflection Fresnel shader + cast ground shadows. */
#ifdef GM_MAP_HOST
#define GM_SCENE_FACES 3000
#define GM_SCENE_MAX_BLDG 180
#define GM_SCENE_MAX_TREE 120
#define GM_SCENE_MAX_Z 10000
#define GM_SCENE_MIN_TRAD 2
#else
#define GM_SCENE_FACES 700
#define GM_SCENE_MAX_BLDG 64
#define GM_SCENE_MAX_TREE 36
#define GM_SCENE_MAX_Z 6500
#define GM_SCENE_MIN_TRAD 4
#endif
typedef struct{POINT p[6];int n,z;U32 color,edge;}GM_SCENE_FACE;
static GM_SCENE_FACE gm_scenery[GM_SCENE_FACES];static int gm_scenery_count;
static int gm_map_buildings3,gm_map_trees3;
static void gm_scenery_face(const GM_MAP_CAM*k,const long long*x,const long long*z,int n,int height,U32 color,U32 edge){
 GM_SCENE_FACE*f;int i;long long sum=0;
 if(n<3||n>6||gm_scenery_count>=GM_SCENE_FACES)return;f=&gm_scenery[gm_scenery_count];
 for(i=0;i<n;i++){if(z[i]<180)return;f->p[i].x=gm_map_proj_x(k,x[i],z[i]);f->p[i].y=gm_map_proj_y(k,z[i])-(int)((long long)GM_MAP_F*height/z[i]);sum+=z[i];}
 if(!gm_map_onscreen(f->p,n))return;f->n=n;f->z=(int)(sum/n);f->color=color;f->edge=edge;gm_scenery_count++;
}
/* Real-time integer Phong + clearcoat specular + sky-Fresnel shader (matching 3D Azera). */
static U32 gm_scenery_shade(U32 base,int nnx,int nny,int nnz,int glossy){
 int night=gm_map_style==2;
 U32 sky=gm_theme(GM_T_SKY),spec_col=night?GM_MAP_RGB(148,196,232):GM_MAP_RGB(246,250,255);
 U32 ao_col=night?GM_MAP_RGB(16,26,34):GM_MAP_RGB(56,66,76);
 int ndotl=(nnx*-135+nny*115+nnz*185)>>8;if(ndotl<0)ndotl=0;
 int ndoth=(nnx*-95+nny*-135+nnz*194)>>8;if(ndoth<0)ndoth=0;
 int ndotv=(nny*-230+nnz*110)>>8;if(ndotv<0)ndotv=0;if(ndotv>256)ndotv=256;
 int h2=(ndoth*ndoth)>>8,h4=(h2*h2)>>8,specv=(h4*h2)>>8;
 int fres=((256-ndotv)*(256-ndotv))>>10;
 /* Quantize diffuse/specular/Fresnel to clean 6-level buckets so GDI brush cache stays hot */
 int shade_w=(256-ndotl)*44/256;shade_w=(shade_w/6)*6;
 int sky_w=(fres*(glossy?44:26))/64;sky_w=(sky_w/6)*6;if(sky_w>38)sky_w=38;
 int sp_w=(specv*(glossy?48:24))/256;sp_w=(sp_w/6)*6;if(sp_w>44)sp_w=44;
 U32 c=shade_w>0?gm_theme_mix(base,ao_col,shade_w):base;
 if(ndotl>170)c=gm_theme_mix(c,night?rgb(148,186,214):rgb(255,252,244),night?8:12);
 if(sky_w>0)c=gm_theme_mix(c,sky,sky_w);
 if(sp_w>0)c=gm_theme_mix(c,spec_col,sp_w);
 return c;
}
static int gm_scenery_inside(int x,int y,const POINT*p,int n){int i,j=n-1,inside=0;for(i=0;i<n;j=i++)if((p[i].y>y)!=(p[j].y>y)&&x<(long long)(p[j].x-p[i].x)*(y-p[i].y)/(p[j].y-p[i].y)+p[i].x)inside=!inside;return inside;}
static void gm_scenery_tree(const GM_MAP_CAM*k,long long r,long long z,int height){
 int tier,center,basey,topy,rad,tw,visible=0;
 U32 dark_f=gm_theme(GM_T_TREE_DARK),light_f=gm_theme(GM_T_TREE_LIGHT);
 U32 trunk=gm_map_style==2?rgb(44,40,36):rgb(108,82,62);
 if(z<250||z>GM_SCENE_MAX_Z)return;center=gm_map_proj_x(k,r,z);rad=(int)((long long)GM_MAP_F*height/(z*3));if(rad<GM_SCENE_MIN_TRAD||center+rad<0||center-rad>GM_MAP_W)return;
 /* Cast ground drop shadow when Map Shader is active */
 if(gm_map_shader&&rad>=3&&gm_scenery_count<GM_SCENE_FACES){
  int sy0=gm_map_proj_y(k,z),srad=rad*4/3;
  U32 sh=gm_map_style==2?rgb(24,36,42):rgb(156,166,154);
  if(sy0>=GM_MAP_HORIZON&&sy0<=GM_MAP_H){
   GM_SCENE_FACE*f=&gm_scenery[gm_scenery_count++];
   f->n=3;f->z=(int)z+6;f->color=sh;f->edge=sh;
   f->p[0].x=center-rad/2;f->p[0].y=sy0;
   f->p[1].x=center+srad+rad/2;f->p[1].y=sy0-(rad/4>2?rad/4:2);
   f->p[2].x=center+rad/2;f->p[2].y=sy0+(rad/5>1?rad/5:1);
  }
 }
 /* Grounded trunk base */
 if(rad>=4&&gm_scenery_count<GM_SCENE_FACES){
  int ty0=gm_map_proj_y(k,z),ty1=ty0-(int)((long long)GM_MAP_F*(height/3)/z);
  tw=rad/4;if(tw<1)tw=1;if(tw>4)tw=4;
  if(ty0>=GM_MAP_HORIZON&&ty1<=GM_MAP_H){
   GM_SCENE_FACE*f=&gm_scenery[gm_scenery_count++];
   f->n=4;f->z=(int)z+2;f->color=trunk;f->edge=trunk;
   f->p[0].x=center-tw;f->p[0].y=ty0;f->p[1].x=center+tw;f->p[1].y=ty0;
   f->p[2].x=center+tw;f->p[2].y=ty1;f->p[3].x=center-tw;f->p[3].y=ty1;
  }
 }
 for(tier=0;tier<2;tier++){int top=height-tier*height/4,base=height/5+(1-tier)*height/4;GM_SCENE_FACE*f;
  U32 dcol=tier?dark_f:gm_theme_mix(dark_f,light_f,22);
  U32 lcol=tier?gm_theme_mix(light_f,dark_f,16):light_f;
  if(gm_map_shader){dcol=gm_scenery_shade(dcol,180,-120,120,0);lcol=gm_scenery_shade(lcol,-180,-120,160,0);}
  if(gm_scenery_count+2>=GM_SCENE_FACES)return;
  topy=gm_map_proj_y(k,z)-(int)((long long)GM_MAP_F*top/z);basey=gm_map_proj_y(k,z)-(int)((long long)GM_MAP_F*base/z);
  if(basey<GM_MAP_HORIZON||topy>GM_MAP_H)continue;visible=1;
  f=&gm_scenery[gm_scenery_count++];f->n=3;f->z=(int)z-tier;f->color=dcol;f->edge=dcol;f->p[0].x=center-rad;f->p[0].y=basey;f->p[1].x=center;f->p[1].y=topy;f->p[2].x=center;f->p[2].y=basey;
  f=&gm_scenery[gm_scenery_count++];f->n=3;f->z=(int)z-tier;f->color=lcol;f->edge=lcol;f->p[0].x=center;f->p[0].y=basey;f->p[1].x=center;f->p[1].y=topy;f->p[2].x=center+rad;f->p[2].y=basey;rad=rad*4/5;
 }if(visible)gm_map_trees3++;
}
static long long gm_scenery_cross(const POINT*a,const POINT*b,const POINT*c){return (long long)(b->x-a->x)*(c->y-a->y)-(long long)(b->y-a->y)*(c->x-a->x);}
static void gm_scenery_roof(const POINT*world,const POINT*roof,const long long*depth,int m,U32 roof_col,U32 roof_rim){
 int left[256],n=m,i,j,guard=0,sign,convex=1;long long area=0,zmin=depth[0];
 for(i=0;i<m;i++){left[i]=i;area+=(long long)world[i].x*world[(i+1)%m].y-(long long)world[(i+1)%m].x*world[i].y;if(depth[i]<zmin)zmin=depth[i];}sign=area>=0?1:-1;
 /* Fast single-polygon roof with crisp parapet rim for convex <=6-gon buildings (most post structures). */
 if(m>=3&&m<=6){
  for(i=0;i<m;i++)if(sign*gm_scenery_cross(&world[(i+m-1)%m],&world[i],&world[(i+1)%m])<0){convex=0;break;}
  if(convex&&gm_scenery_count<GM_SCENE_FACES){
   GM_SCENE_FACE*f=&gm_scenery[gm_scenery_count++];
   f->n=m;f->z=(int)zmin-1;f->color=roof_col;f->edge=roof_rim;
   for(i=0;i<m;i++)f->p[i]=roof[i];
   return;
  }
 }
 while(n>=3&&guard++<m*m&&gm_scenery_count<GM_SCENE_FACES){int found=0;
  for(i=0;i<n;i++){int a=left[(i+n-1)%n],b=left[i],c=left[(i+1)%n],blocked=0;
   if(sign*gm_scenery_cross(&world[a],&world[b],&world[c])<=0)continue;
   for(j=0;j<n;j++){int q=left[j];if(q==a||q==b||q==c)continue;
    if(sign*gm_scenery_cross(&world[a],&world[b],&world[q])>=0&&sign*gm_scenery_cross(&world[b],&world[c],&world[q])>=0&&sign*gm_scenery_cross(&world[c],&world[a],&world[q])>=0){blocked=1;break;}}
   if(!blocked){GM_SCENE_FACE*f=&gm_scenery[gm_scenery_count++];f->n=3;f->z=(int)zmin-1;f->color=roof_col;f->edge=roof_col;f->p[0]=roof[a];f->p[1]=roof[b];f->p[2]=roof[c];for(j=i;j<n-1;j++)left[j]=left[j+1];n--;found=1;break;}
  }if(!found)break;
 }
}
/* Satellite-referenced architectural classification for Fort Gordon & regional buildings. */
static void gm_scenery_bldg_style(int clat,int clon,long long area_m2,int*out_h,U32*out_roof,U32*out_rim,U32*out_wall,int*out_gloss){
 int night=gm_map_style==2,on_fg=clat>=33385000&&clat<=33445000&&clon>=-82195000&&clon<=-82105000;
 U32 hhash=(U32)clat*2654435761u^(U32)clon*2246822519u;
 int h=74,gloss=0;U32 rc=gm_theme(GM_T_ROOF),wc=gm_theme(GM_T_WALL_LIGHT);
 if(on_fg){
  int is_med=clat>=33428500&&clat<=33433600&&clon>=-82128800&&clon<=-82122200;
  int is_barracks=(clat>=33420800&&clat<=33426800&&clon>=-82168500&&clon<=-82136500)
                ||(clat>=33416200&&clat<=33419800&&clon>=-82161500&&clon<=-82141500)
                ||(clat>=33427000&&clat<=33431000&&clon>=-82137800&&clon<=-82132500);
  int is_cyber=(clat>=33410500&&clat<=33416500&&clon>=-82173500&&clon<=-82164500)
             ||(clat>=33426800&&clat<=33430800&&clon>=-82159500&&clon<=-82137500);
  if(is_med){
   h=area_m2>2200?155:area_m2>700?108:76;gloss=1;
   rc=night?rgb(44,58,68):rgb(86,98,108);
   wc=night?rgb(76,94,102):rgb(224,222,212);
  }else if(is_barracks&&area_m2>=260){
   h=area_m2>1300?98:area_m2>550?86:68;
   rc=night?rgb(94,62,58):rgb(174,90,72);
   wc=night?rgb(74,84,88):rgb(222,212,196);
  }else if(is_cyber&&area_m2>=500){
   h=area_m2>2000?118:94;gloss=1;
   rc=night?rgb(78,96,104):rgb(236,240,242);
   wc=night?rgb(66,84,94):rgb(206,216,222);
  }else if(area_m2>=1400){
   h=area_m2>3500?104:86;gloss=1;
   rc=night?rgb(74,92,98):rgb(228,232,230);
   wc=night?rgb(68,84,90):rgb(212,215,208);
  }else if(area_m2>=380){
   h=68+(int)(hhash%18u);
   if((hhash&3u)==0){rc=night?rgb(82,66,64):rgb(154,104,88);wc=night?rgb(70,82,86):rgb(218,210,196);}
   else if((hhash&3u)==1){rc=night?rgb(62,78,86):rgb(162,172,176);wc=night?rgb(66,82,88):rgb(214,218,214);}
   else{rc=night?rgb(72,88,94):rgb(212,214,206);wc=night?rgb(64,80,86):rgb(206,208,198);}
  }else{
   h=48+(int)(hhash%14u);
   if((hhash&1u)==0){rc=night?rgb(64,74,78):rgb(138,132,124);wc=night?rgb(68,80,84):rgb(224,218,204);}
   else{rc=night?rgb(70,78,82):rgb(156,144,130);wc=night?rgb(64,78,82):rgb(218,212,198);}
  }
 }else{
  h=area_m2>3500?142:area_m2>1500?106:area_m2>500?80:56+(int)(hhash%14u);
  if(area_m2>2200){gloss=1;rc=night?rgb(68,86,96):rgb(212,218,222);wc=night?rgb(62,80,90):rgb(202,210,214);}
  else if((hhash&3u)==0){rc=night?rgb(74,84,90):rgb(196,192,182);wc=night?rgb(64,78,84):rgb(214,210,200);}
  else{rc=gm_theme(GM_T_ROOF);wc=gm_theme(GM_T_WALL_LIGHT);}
 }
 if(!gm_map_style)h=h*10/9;
 *out_h=h;*out_roof=rc;
 *out_rim=gm_theme_mix(rc,night?rgb(28,38,44):rgb(72,78,84),28);
 *out_wall=wc;*out_gloss=gloss;
}
static void gm_map_scenery3d(H dc,const GM_MAP_CAM*k,int cty,int ctx){
 static POINT world[256];static long long rr[256],zz[256];static int order[GM_SCENE_FACES];
 int ty,tx,i,j,hyb=gm_aerial_visible;gm_scenery_count=gm_map_buildings3=gm_map_trees3=0;
 /* 3x3 tile window + 4-plane frustum cull: skips 3-5 unseen tiles behind/beside camera before decode! */
 for(ty=cty-1;ty<=cty+1;ty++)for(tx=ctx-1;tx<=ctx+1;tx++){
  GM_MAP_SLOT*s;const unsigned char*b;U32 p=2,end,nl,line,size=gm_map_lv[2].size;long long ox,oy;
  if(!gm_map_tile_in_frustum(k,ty,tx,size,GM_SCENE_MAX_Z))continue;
  s=gm_map_tile(2,ty,tx);
  if(!s)continue;b=s->raw;end=s->len;nl=b[0]|b[1]<<8;ox=(long long)gm_map_minlon+(long long)tx*size;oy=(long long)gm_map_minlat+(long long)ty*size;
  for(line=0;line<nl&&p+4<=end;line++){U32 n,q;p+=4;n=gm_map_varint(b,&p,end);for(q=0;q<n*2&&p<end;q++)gm_map_varint(b,&p,end);}
  if(p+2<=end){U32 na=b[p]|b[p+1]<<8,a;p+=2;
   for(a=0;a<na&&p<end;a++){int kind=b[p++],x=0,y=0,m=0,valid=1,all_left=1,all_right=1;U32 n=gm_map_varint(b,&p,end),q;
    if((kind!=8&&kind!=3)||(hyb&&kind==3)){for(q=0;q<n*2&&p<end;q++)gm_map_varint(b,&p,end);continue;}
    for(q=0;q<n&&p<end;q++){x+=gm_map_unzz(gm_map_varint(b,&p,end));y+=gm_map_unzz(gm_map_varint(b,&p,end));
     if(m>=256){valid=0;continue;}
     world[m].x=(int)(ox+(((long long)x*size)>>12));world[m].y=(int)(oy+(((long long)y*size)>>12));
     gm_map_to_cam(k,world[m].y,world[m].x,&rr[m],&zz[m]);
     if(kind==8){
      if(zz[m]<180||zz[m]>GM_SCENE_MAX_Z)valid=0;
      else{if(rr[m]*3>=-(zz[m]*2+300))all_left=0;if(rr[m]*3<=(zz[m]*2+300))all_right=0;}
     }
     m++;
    }
    if(m>1&&world[0].x==world[m-1].x&&world[0].y==world[m-1].y)m--;
    if(!valid||m<3||(kind==8&&(all_left||all_right)))continue;
    if(kind==8&&gm_map_buildings3<GM_SCENE_MAX_BLDG){
     int h,sign,gloss;POINT roof[256];U32 rcol,rrim,wbase,wshade;long long sumx=0,sumy=0,area2=0,area_m2;
     for(i=0;i<m;i++){int nxt=(i+1)%m;sumx+=world[i].x;sumy+=world[i].y;
      area2+=(long long)(world[i].x-world[0].x)*(world[nxt].y-world[0].y)-(long long)(world[nxt].x-world[0].x)*(world[i].y-world[0].y);}
     sign=area2>=0?1:-1;if(area2<0)area2=-area2;
     area_m2=area2/196;
     gm_scenery_bldg_style((int)(sumy/m),(int)(sumx/m),area_m2,&h,&rcol,&rrim,&wbase,&gloss);
     for(i=0;i<m;i++){roof[i].x=gm_map_proj_x(k,rr[i],zz[i]);roof[i].y=gm_map_proj_y(k,zz[i])-(int)((long long)GM_MAP_F*h/zz[i]);}
     if(!gm_map_onscreen(roof,m))continue;
     wshade=gm_map_style==2?rgb(24,36,44):rgb(66,76,84);
     /* Cast grounded drop shadow in vector shader mode (satellite imagery already carries natural ground shadows). */
     if(gm_map_shader&&!hyb&&m>=3&&m<=6&&gm_scenery_count<GM_SCENE_FACES){
      long long shr=(long long)h*55/100,shz=(long long)h*42/100;
      long long sx[6],sz[6],sumz=0;int sok=1;
      for(i=0;i<m;i++){sx[i]=rr[i]+shr;sz[i]=zz[i]+shz;sumz+=zz[i];if(sz[i]<180){sok=0;break;}}
      if(sok){U32 shcol=gm_map_style==2?rgb(18,28,34):rgb(144,154,148);
       int oldc=gm_scenery_count;gm_scenery_face(k,sx,sz,m,0,shcol,shcol);
       if(gm_scenery_count>oldc)gm_scenery[oldc].z=(int)(sumz/m)+80;}
     }
     if(gm_map_shader){
      rcol=gm_scenery_shade(rcol,-24,-18,252,gloss);
      rrim=gm_theme_mix(rcol,gm_map_style==2?rgb(140,178,204):rgb(248,252,255),28);
     }
     for(i=0;i<m;i++){int next=(i+1)%m;GM_SCENE_FACE*f;long long x4[4]={rr[i],rr[next],rr[next],rr[i]},z4[4]={zz[i],zz[next],zz[next],zz[i]};int old=gm_scenery_count;
      /* Exact winding-based outward wall normal in camera space + backface cull (~50% fewer GDI Polygons!). */
      long long dr=rr[next]-rr[i],dz=zz[next]-zz[i],nx=sign*dz,ny=-sign*dr;
      long long mr=(rr[i]+rr[next])/2,mz=(zz[i]+zz[next])/2;
      U32 wcol,wedge;
      if(nx*mr+ny*mz>0)continue; /* wall faces away from camera (completely occluded by building) */
      if(gm_map_shader){
       unsigned long long len2=(unsigned long long)(nx*nx+ny*ny);
       int nnx=0,nny=-256;
       if(len2>0){U32 ln=gm_car_isqrt(len2);if(ln){nnx=(int)(nx*256/(long long)ln);nny=(int)(ny*256/(long long)ln);}}
       wcol=gm_scenery_shade(wbase,nnx,nny,22,gloss);
       wedge=gm_theme_mix(wcol,wshade,26);
      }else{
       long long dx=world[next].x-world[i].x,dy=world[next].y-world[i].y;
       long long wnx=sign*dy,wny=-sign*dx,ax=wnx<0?-wnx:wnx,ay=wny<0?-wny:wny,alen=ax>ay?ax+ay/2:ay+ax/2;
       int sun=alen?(int)((-wnx*170-wny*190)/alen):0;
       wcol=sun>110?gm_theme_mix(wbase,rgb(255,252,244),gm_map_style==2?6:14):sun>0?wbase:sun>-120?gm_theme_mix(wbase,wshade,16):gm_theme_mix(wbase,wshade,30);
       wedge=gm_theme_mix(wcol,wshade,24);
      }
      gm_scenery_face(k,x4,z4,4,0,wcol,wedge);
      if(gm_scenery_count>old){f=&gm_scenery[old];f->p[2].y-=(int)((long long)GM_MAP_F*h/zz[next]);f->p[3].y-=(int)((long long)GM_MAP_F*h/zz[i]);}
     }
     gm_scenery_roof(world,roof,zz,m,rcol,rrim);gm_map_buildings3++;
    }else if(kind==3&&gm_map_trees3<GM_SCENE_MAX_TREE){int minx=world[0].x,maxx=minx,miny=world[0].y,maxy=miny,gx,gy,step=300;
     for(i=1;i<m;i++){if(world[i].x<minx)minx=world[i].x;if(world[i].x>maxx)maxx=world[i].x;if(world[i].y<miny)miny=world[i].y;if(world[i].y>maxy)maxy=world[i].y;}
     if(minx<k->lon-12000)minx=k->lon-12000;if(maxx>k->lon+12000)maxx=k->lon+12000;if(miny<k->lat-12000)miny=k->lat-12000;if(maxy>k->lat+12000)maxy=k->lat+12000;
     if((maxx-minx)/step>20||(maxy-miny)/step>20)step=900;
     for(gy=(miny/step)*step;gy<=maxy&&gm_map_trees3<GM_SCENE_MAX_TREE;gy+=step)for(gx=(minx/step)*step;gx<=maxx&&gm_map_trees3<GM_SCENE_MAX_TREE;gx+=step){long long r,z;int x1=gx+step/3,y1=gy+step/3;if(gm_scenery_inside(x1,y1,world,m)){gm_map_to_cam(k,y1,x1,&r,&z);gm_scenery_tree(k,r,z,74+(unsigned)(x1^y1)%32);}}
    }
   }
  }
 }
 for(i=0;i<gm_scenery_count;i++)order[i]=i;
 for(i=1;i<gm_scenery_count;i++){int o=order[i],z=gm_scenery[o].z;for(j=i-1;j>=0&&gm_scenery[order[j]].z<z;j--)order[j+1]=order[j];order[j+1]=o;}
 /* Persistent cross-frame GDI brush/pen cache (zero CreateSolidBrush/DeleteObject churn per frame!). */
 {static U32 cc[96],ce[96];static H cb[96],cp[96];static int cn,cstyle=-1;int m;
  if(cstyle!=gm_map_style){for(m=0;m<cn;m++){if(cb[m])DeleteObject(cb[m]);if(cp[m])DeleteObject(cp[m]);}cn=0;cstyle=gm_map_style;}
  for(i=0;i<gm_scenery_count;i++){GM_SCENE_FACE*f=&gm_scenery[order[i]];
   int qz=(f->z/800)*800;U32 color=gm_theme_fog(f->color,qz),edge=f->edge==f->color?color:gm_theme_fog(f->edge,qz);H br=0,pn=0,ob,op;
   for(m=0;m<cn;m++)if(cc[m]==color&&ce[m]==edge){br=cb[m];pn=cp[m];break;}
   if(!br){br=CreateSolidBrush(color);pn=CreatePen(0,1,edge);if(br&&pn&&cn<96){cc[cn]=color;ce[cn]=edge;cb[cn]=br;cp[cn]=pn;cn++;}
    else{if(br&&pn){ob=SelectObject(dc,br);op=SelectObject(dc,pn);Polygon(dc,f->p,f->n);SelectObject(dc,op);SelectObject(dc,ob);}if(br)DeleteObject(br);if(pn)DeleteObject(pn);continue;}}
   ob=SelectObject(dc,br);op=SelectObject(dc,pn);Polygon(dc,f->p,f->n);SelectObject(dc,op);SelectObject(dc,ob);
  }
 }
}
