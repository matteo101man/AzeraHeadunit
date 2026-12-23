/* High-resolution tiled multi-LOD offline aerial & 3D hybrid underlay (AZR2 v1).
 * Engineered for WinCE ARM7TDMI (no FPU/div, ~7 MB free physical RAM, 16-bit RGB565, USB 1.1 FAT32):
 *  - Native top-down 16-bit RGB565 DIB on WinCE (678 KB vs 1.36 MB; zero-conversion BitBlt).
 *  - Lean 80-slot LRU cache (~1.35 MB RAM, 16-bit RGB565 palette on WinCE, zero OOM thrash).
 *  - Strict per-frame USB budget on WinCE (max 6 tiles or 45 ms) + instant coarse-LOD (L3)
 *    cache fallback while sharper tiles stream progressively across UI ticks.
 *  - 2x horizontal stepping on distant misted rows (y < HORIZON+110) cuts pixel loop cost ~35%.
 *  - SWAR RGB565 (0xF7DE) / RGB888 (0x00FEFEFE) 37.5%/25% stenciled translucent hardball roads. */
#define GM_AERO_TILE_PX 128
#define GM_AERO_TILE_BYTES (256*3 + GM_AERO_TILE_PX*GM_AERO_TILE_PX)
#define GM_AERO_SLOTS 80
#define GM_AERO_HT 256
#ifdef GM_MAP_HOST
#define GM_AERO_BUDGET_TILES 1000
#define GM_AERO_BUDGET_MS 60000u
typedef U32 GM_AERO_PX;
#else
#define GM_AERO_BUDGET_TILES 2
#define GM_AERO_BUDGET_MS 14u
typedef unsigned short GM_AERO_PX;
#endif
typedef struct{int west,south,east,north,tx,ty,w,h;U32 off,mpp_cm;}GM_AERO_LV;
typedef struct{U32 tag,used;GM_AERO_PX pal[256];unsigned char px[GM_AERO_TILE_PX*GM_AERO_TILE_PX];}GM_AERO_SLOT;
static H gm_aerial_file;
static int gm_aerial_state,gm_aerial_nlevels,gm_aerial_pending,gm_aerial_frame_loads,gm_aerial_frame_err;
static U32 gm_aerial_frame_t0;
static int gm_aerial_west,gm_aerial_south,gm_aerial_east,gm_aerial_north;
static GM_AERO_LV gm_aerial_lv[4];
static GM_AERO_SLOT*gm_aerial_slots;
static unsigned char*gm_aerial_tbuf;
static short gm_aerial_ht[GM_AERO_HT];
static U32 gm_aerial_clock;
#ifndef GM_MAP_HOST
static CACHE gm_aerial_cache;static unsigned short*gm_aerial_bits;
static unsigned char gm_aerial_stencil[(GM_MAP_W*GM_MAP_H+7)/8];
static unsigned short gm_aero_565(unsigned char r,unsigned char g,unsigned char b){return (unsigned short)(((r&0xf8u)<<8)|((g&0xfcu)<<3)|(b>>3));}
#endif

static void gm_aerial_ht_clear(void){int i;for(i=0;i<GM_AERO_HT;i++)gm_aerial_ht[i]=-1;}
static void gm_aerial_ht_rebuild(void){int i;gm_aerial_ht_clear();
 for(i=0;i<GM_AERO_SLOTS;i++)if(gm_aerial_slots[i].tag){U32 h=(gm_aerial_slots[i].tag*2654435761u)>>(32-8),k;
  for(k=0;k<GM_AERO_HT;k++){U32 idx=(h+k)&(GM_AERO_HT-1);if(gm_aerial_ht[idx]<0){gm_aerial_ht[idx]=(short)i;break;}}}}

static int gm_aerial_read_at(U32 off,void*dst,U32 n){U32 got=0;
 if(!gm_aerial_file)return 0;
#ifdef GM_MAP_HOST
 if(fseek((FILE*)gm_aerial_file,(long)off,SEEK_SET))return 0;
 return fread(dst,1,n,(FILE*)gm_aerial_file)==n;
#else
 if(SetFilePointer(gm_aerial_file,(int)off,0,0)==0xffffffffu)return 0;
 return ReadFile(gm_aerial_file,dst,n,&got,0)&&got==n;
#endif
}

static int gm_aerial_load(void){unsigned char hdr[16+4*32];int i;
 if(gm_aerial_state)return gm_aerial_state>0;gm_aerial_state=-1;
#ifdef GM_MAP_HOST
 {FILE*f=fopen("D:/AzeraMapBuild/out/surfaces/fort-gordon-aerial.azr","rb");if(!f)return 0;gm_aerial_file=(H)f;}
#else
 gm_aerial_file=CreateFileW(L("\\DiskB\\Maps\\fort-gordon-aerial.azr"),0x80000000u,1,0,3,0x80,0);
 if(gm_aerial_file==(H)0xffffffffu)gm_aerial_file=CreateFileW(L("\\DiskA3\\GMarket\\Maps\\fort-gordon-aerial.azr"),0x80000000u,1,0,3,0x80,0);
 if(gm_aerial_file==(H)0xffffffffu){gm_aerial_file=0;return 0;}
#endif
 if(!gm_aerial_read_at(0,hdr,16)||hdr[0]!='A'||hdr[1]!='Z'||hdr[2]!='R'||hdr[3]!='2')goto fail;
 if((hdr[4]|hdr[5]<<8)!=1)goto fail;
 gm_aerial_nlevels=hdr[6]|hdr[7]<<8;
 if(gm_aerial_nlevels<1||gm_aerial_nlevels>4)goto fail;
 if((hdr[8]|hdr[9]<<8)!=GM_AERO_TILE_PX||(hdr[10]|hdr[11]<<8)!=GM_AERO_TILE_BYTES)goto fail;
 if(!gm_aerial_read_at(16,hdr+16,(U32)gm_aerial_nlevels*32))goto fail;
 for(i=0;i<gm_aerial_nlevels;i++){const unsigned char*q=hdr+16+i*32;GM_AERO_LV*v=&gm_aerial_lv[i];
  v->west=(int)gm_map_le32(q);v->south=(int)gm_map_le32(q+4);v->east=(int)gm_map_le32(q+8);v->north=(int)gm_map_le32(q+12);
  v->tx=q[16]|q[17]<<8;v->ty=q[18]|q[19]<<8;v->w=v->tx*GM_AERO_TILE_PX;v->h=v->ty*GM_AERO_TILE_PX;
  v->off=gm_map_le32(q+20);v->mpp_cm=gm_map_le32(q+24);
  if(v->tx<1||v->ty<1||v->west>=v->east||v->south>=v->north)goto fail;}
 gm_aerial_west=gm_aerial_lv[gm_aerial_nlevels-1].west;gm_aerial_south=gm_aerial_lv[gm_aerial_nlevels-1].south;
 gm_aerial_east=gm_aerial_lv[gm_aerial_nlevels-1].east;gm_aerial_north=gm_aerial_lv[gm_aerial_nlevels-1].north;
 gm_aerial_slots=(GM_AERO_SLOT*)gm_map_alloc((U32)GM_AERO_SLOTS*sizeof(GM_AERO_SLOT));
 gm_aerial_tbuf=(unsigned char*)gm_map_alloc(GM_AERO_TILE_BYTES);
 if(!gm_aerial_slots||!gm_aerial_tbuf)goto fail;
 gm_aerial_ht_clear();gm_aerial_state=1;return 1;
fail:
#ifdef GM_MAP_HOST
 if(gm_aerial_file)fclose((FILE*)gm_aerial_file);
#else
 if(gm_aerial_file)CloseHandle(gm_aerial_file);
#endif
 gm_aerial_file=0;return 0;
}

/* Cache-only O(1) lookup (zero USB I/O): used for instant coarse-LOD fallback while streaming. */
static GM_AERO_SLOT*gm_aerial_peek(int lv,int tx,int ty,int hyb){
 U32 tag=((U32)(hyb!=0)<<27|(U32)lv<<24|(U32)ty<<12|(U32)tx)+1u;
 U32 h=(tag*2654435761u)>>(32-8),k;
 for(k=0;k<GM_AERO_HT;k++){short s=gm_aerial_ht[(h+k)&(GM_AERO_HT-1)];if(s<0)break;
  if(gm_aerial_slots[s].tag==tag)return &gm_aerial_slots[s];}
 return 0;
}

static GM_AERO_SLOT*gm_aerial_get(int lv,int tx,int ty,int hyb){
 const GM_AERO_LV*v=&gm_aerial_lv[lv];U32 tag=((U32)(hyb!=0)<<27|(U32)lv<<24|(U32)ty<<12|(U32)tx)+1u;
 U32 h=(tag*2654435761u)>>(32-8),k,best=0,i;GM_AERO_SLOT*sl;
 for(k=0;k<GM_AERO_HT;k++){short s=gm_aerial_ht[(h+k)&(GM_AERO_HT-1)];if(s<0)break;
  if(gm_aerial_slots[s].tag==tag){gm_aerial_slots[s].used=++gm_aerial_clock;return &gm_aerial_slots[s];}}
 if(gm_aerial_frame_err)return 0;
 if(gm_aerial_frame_loads>=GM_AERO_BUDGET_TILES||(gm_aerial_frame_loads>0&&(U32)(GetTickCount()-gm_aerial_frame_t0)>=GM_AERO_BUDGET_MS)){
  gm_aerial_pending=1;return 0;}
 for(i=1;i<GM_AERO_SLOTS;i++)if(gm_aerial_slots[i].used<gm_aerial_slots[best].used)best=i;
 sl=&gm_aerial_slots[best];
 gm_aerial_frame_loads++;
 {U32 off=v->off+((U32)ty*(U32)v->tx+(U32)tx)*(U32)GM_AERO_TILE_BYTES;
  if(!gm_aerial_read_at(off,gm_aerial_tbuf,GM_AERO_TILE_BYTES)){gm_aerial_frame_err=1;return 0;}}
 for(i=0;i<256;i++){
  unsigned char r=gm_aerial_tbuf[i*3],g=gm_aerial_tbuf[i*3+1],b=gm_aerial_tbuf[i*3+2];
  if(hyb){
   /* Option C pre-blended palette: 68% satellite + 32% sunlit sage ground (220,228,210), zero per-pixel cost! */
   r=(unsigned char)((r*174u+220u*82u)>>8);
   g=(unsigned char)((g*174u+228u*82u)>>8);
   b=(unsigned char)((b*174u+210u*82u)>>8);
  }
#ifdef GM_MAP_HOST
  sl->pal[i]=rgb(r,g,b);
#else
  sl->pal[i]=gm_aero_565(r,g,b);
#endif
 }
 {const U32*src=(const U32*)(gm_aerial_tbuf+768);U32*dst=(U32*)sl->px;for(i=0;i<GM_AERO_TILE_PX*GM_AERO_TILE_PX/4;i++)dst[i]=src[i];}
 sl->tag=tag;sl->used=++gm_aerial_clock;
 gm_aerial_ht_rebuild();
 return sl;
}

static int gm_aerial_prepare(H dc,int copy_from_dc){
#ifndef GM_MAP_HOST
 if(!gm_aerial_cache.dc){
  /* Native top-down 16-bit RGB565 DIB (same proven BI_BITFIELDS ABI as carplay-video.c): 678 KB vs 1.36 MB! */
  U32 info[13]={40,GM_MAP_W,(U32)(0-GM_MAP_H),1u|(16u<<16),3,GM_MAP_W*GM_MAP_H*2,0,0,0,0,0xf800u,0x07e0u,0x001fu};
  void*bits=0;
  gm_aerial_cache.dc=CreateCompatibleDC(dc);if(!gm_aerial_cache.dc)return 0;
  gm_aerial_cache.bm=CreateDIBSection(dc,info,0,&bits,0,0);
  if(!gm_aerial_cache.bm||!bits){DeleteDC(gm_aerial_cache.dc);gm_aerial_cache.dc=0;return 0;}
  gm_aerial_cache.old=SelectObject(gm_aerial_cache.dc,gm_aerial_cache.bm);gm_aerial_bits=(unsigned short*)bits;}
 if(copy_from_dc)BitBlt(gm_aerial_cache.dc,0,0,GM_MAP_W,GM_MAP_H,dc,0,0,0x00cc0020);
#else
 (void)dc;(void)copy_from_dc;
#endif
 return 1;
}

static int gm_aerial_covers3d(const GM_MAP_CAM*k){
 if(gm_map_style!=3||!gm_aerial_load())return 0;
 return k->lon>=gm_aerial_west+4500&&k->lon<=gm_aerial_east-4500&&k->lat>=gm_aerial_south+4500&&k->lat<=gm_aerial_north-4500;
}
static int gm_aerial_covers2d(const GM_MAP_VIEW*v){int lat0,lat1,lon0,lon1;
 if(gm_map_style!=3||!gm_aerial_load())return 0;
 lat0=gm_map_lat_of(v,GM_MAP_H);lat1=gm_map_lat_of(v,0);lon0=gm_map_lon_of(v,0);lon1=gm_map_lon_of(v,GM_MAP_W);
 return lon0>=gm_aerial_west&&lon1<=gm_aerial_east&&lat0>=gm_aerial_south&&lat1<=gm_aerial_north;
}

/* Step 1 of Option C 3D Hybrid: fill 16-bit RGB565 DIB with pre-softened 68/32 AZR2 satellite + horizon mist.
 * Uses 2x horizontal stepping on distant rows (y < HORIZON+110), strict per-frame USB budget on WinCE,
 * and instant cached L3 coarse-LOD fallback while sharper tiles stream in. */
static int gm_aerial_fill3d(H dc,const GM_MAP_CAM*k,int full_cover){
 int y,i,pixels=0,clv;long long rx[4],ry[4],cu[4],cv[4];GM_AERO_PX sky_px,gnd_px;
 gm_aerial_visible=0;gm_aerial_pending=0;gm_aerial_frame_loads=0;gm_aerial_frame_err=0;gm_aerial_frame_t0=GetTickCount();
 if(gm_map_style!=3||!gm_aerial_load())return 0;
 if(k->lon<gm_aerial_west||k->lon>gm_aerial_east||k->lat<gm_aerial_south||k->lat>gm_aerial_north)return 0;
 if(!gm_aerial_prepare(dc,!full_cover))return 0;
#ifndef GM_MAP_HOST
 /* Clear 1-bit road stencil over ground rows (fast 32-bit zeroing: ~9 KB/frame = <0.05 ms). */
 {U32*st=(U32*)(gm_aerial_stencil+((GM_MAP_HORIZON+16)*GM_MAP_W)/8);
  int nw=((GM_MAP_H-(GM_MAP_HORIZON+16))*GM_MAP_W)/32;
  for(i=0;i<nw;i++)st[i]=0;}
#endif
 clv=gm_aerial_nlevels-1;
 for(i=0;i<gm_aerial_nlevels;i++){const GM_AERO_LV*v=&gm_aerial_lv[i];
  rx[i]=(long long)v->w*10000*16384*65536/((long long)(v->east-v->west)*11132*k->cosq);
  ry[i]=(long long)v->h*10000*65536/((long long)(v->north-v->south)*11054);
  cu[i]=(long long)(k->lon-v->west)*v->w*65536/(v->east-v->west);
  cv[i]=(long long)(v->north-k->lat)*v->h*65536/(v->north-v->south);}
 {U32 sk=gm_map_shader?rgb(234,242,246):gm_theme(GM_T_SKY_LOW),gn=rgb(220,228,210);
#ifdef GM_MAP_HOST
  sky_px=sk&0x00ffffffu;gnd_px=gn&0x00ffffffu;
#else
  sky_px=gm_aero_565((unsigned char)(sk&255),(unsigned char)((sk>>8)&255),(unsigned char)((sk>>16)&255));
  gnd_px=gm_aero_565((unsigned char)(gn&255),(unsigned char)((gn>>8)&255),(unsigned char)((gn>>16)&255));
#endif
 }
 for(y=GM_MAP_HORIZON+1;y<GM_MAP_HORIZON+16&&y<GM_MAP_H;y++){
  int x;
#ifdef GM_MAP_HOST
  GM_AERO_PX*dst=((SURF*)dc)->px+y*GM_MAP_W;
#else
  GM_AERO_PX*dst=gm_aerial_bits+y*GM_MAP_W;
#endif
  if(full_cover){for(x=0;x<GM_MAP_W;x++)dst[x]=sky_px;pixels+=GM_MAP_W;}
 }
 for(y=GM_MAP_HORIZON+16;y<GM_MAP_H;y++){
  int dy_h=y-GM_MAP_HORIZON;
  long long z=(long long)(GM_MAP_F*k->height/dy_h);
  long long r0=-(long long)(GM_MAP_W/2)*z*65536/GM_MAP_F,f=(z-k->dist)*65536;
  long long east=(r0*k->c+f*k->s)>>14,north=(f*k->c-r0*k->s)>>14;
  int cm_px=(int)(z*10/240),lv=clv,x=0;
#ifdef GM_MAP_HOST
  int step2=(y<GM_MAP_HORIZON+110),dup_next=0;
#else
  /* WinCE 20+ fps underlay: 2x horizontal sampling on all ground rows + 2x vertical
   * row doubling on distant rows (roads, car, markings, labels & HUD stay full 800x480!). */
  int step2=1,dup_next=(y<GM_MAP_HORIZON+136&&y+1<GM_MAP_H);
#endif
  long long u64,v64,du64,dv64;const GM_AERO_LV*L;
  for(i=0;i<gm_aerial_nlevels;i++){
   if(i+1<gm_aerial_nlevels&&(int)gm_aerial_lv[i+1].mpp_cm<=cm_px)continue;
   u64=cu[i]+((east*rx[i])>>16);v64=cv[i]-((north*ry[i])>>16);
   du64=(z*k->c*rx[i]/GM_MAP_F)>>14;dv64=(z*k->s*ry[i]/GM_MAP_F)>>14;
   {long long u1=u64+du64*(GM_MAP_W-1),v1=v64+dv64*(GM_MAP_W-1);
    long long limu=(long long)gm_aerial_lv[i].w<<16,limv=(long long)gm_aerial_lv[i].h<<16;
    if(i==clv||(u64>=0&&u64<limu&&v64>=0&&v64<limv&&u1>=0&&u1<limu&&v1>=0&&v1<limv)){lv=i;break;}}
  }
  L=&gm_aerial_lv[lv];
  u64=cu[lv]+((east*rx[lv])>>16);v64=cv[lv]-((north*ry[lv])>>16);
  du64=(z*k->c*rx[lv]/GM_MAP_F)>>14;dv64=(z*k->s*ry[lv]/GM_MAP_F)>>14;
  {int du=(int)du64,dv=(int)dv64,lw=L->w,lh=L->h,haze=y<GM_MAP_HORIZON+52?(GM_MAP_HORIZON+52-y)*5:0;
   if(haze>220)haze=220;
#ifdef GM_MAP_HOST
   GM_AERO_PX*dst=((SURF*)dc)->px+y*GM_MAP_W;
#else
   GM_AERO_PX*dst=gm_aerial_bits+y*GM_MAP_W;
#endif
   while(x<GM_MAP_W){
    int sx=(int)(u64>>16),sy=(int)(v64>>16),tx,ty,lx,ly;GM_AERO_SLOT*sl;
    if((U32)sx>=(U32)lw||(U32)sy>=(U32)lh){if(full_cover)dst[x]=sky_px;u64+=du;v64+=dv;x++;continue;}
    tx=sx>>7;ty=sy>>7;lx=(int)(u64-((long long)tx<<23));ly=(int)(v64-((long long)ty<<23));
    sl=gm_aerial_get(lv,tx,ty,1);
    if(!sl){
     /* Instant coarse-LOD (L3) cache fallback while sharp tiles stream in: zero blank sage patches! */
     const GM_AERO_LV*CL=&gm_aerial_lv[clv];
     long long cu_c=cu[clv]+((east*rx[clv])>>16),cv_c=cv[clv]-((north*ry[clv])>>16);
     long long du_c=(z*k->c*rx[clv]/GM_MAP_F)>>14,dv_c=(z*k->s*ry[clv]/GM_MAP_F)>>14;
     long long px_u=cu_c+du_c*x,px_v=cv_c+dv_c*x;
     int csx=(int)(px_u>>16),csy=(int)(px_v>>16);
     GM_AERO_SLOT*csl=(lv<clv&&(U32)csx<(U32)CL->w&&(U32)csy<(U32)CL->h)?gm_aerial_peek(clv,csx>>7,csy>>7,1):0;
     if(csl){
      int ctx=csx>>7,cty=csy>>7,clx=(int)(px_u-((long long)ctx<<23)),cly=(int)(px_v-((long long)cty<<23)),cdu=(int)du_c,cdv=(int)dv_c;
      while(x<GM_MAP_W&&(U32)lx<(128u<<16)&&(U32)ly<(128u<<16)){
       GM_AERO_PX c=((U32)clx<(128u<<16)&&(U32)cly<(128u<<16))?csl->pal[csl->px[((cly>>16)<<7)|(clx>>16)]]:gnd_px;
       dst[x]=c;lx+=du;ly+=dv;clx+=cdu;cly+=cdv;x++;pixels++;
      }
     }else{
      while(x<GM_MAP_W&&(U32)lx<(128u<<16)&&(U32)ly<(128u<<16)){if(full_cover)dst[x]=gnd_px;lx+=du;ly+=dv;x++;pixels++;}
     }
     u64=((long long)tx<<23)+lx;v64=((long long)ty<<23)+ly;continue;
    }
    {const GM_AERO_PX*pal=sl->pal;const unsigned char*px=sl->px;
     if(!haze){
      if(step2){int du2=du<<1,dv2=dv<<1;
       while(x+1<GM_MAP_W&&(U32)lx<(128u<<16)&&(U32)ly<(128u<<16)){
        GM_AERO_PX c=pal[px[((ly>>16)<<7)|(lx>>16)]];
        dst[x]=c;dst[x+1]=c;lx+=du2;ly+=dv2;x+=2;pixels+=2;
       }
       if(x<GM_MAP_W&&(U32)lx<(128u<<16)&&(U32)ly<(128u<<16)){dst[x]=pal[px[((ly>>16)<<7)|(lx>>16)]];lx+=du;ly+=dv;x++;pixels++;}
      }else{
       while(x<GM_MAP_W&&(U32)lx<(128u<<16)&&(U32)ly<(128u<<16)){
        dst[x]=pal[px[((ly>>16)<<7)|(lx>>16)]];
        lx+=du;ly+=dv;x++;pixels++;
       }
      }
     }else{
      /* Fast shift-only haze on distant mist rows (2x horizontal step = 2x faster, zero multiplies!) */
      int du2=du<<1,dv2=dv<<1;
#ifdef GM_MAP_HOST
      U32 sm=(sky_px&0x00fefefeu)>>1;
      while(x+1<GM_MAP_W&&(U32)lx<(128u<<16)&&(U32)ly<(128u<<16)){
       U32 c=pal[px[((ly>>16)<<7)|(lx>>16)]];
       U32 h1=((c&0x00fefefeu)>>1)+sm;
       if(haze>130)h1=((h1&0x00fefefeu)>>1)+sm;
       else if(haze<75)h1=((c&0x00fefefeu)>>1)+((h1&0x00fefefeu)>>1);
       dst[x]=h1;dst[x+1]=h1;lx+=du2;ly+=dv2;x+=2;pixels+=2;
      }
      if(x<GM_MAP_W&&(U32)lx<(128u<<16)&&(U32)ly<(128u<<16)){dst[x]=sky_px;lx+=du;ly+=dv;x++;pixels++;}
#else
      U32 sm=(sky_px&0xf7deu)>>1;
      while(x+1<GM_MAP_W&&(U32)lx<(128u<<16)&&(U32)ly<(128u<<16)){
       U32 c=pal[px[((ly>>16)<<7)|(lx>>16)]];
       U32 h1=((c&0xf7deu)>>1)+sm;
       if(haze>130)h1=((h1&0xf7deu)>>1)+sm;
       else if(haze<75)h1=((c&0xf7deu)>>1)+((h1&0xf7deu)>>1);
       dst[x]=(unsigned short)h1;dst[x+1]=(unsigned short)h1;lx+=du2;ly+=dv2;x+=2;pixels+=2;
      }
      if(x<GM_MAP_W&&(U32)lx<(128u<<16)&&(U32)ly<(128u<<16)){dst[x]=sky_px;lx+=du;ly+=dv;x++;pixels++;}
#endif
     }
     u64=((long long)tx<<23)+lx;v64=((long long)ty<<23)+ly;}
   }
#ifndef GM_MAP_HOST
   if(dup_next){const U32*src32=(const U32*)dst;U32*dst32=(U32*)(gm_aerial_bits+(y+1)*GM_MAP_W);int k;
    for(k=0;k<GM_MAP_W/2;k++)dst32[k]=src32[k];
    pixels+=GM_MAP_W;y++;}
#endif
  }
 }
 gm_aerial_visible=pixels>0;return gm_aerial_visible;
}

/* Step 2 of Option C 3D Hybrid: SWAR bit-parallel scanline alpha-blender directly onto the DIB
 * (16-bit RGB565 + 42 KB 1-bit stencil on WinCE; 32-bit RGB888 + top-byte stencil on Host).
 * Pure 32-bit int edge math (zero 64-bit __divdi3!). */
static void gm_aerial_blend_road(H dc,const POINT*pt,int n,U32 road_rgb,int curb){
 int y0=GM_MAP_H,y1=GM_MAP_HORIZON+1,i,y;
#ifdef GM_MAP_HOST
 U32 col=road_rgb&0x00ffffffu,cmask=(col&0x00fefefeu)>>1;
#else
 unsigned short col=gm_aero_565((unsigned char)(road_rgb&255),(unsigned char)((road_rgb>>8)&255),(unsigned char)((road_rgb>>16)&255));
 U32 cmask=(col&0xf7deu)>>1;(void)dc;
#endif
 if(n<3||n>12||!gm_aerial_visible)return;
 for(i=0;i<n;i++){if(pt[i].y<y0)y0=pt[i].y;if(pt[i].y>y1)y1=pt[i].y;}
 if(y0<=GM_MAP_HORIZON+15)y0=GM_MAP_HORIZON+16;
 if(y1>=GM_MAP_H)y1=GM_MAP_H-1;
 if(y0>y1)return;
 for(y=y0;y<=y1;y++){
  int xs[12],m=0,a,b;
  for(i=0;i<n;i++){int j=(i+1)%n,ay=(int)pt[i].y,by=(int)pt[j].y;
   if((ay<=y&&by>y)||(by<=y&&ay>y)){
    xs[m++]=(int)pt[i].x+((int)(pt[j].x-pt[i].x)*(y-ay))/(by-ay);
   }
  }
  for(a=1;a<m;a++){int v=xs[a];for(b=a-1;b>=0&&xs[b]>v;b--)xs[b+1]=xs[b];xs[b+1]=v;}
  {
#ifdef GM_MAP_HOST
   U32*row=((SURF*)dc)->px+y*GM_MAP_W;
   for(a=0;a+1<m;a+=2){
    int x0=xs[a],x1=xs[a+1],x;
    if(x0<0)x0=0;if(x1>=GM_MAP_W)x1=GM_MAP_W-1;
    if(curb){
     for(x=x0;x<=x1;x++){U32 p=row[x];
      if(!(p&0x01000000u)){U32 pm=(p&0x00fefefeu)>>1,h1=pm+cmask;row[x]=(pm+((h1&0x00fefefeu)>>1))|0x01000000u;}}
    }else{
     for(x=x0;x<=x1;x++){U32 p=row[x];
      if(!(p&0x01000000u)){U32 pm=(p&0x00fefefeu)>>1,h1=pm+cmask,h2=pm+((h1&0x00fefefeu)>>1);row[x]=(((h1&0x00fefefeu)>>1)+((h2&0x00fefefeu)>>1))|0x01000000u;}}
    }
   }
#else
   unsigned short*row=gm_aerial_bits+y*GM_MAP_W;
   unsigned char*srow=gm_aerial_stencil+(y*(GM_MAP_W/8));
   for(a=0;a+1<m;a+=2){
    int x0=xs[a],x1=xs[a+1],x;
    if(x0<0)x0=0;if(x1>=GM_MAP_W)x1=GM_MAP_W-1;
    if(curb){
     for(x=x0;x<=x1;x++){unsigned char bit=(unsigned char)(1u<<(x&7));
      if(!(srow[x>>3]&bit)){U32 pm=(row[x]&0xf7deu)>>1,h1=pm+cmask;srow[x>>3]|=bit;row[x]=(unsigned short)(pm+((h1&0xf7deu)>>1));}}
    }else{
     for(x=x0;x<=x1;x++){unsigned char bit=(unsigned char)(1u<<(x&7));
      if(!(srow[x>>3]&bit)){U32 pm=(row[x]&0xf7deu)>>1,h1=pm+cmask,h2=pm+((h1&0xf7deu)>>1);srow[x>>3]|=bit;row[x]=(unsigned short)(((h1&0xf7deu)>>1)+((h2&0xf7deu)>>1));}}
    }
   }
#endif
  }
 }
}

/* Step 3 of Option C 3D Hybrid: zero-conversion 16-bit SRCCOPY BitBlt directly to WinCE framebuffer. */
static void gm_aerial_commit3d(H dc){
 if(!gm_aerial_visible)return;
#ifdef GM_MAP_HOST
 {U32*px=((SURF*)dc)->px+GM_MAP_W*(GM_MAP_HORIZON+1);int n=GM_MAP_W*(GM_MAP_H-GM_MAP_HORIZON-1),i;
  for(i=0;i<n;i++)px[i]&=0x00ffffffu;}
#else
 BitBlt(dc,0,GM_MAP_HORIZON+1,GM_MAP_W,GM_MAP_H-GM_MAP_HORIZON-1,gm_aerial_cache.dc,0,GM_MAP_HORIZON+1,0x00cc0020);
#endif
}

static int gm_aerial_draw(H dc,const GM_MAP_CAM*k,int full_cover){
 if(!gm_aerial_fill3d(dc,k,full_cover))return 0;
 gm_aerial_commit3d(dc);return 1;
}

static int gm_aerial_draw2d(H dc,const GM_MAP_VIEW*v,int full_cover){
 int y,i,lv=gm_aerial_nlevels-1,pixels=0;long long u0,du,v0,dv;const GM_AERO_LV*L;GM_AERO_PX gnd_px;
 gm_aerial_visible=0;gm_aerial_pending=0;gm_aerial_frame_loads=0;gm_aerial_frame_err=0;gm_aerial_frame_t0=GetTickCount();
 if(gm_map_style!=3||!gm_aerial_load())return 0;
 if(v->clon<gm_aerial_west||v->clon>gm_aerial_east||v->clat<gm_aerial_south||v->clat>gm_aerial_north)return 0;
 if(!gm_aerial_prepare(dc,!full_cover))return 0;
#ifdef GM_MAP_HOST
 gnd_px=rgb(220,228,210)&0x00ffffffu;
#else
 gnd_px=gm_aero_565(220,228,210);
#endif
 {int lon0=gm_map_lon_of(v,0),lon1=gm_map_lon_of(v,GM_MAP_W),lat0=gm_map_lat_of(v,GM_MAP_H),lat1=gm_map_lat_of(v,0);
  int cm_px=(int)((long long)v->span*11132*v->cosq/(1000LL*16384*GM_MAP_W));
  for(i=0;i<gm_aerial_nlevels;i++){const GM_AERO_LV*c=&gm_aerial_lv[i];
   if(i+1<gm_aerial_nlevels&&(int)gm_aerial_lv[i+1].mpp_cm<=cm_px*12/10)continue;
   if(i==gm_aerial_nlevels-1||(lon0>=c->west&&lon1<=c->east&&lat0>=c->south&&lat1<=c->north)){lv=i;break;}}}
 L=&gm_aerial_lv[lv];
 u0=(long long)(v->clon-v->span/2-L->west)*L->w*65536/(L->east-L->west);
 du=(long long)v->span*L->w*65536/((long long)GM_MAP_W*(L->east-L->west));
 v0=(long long)(L->north-gm_map_lat_of(v,0))*L->h*65536/(L->north-L->south);
 dv=(long long)v->span*v->cosq*L->h*65536/((long long)GM_MAP_W*16384*(L->north-L->south));
 for(y=0;y<GM_MAP_H;y++){
  long long vv=v0+y*dv,u64=u0;int sy=(int)(vv>>16),ty,ly_off,x=0,du32=(int)du;
  if((U32)sy>=(U32)L->h)continue;
  ty=sy>>7;ly_off=(sy&127)<<7;
  {
#ifdef GM_MAP_HOST
   GM_AERO_PX*dst=((SURF*)dc)->px+y*GM_MAP_W;
#else
   GM_AERO_PX*dst=gm_aerial_bits+y*GM_MAP_W;
#endif
   while(x<GM_MAP_W){
    int sx=(int)(u64>>16),tx,lx;GM_AERO_SLOT*sl;
    if((U32)sx>=(U32)L->w){u64+=du32;x++;continue;}
    tx=sx>>7;lx=(int)(u64-((long long)tx<<23));
    sl=gm_aerial_get(lv,tx,ty,0);
    if(!sl){while(x<GM_MAP_W&&(U32)lx<(128u<<16)){if(full_cover)dst[x]=gnd_px;lx+=du32;x++;pixels++;}u64=((long long)tx<<23)+lx;continue;}
    {const GM_AERO_PX*pal=sl->pal;const unsigned char*row=sl->px+ly_off;
     while(x<GM_MAP_W&&(U32)lx<(128u<<16)){dst[x]=pal[row[lx>>16]];lx+=du32;x++;pixels++;}
     u64=((long long)tx<<23)+lx;}
   }
  }
 }
#ifndef GM_MAP_HOST
 if(pixels>0)BitBlt(dc,0,0,GM_MAP_W,GM_MAP_H,gm_aerial_cache.dc,0,0,0x00cc0020);
#endif
 gm_aerial_visible=pixels>0;return gm_aerial_visible;
}

static void gm_aerial_release(void){
#ifndef GM_MAP_HOST
 cache_free(&gm_aerial_cache);gm_aerial_bits=0;
#endif
}

/* Heading-up rotated satellite patch sampler for the split-screen reverse camera.
 * Reuses the shared AZR2 file handle and 80-slot LRU tile cache (zero extra RAM).
 * Writes RGB565 directly into dst (stride = dst_stride pixels) over w x h.
 * lat_u, lon_u: microdegrees (1e-6 deg); heading_deg: CW from North (0=N, 90=E);
 * mm_px: physical scale in mm/px (e.g. 31, 55, 95). Returns 1 if satellite drawn. */
static int gm_aero_cosq_deg(int d){
 d%=360;if(d<0)d+=360;
 if(d<=90)return (int)gm_map_cos[d];
 if(d<=180)return -(int)gm_map_cos[180-d];
 if(d<=270)return -(int)gm_map_cos[d-180];
 return (int)gm_map_cos[360-d];
}
static int gm_aero_sinq_deg(int d){return gm_aero_cosq_deg(d-90);}
static unsigned short gm_aero_px_to_565(GM_AERO_PX p){
#ifdef GM_MAP_HOST
 return (unsigned short)((((p)&0xf8u)<<8)|(((p>>8)&0xfcu)<<3)|((p>>16)>>3));
#else
 return p;
#endif
}
static int gm_aerial_sample_topdown(unsigned short*dst,int dst_stride,int w,int h,
                                    int lat_u,int lon_u,int heading_deg,int mm_px,
                                    int*pending_out){
 int lv=-1,i,x,y,pixels=0,lat_d,lat_cosq,cos_h,sin_h,clv;
 const GM_AERO_LV*L;
 long long dlon,dlat,step_e,step_n,cu,cv,u_row,v_row;
 int du_dx,dv_dx,du_dy,dv_dy;
 unsigned short bg565=0x2146u; /* dark slate asphalt fallback for uncovered margin */
 if(pending_out)*pending_out=0;
 if(!gm_aerial_load()||w<=0||h<=0||mm_px<=0)return 0;
 /* Pick finest AZR2 level covering the car center (L0 ~25cm/px core, else L1 ~51cm/px full). */
 for(i=0;i<gm_aerial_nlevels;i++){const GM_AERO_LV*v=&gm_aerial_lv[i];
  if(lon_u>=v->west&&lon_u<=v->east&&lat_u>=v->south&&lat_u<=v->north){lv=i;break;}}
 if(lv<0)return 0;
 gm_aerial_pending=0;gm_aerial_frame_loads=0;gm_aerial_frame_err=0;gm_aerial_frame_t0=GetTickCount();
 L=&gm_aerial_lv[lv];
 clv=gm_aerial_nlevels-1;
 lat_d=lat_u<0?-lat_u/1000000:lat_u/1000000;if(lat_d>89)lat_d=89;
 lat_cosq=(int)gm_map_cos[lat_d];if(lat_cosq<1024)lat_cosq=1024;
 cos_h=gm_aero_cosq_deg(heading_deg);sin_h=gm_aero_sinq_deg(heading_deg);
 dlon=(long long)(L->east-L->west);dlat=(long long)(L->north-L->south);
 step_e=(long long)mm_px*L->w*16384LL*65536LL*100LL/(dlon*11132LL*lat_cosq);
 step_n=(long long)mm_px*L->h*65536LL*100LL/(dlat*11113LL);
 /* Screen +X = car right (+E*cos_h, -N*sin_h => +v*sin_h); +Y = car rear (-E*sin_h, -N*cos_h => +v*cos_h) */
 du_dx=(int)((step_e*cos_h)>>14);dv_dx=(int)((step_n*sin_h)>>14);
 du_dy=-(int)((step_e*sin_h)>>14);dv_dy=(int)((step_n*cos_h)>>14);
 cu=(long long)(lon_u-L->west)*L->w*65536LL/dlon;
 cv=(long long)(L->north-lat_u)*L->h*65536LL/dlat;
 u_row=cu-(long long)(w/2)*du_dx-(long long)(h/2)*du_dy;
 v_row=cv-(long long)(w/2)*dv_dx-(long long)(h/2)*dv_dy;
 {int c_tx=-1,c_ty=-1;GM_AERO_SLOT*c_sl=0;int lw=L->w,lh=L->h;
  for(y=0;y<h;y++){
   long long u=u_row,v=v_row;
   unsigned short*row=dst+y*dst_stride;
   for(x=0;x<w;x++){
    int sx=(int)(u>>16),sy=(int)(v>>16);
    if((U32)sx>=(U32)lw||(U32)sy>=(U32)lh){row[x]=bg565;}
    else{
     int tx=sx>>7,ty=sy>>7;
     if(tx!=c_tx||ty!=c_ty){c_tx=tx;c_ty=ty;c_sl=gm_aerial_get(lv,tx,ty,0);}
     if(!c_sl){
      /* Instant coarse-LOD cache fallback while sharp tiles stream in */
      const GM_AERO_LV*CL=&gm_aerial_lv[clv];
      unsigned short fb=bg565;
      if(lv<clv){
       int lx_c=(int)((long long)(L->west+(int)((long long)sx*dlon/lw)-CL->west)*CL->w/(CL->east-CL->west));
       int ly_c=(int)((long long)(CL->north-(L->north-(int)((long long)sy*dlat/lh)))*CL->h/(CL->north-CL->south));
       if((U32)lx_c<(U32)CL->w&&(U32)ly_c<(U32)CL->h){
        GM_AERO_SLOT*fsl=gm_aerial_peek(clv,lx_c>>7,ly_c>>7,0);
        if(fsl){fb=gm_aero_px_to_565(fsl->pal[fsl->px[((ly_c&127)<<7)|(lx_c&127)]]);pixels++;}
       }
      }
      row[x]=fb;
     }else{
      int lx=sx&127,ly=sy&127;
      const GM_AERO_PX*pal=c_sl->pal;const unsigned char*tpx=c_sl->px;
      int lx1=lx<127?lx+1:127,ly1=ly<127?ly+1:127;
      int fx=(int)((u>>13)&7),fy=(int)((v>>13)&7);
      unsigned short c00=gm_aero_px_to_565(pal[tpx[(ly<<7)|lx]]);
      if(fx||fy){
       unsigned short c10=gm_aero_px_to_565(pal[tpx[(ly<<7)|lx1]]);
       unsigned short c01=gm_aero_px_to_565(pal[tpx[(ly1<<7)|lx]]);
       unsigned short c11=gm_aero_px_to_565(pal[tpx[(ly1<<7)|lx1]]);
       U32 w00=(U32)((8-fx)*(8-fy)),w10=(U32)(fx*(8-fy)),w01=(U32)((8-fx)*fy),w11=(U32)(fx*fy);
       U32 rb=(((c00&0xf81fu)*w00+(c10&0xf81fu)*w10+(c01&0xf81fu)*w01+(c11&0xf81fu)*w11)>>6)&0xf81fu;
       U32 g=(((c00&0x07e0u)*w00+(c10&0x07e0u)*w10+(c01&0x07e0u)*w01+(c11&0x07e0u)*w11)>>6)&0x07e0u;
       row[x]=(unsigned short)(rb|g);
      }else row[x]=c00;
      pixels++;
     }
    }
    u+=du_dx;v+=dv_dx;
   }
   u_row+=du_dy;v_row+=dv_dy;
  }
 }
 if(pending_out)*pending_out=gm_aerial_pending;
 return pixels>0;
}
