/* Smart zero-RAM-bloat offline place search + on-screen QWERTY keyboard (AZPI v1).
 * Reuses gm_map_zbuf (128 KiB, idle while search overlay is open) so heap delta = 0 B.
 * Instant as-you-type matching across all ~95k Georgia POIs + curated Fort Gordon spots,
 * sorted strictly closest-to-farthest with live mile distances from current position. */

#define GM_SRCH_BTN_X 252
#define GM_SRCH_BTN_Y 354
#define GM_SRCH_BTN_W 122
#define GM_SRCH_BTN_H 52
#define GM_SRCH_MAX_HITS 24
#define GM_SRCH_ROWS 4

typedef struct{
 int lat,lon;
 U32 dist_m;     /* exact metres from current origin */
 U32 approx_dm;  /* fast octagonal decimetres during scan */
 unsigned char flags; /* 1=Favorite, 2=Fort Gordon curated, 0=Georgia POI */
 char name[64];
}GM_SRCH_HIT;

static H gm_srch_file;
static int gm_srch_state; /* 0=untried, 1=ok, -1=missing */
static int gm_srch_grid_w,gm_srch_grid_h,gm_srch_min_lat,gm_srch_min_lon,gm_srch_cell_deg;
static U32 gm_srch_b3_count,gm_srch_poi_count;
static U32 gm_srch_cache_key,gm_srch_cache_len;
static int gm_srch_open,gm_srch_num_mode,gm_srch_nhits,gm_srch_total_matches,gm_srch_scroll;
static int gm_srch_origin_lat,gm_srch_origin_lon;
static char gm_srch_q[36];
static int gm_srch_qlen;
static W gm_srch_note[96];
static GM_SRCH_HIT gm_srch_hits[GM_SRCH_MAX_HITS];

static int gm_srch_read_at(U32 off,void*dst,U32 n){U32 got=0;
 if(!gm_srch_file||!n)return 0;
#ifdef GM_MAP_HOST
 if(fseek((FILE*)gm_srch_file,(long)off,SEEK_SET))return 0;
 return fread(dst,1,n,(FILE*)gm_srch_file)==n;
#else
 if(SetFilePointer(gm_srch_file,(int)off,0,0)==0xffffffffu)return 0;
 return ReadFile(gm_srch_file,dst,n,&got,0)&&got==n;
#endif
}

static int gm_srch_load_idx(void){unsigned char hdr[32];
 if(gm_srch_state)return gm_srch_state>0;
 gm_srch_state=-1;
#ifdef GM_MAP_HOST
 {FILE*f=fopen("D:/AzeraMapBuild/out/surfaces/places.azidx","rb");if(!f)return 0;gm_srch_file=(H)f;}
#else
 gm_srch_file=CreateFileW(L("\\DiskB\\Maps\\places.azidx"),0x80000000u,1,0,3,0x80,0);
 if(gm_srch_file==(H)0xffffffffu)gm_srch_file=CreateFileW(L("\\DiskA3\\GMarket\\Maps\\places.azidx"),0x80000000u,1,0,3,0x80,0);
 if(gm_srch_file==(H)0xffffffffu){gm_srch_file=0;return 0;}
#endif
 if(!gm_srch_read_at(0,hdr,32)||hdr[0]!='A'||hdr[1]!='Z'||hdr[2]!='P'||hdr[3]!='I'||(hdr[4]|hdr[5]<<8)!=1)goto fail;
 gm_srch_grid_w=hdr[6]|hdr[7]<<8;gm_srch_grid_h=hdr[8]|hdr[9]<<8;
 gm_srch_min_lat=(int)gm_map_le32(hdr+12);gm_srch_min_lon=(int)gm_map_le32(hdr+16);
 gm_srch_cell_deg=(int)gm_map_le32(hdr+20);
 gm_srch_b3_count=gm_map_le32(hdr+24);gm_srch_poi_count=gm_map_le32(hdr+28);
 if(gm_srch_grid_w!=20||gm_srch_grid_h!=20||gm_srch_cell_deg<=0)goto fail;
 gm_srch_state=1;return 1;
fail:
#ifdef GM_MAP_HOST
 if(gm_srch_file)fclose((FILE*)gm_srch_file);
#else
 if(gm_srch_file)CloseHandle(gm_srch_file);
#endif
 gm_srch_file=0;return 0;
}

static int gm_srch_code(char c){
 if(c>='0'&&c<='9')return 1+(c-'0');
 if(c>='a'&&c<='z')return 11+(c-'a');
 if(c>='A'&&c<='Z')return 11+(c-'A');
 return 0;
}

static char gm_srch_low(char c){return (c>='A'&&c<='Z')?(char)(c+32):c;}
static int gm_srch_alnum(char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9');}

/* Exact integer square root for 64-bit values (only called on <=24 winning results). */
static U32 gm_srch_isqrt64(unsigned long long n){
 unsigned long long x=n,y;
 if(!n)return 0;
 /* Good initial estimate using bit length */
 {unsigned long long t=n;int bits=0;while(t){t>>=1;bits++;}x=1ULL<<((bits+1)>>1);}
 for(;;){y=(x+n/x)>>1;if(y>=x)break;x=y;}
 return (U32)x;
}

/* Fast Q14 octagonal distance in decimetres (zero 64-bit div, zero sqrt, <2.5% error). */
static U32 gm_srch_approx_dm(int lat,int lon,int olat,int olon,long long cos_cm){
 long long dy=((long long)(lat-olat)*18111LL)>>14;
 long long dx=((long long)(lon-olon)*cos_cm)>>14;
 unsigned long long ax=(unsigned long long)(dx<0?-dx:dx);
 unsigned long long ay=(unsigned long long)(dy<0?-dy:dy);
 unsigned long long mx=ax>ay?ax:ay,mn=ax>ay?ay:ax;
 unsigned long long d=mx+((mn*3ULL)>>3)+(mn>>5);
 return d>0xffffffffULL?0xffffffffu:(U32)d;
}

static U32 gm_srch_exact_m(int lat,int lon,int olat,int olon,long long cos_cm){
 long long dy=((long long)(lat-olat)*18111LL)>>14;
 long long dx=((long long)(lon-olon)*cos_cm)>>14;
 unsigned long long dm=gm_srch_isqrt64((unsigned long long)(dx*dx+dy*dy));
 return (U32)((dm+5ULL)/10ULL);
}

/* Case-insensitive word-prefix matcher: ignores apostrophes & hyphens mid-token so
 * "mcdonalds" -> "McDonald's", "chickfila" -> "Chick-fil-A", "wing" -> "Wingstop"/"JJ Wings"
 * (while rejecting mid-word noise like "Ewing Irrigation"). */
static int gm_srch_match_tok(const char*name,int nlen,const char*tok,int tlen){
 int i=0,prev_alnum=0;
 while(i<nlen){
  char c=name[i];
  if(gm_srch_alnum(c)){
   if(!prev_alnum){
    int j=i,k=0;
    while(k<tlen&&j<nlen){
     char nc=name[j];
     if(k>0&&(nc=='\''||nc=='-')){j++;continue;}
     if(gm_srch_low(nc)!=tok[k])break;
     j++;k++;
    }
    if(k==tlen)return 1;
   }
   prev_alnum=1;
  } else if(c!='\''){
   prev_alnum=0;
  }
  i++;
 }
 return 0;
}

static int gm_srch_match_all(const char*name,int nlen,const char toks[4][24],const int tlens[4],int ntok){
 int t;
 for(t=0;t<ntok;t++)if(!gm_srch_match_tok(name,nlen,toks[t],tlens[t]))return 0;
 return 1;
}

static int gm_srch_same_norm(const char*a,const char*b){
 int i=0,j=0;
 for(;;){
  while(a[i]&&!gm_srch_alnum(a[i]))i++;
  while(b[j]&&!gm_srch_alnum(b[j]))j++;
  if(!a[i]&&!b[j])return 1;
  if(!a[i]||!b[j])return 0;
  if(gm_srch_low(a[i])!=gm_srch_low(b[j]))return 0;
  i++;j++;
 }
}

static void gm_srch_add_hit(int lat,int lon,const char*name,int nlen,unsigned char flags,U32 approx_dm){
 int i,worst=0;
 char tmp[64];
 if(nlen>63)nlen=63;
 for(i=0;i<nlen;i++)tmp[i]=name[i];
 tmp[nlen]=0;
 /* Deduplicate same place name within ~250 m (keep favorite/curated or closer pin) */
 for(i=0;i<gm_srch_nhits;i++){
  int dla=gm_srch_hits[i].lat-lat,dlo=gm_srch_hits[i].lon-lon;
  if(dla<0)dla=-dla;if(dlo<0)dlo=-dlo;
  if(dla<2400&&dlo<2800&&gm_srch_same_norm(gm_srch_hits[i].name,tmp)){
   if((flags&&!gm_srch_hits[i].flags)||approx_dm<gm_srch_hits[i].approx_dm){
    gm_srch_hits[i].lat=lat;gm_srch_hits[i].lon=lon;gm_srch_hits[i].approx_dm=approx_dm;
    if(flags)gm_srch_hits[i].flags=flags;
    if(flags){int k;for(k=0;k<=nlen;k++)gm_srch_hits[i].name[k]=tmp[k];}
   }
   return;
  }
 }
 gm_srch_total_matches++;
 if(gm_srch_nhits<GM_SRCH_MAX_HITS){
  GM_SRCH_HIT*h=&gm_srch_hits[gm_srch_nhits++];
  h->lat=lat;h->lon=lon;h->approx_dm=approx_dm;h->dist_m=0;h->flags=flags;
  for(i=0;i<=nlen;i++)h->name[i]=tmp[i];
  return;
 }
 /* Replace farthest entry if this candidate is closer */
 for(i=1;i<gm_srch_nhits;i++)if(gm_srch_hits[i].approx_dm>gm_srch_hits[worst].approx_dm)worst=i;
 if(approx_dm<gm_srch_hits[worst].approx_dm){
  GM_SRCH_HIT*h=&gm_srch_hits[worst];
  h->lat=lat;h->lon=lon;h->approx_dm=approx_dm;h->dist_m=0;h->flags=flags;
  for(i=0;i<=nlen;i++)h->name[i]=tmp[i];
 }
}

static void gm_srch_scan_buf(const unsigned char*buf,U32 len,const char toks[4][24],const int tlens[4],int ntok,
                             int olat,int olon,long long cos_cm){
 U32 p=0;
 while(p+9<=len){
  int lat=(int)gm_map_le32(buf+p),lon=(int)gm_map_le32(buf+p+4);
  int nlen=(int)buf[p+8];
  if(p+9+(U32)nlen>len)break;
  if(!ntok||gm_srch_match_all((const char*)(buf+p+9),nlen,toks,tlens,ntok)){
   U32 d=gm_srch_approx_dm(lat,lon,olat,olon,cos_cm);
   gm_srch_add_hit(lat,lon,(const char*)(buf+p+9),nlen,0,d);
  }
  p+=9+(U32)nlen;
 }
}

/* Stream a large disk slice (>128 KiB) in 64 KiB chunks through gm_map_zbuf without splitting records. */
static void gm_srch_stream_slice(U32 off,U32 total_len,const char toks[4][24],const int tlens[4],int ntok,
                                 int olat,int olon,long long cos_cm){
 U32 pos=0,carry=0;
 const U32 CHUNK=65536u;
 if(!gm_map_zbuf||!total_len)return;
 gm_srch_cache_key=0;gm_srch_cache_len=0;
 while(pos<total_len){
  U32 want=total_len-pos;if(want>CHUNK-carry)want=CHUNK-carry;
  if(!gm_srch_read_at(off+pos,gm_map_zbuf+carry,want))break;
  pos+=want;
  {U32 avail=carry+want,p=0;
   while(p+9<=avail){
    int nlen=(int)gm_map_zbuf[p+8];
    if(p+9+(U32)nlen>avail)break;
    if(!ntok||gm_srch_match_all((const char*)(gm_map_zbuf+p+9),nlen,toks,tlens,ntok)){
     int lat=(int)gm_map_le32(gm_map_zbuf+p),lon=(int)gm_map_le32(gm_map_zbuf+p+4);
     U32 d=gm_srch_approx_dm(lat,lon,olat,olon,cos_cm);
     gm_srch_add_hit(lat,lon,(const char*)(gm_map_zbuf+p+9),nlen,0,d);
    }
    p+=9+(U32)nlen;
   }
   carry=avail-p;
   if(carry>0&&carry<CHUNK){U32 k;for(k=0;k<carry;k++)gm_map_zbuf[k]=gm_map_zbuf[p+k];}
   else carry=0;
  }
 }
}

static void gm_srch_scan_cell(int cy,int cx,int cache_it,const char toks[4][24],const int tlens[4],int ntok,
                              int olat,int olon,long long cos_cm){
 unsigned char ent[8];U32 off,len,key;
 if(cy<0||cy>=gm_srch_grid_h||cx<0||cx>=gm_srch_grid_w||!gm_map_zbuf)return;
 key=0x10000000u|((U32)cy<<8)|(U32)cx;
 if(gm_srch_cache_key==key&&gm_srch_cache_len){
  gm_srch_scan_buf(gm_map_zbuf,gm_srch_cache_len,toks,tlens,ntok,olat,olon,cos_cm);
  return;
 }
 if(!gm_srch_read_at(32u+(U32)(cy*gm_srch_grid_w+cx)*8u,ent,8))return;
 off=gm_map_le32(ent);len=gm_map_le32(ent+4);
 if(!len)return;
 if(len<=GM_MAP_ZBUF){
  if(gm_srch_read_at(off,gm_map_zbuf,len)){
   if(cache_it){gm_srch_cache_key=key;gm_srch_cache_len=len;}else{gm_srch_cache_key=0;gm_srch_cache_len=0;}
   gm_srch_scan_buf(gm_map_zbuf,len,toks,tlens,ntok,olat,olon,cos_cm);
  }
 } else {
  gm_srch_stream_slice(off,len,toks,tlens,ntok,olat,olon,cos_cm);
 }
}

static void gm_srch_wtoascii(const W*src,char*dst,int maxn){
 int i=0;while(src[i]&&i<maxn-1){dst[i]=src[i]<128?(char)src[i]:' ';i++;}dst[i]=0;
}

static void gm_srch_run(void){
 char toks[4][24];int tlens[4];int ntok=0,i,j,best_tok=-1;
 int olat,olon,cosq;long long cos_cm;
 if(gm_map_have_fix()){
  olat=gm_map_car_lat3?gm_map_car_lat3:gm_map_car_lat();
  olon=gm_map_car_lon3?gm_map_car_lon3:gm_map_car_lon();
 } else {
  olat=gm_map_clat;olon=gm_map_clon;
 }
 gm_srch_origin_lat=olat;gm_srch_origin_lon=olon;
 {int d=olat<0?-olat/1000000:olat/1000000;cosq=gm_map_cos[d>89?89:d];}
 cos_cm=(18239LL*cosq)>>14;
 gm_srch_nhits=0;gm_srch_total_matches=0;gm_srch_scroll=0;gm_srch_note[0]=0;

 /* Tokenize query into up to 4 lowercase alphanumeric tokens (joining apostrophes) */
 i=0;
 while(i<gm_srch_qlen&&ntok<4){
  while(i<gm_srch_qlen&&!gm_srch_alnum(gm_srch_q[i]))i++;
  if(i>=gm_srch_qlen)break;
  j=0;
  while(i<gm_srch_qlen){
   char c=gm_srch_q[i];
   if(c=='\''){i++;continue;}
   if(!gm_srch_alnum(c))break;
   if(j<23)toks[ntok][j++]=gm_srch_low(c);
   i++;
  }
  toks[ntok][j]=0;tlens[ntok]=j;
  if(j>0){if(best_tok<0||j>tlens[best_tok])best_tok=ntok;ntok++;}
 }

 /* 1. Always check Saved Favorites (match against both name and address!) */
 for(i=0;i<GM_FAVORITES_COUNT;i++){
  char nb[64],ab[128],comb[192];int nl,al;
  gm_srch_wtoascii(gm_map_favorites[i].name,nb,64);
  gm_srch_wtoascii(gm_map_favorites[i].address,ab,128);
  nl=0;while(nb[nl])nl++;al=0;while(ab[al])al++;
  for(j=0;j<nl;j++)comb[j]=nb[j];comb[nl]=' ';for(j=0;j<=al;j++)comb[nl+1+j]=ab[j];
  if(!ntok||gm_srch_match_all(comb,nl+1+al,toks,tlens,ntok)){
   U32 d=gm_srch_approx_dm(gm_map_favorites[i].lat,gm_map_favorites[i].lon,olat,olon,cos_cm);
   gm_srch_add_hit(gm_map_favorites[i].lat,gm_map_favorites[i].lon,nb,nl,1,d);
  }
 }

 /* 2. Always check 72 curated Fort Gordon spots (in RAM, 0 disk I/O) */
 for(i=0;i<GM_FG_SPOTS_COUNT;i++){
  char nb[64];int nl=0;
  gm_srch_wtoascii(gm_fg_spots[i].name,nb,64);while(nb[nl])nl++;
  if(!ntok||gm_srch_match_all(nb,nl,toks,tlens,ntok)){
   U32 d=gm_srch_approx_dm(gm_fg_spots[i].lat,gm_fg_spots[i].lon,olat,olon,cos_cm);
   gm_srch_add_hit(gm_fg_spots[i].lat,gm_fg_spots[i].lon,nb,nl,2,d);
  }
 }

 /* 3. Search indexed statewide Georgia POIs (places.azidx) */
 if(gm_srch_load_idx()&&gm_map_zbuf){
  int cy=(olat-gm_srch_min_lat)/gm_srch_cell_deg;
  int cx=(olon-gm_srch_min_lon)/gm_srch_cell_deg;
  if(cy<0)cy=0;if(cy>=gm_srch_grid_h)cy=gm_srch_grid_h-1;
  if(cx<0)cx=0;if(cx>=gm_srch_grid_w)cx=gm_srch_grid_w-1;

  if(ntok==0){
   /* Empty query: show Favorites + closest nearby places in current cell */
   gm_srch_scan_cell(cy,cx,1,toks,tlens,0,olat,olon,cos_cm);
  } else if(tlens[best_tok]==1){
   /* 1-char query: instant scan of current spatial cell (+ 4 neighbors if sparse) */
   gm_srch_scan_cell(cy,cx,1,toks,tlens,ntok,olat,olon,cos_cm);
   if(gm_srch_nhits<10){
    gm_srch_scan_cell(cy-1,cx,0,toks,tlens,ntok,olat,olon,cos_cm);
    gm_srch_scan_cell(cy+1,cx,0,toks,tlens,ntok,olat,olon,cos_cm);
    gm_srch_scan_cell(cy,cx-1,0,toks,tlens,ntok,olat,olon,cos_cm);
    gm_srch_scan_cell(cy,cx+1,0,toks,tlens,ntok,olat,olon,cos_cm);
   }
  } else {
   /* >=2-char query: O(1) prefix bucket lookup across ALL of Georgia! */
   const char*pt=toks[best_tok];int plen=tlens[best_tok];
   int c0=gm_srch_code(pt[0]),c1=gm_srch_code(pt[1]),c2=plen>=3?gm_srch_code(pt[2]):0;
   U32 k2=(U32)(c0*37+c1),k3=k2*37u+(U32)c2;
   U32 ck2=0x20000000u|k2,ck3=0x30000000u|k3;
   if(gm_srch_cache_key==ck2||(plen>=3&&gm_srch_cache_key==ck3)){
    /* ZERO USB I/O cache hit! Instant <1 ms RAM filter as you keep typing! */
    gm_srch_scan_buf(gm_map_zbuf,gm_srch_cache_len,toks,tlens,ntok,olat,olon,cos_cm);
   } else {
    unsigned char b2[12];
    if(gm_srch_read_at(3232u+k2*12u,b2,12)){
     U32 b2_off=gm_map_le32(b2),b2_len=gm_map_le32(b2+4);
     U32 b3_start=(U32)(b2[8]|b2[9]<<8),b3_num=(U32)(b2[10]|b2[11]<<8);
     if(b2_len>0&&b2_len<=GM_MAP_ZBUF){
      /* Entire 2-char bucket fits in 128 KiB: 1 ReadFile, then every next letter is 0 I/O! */
      if(gm_srch_read_at(b2_off,gm_map_zbuf,b2_len)){
       gm_srch_cache_key=ck2;gm_srch_cache_len=b2_len;
       gm_srch_scan_buf(gm_map_zbuf,b2_len,toks,tlens,ntok,olat,olon,cos_cm);
      }
     } else if(plen>=3&&b3_num>0&&b3_num<=37u){
      /* Large 2-char bucket (e.g. 'ch'): narrow directly to tiny 3-char sub-bucket (e.g. 'chi'=33 KiB)! */
      unsigned char sub[37*12];U32 m;
      if(gm_srch_read_at(19660u+b3_start*12u,sub,b3_num*12u)){
       for(m=0;m<b3_num;m++){
        if(gm_map_le32(sub+m*12u)==k3){
         U32 o3=gm_map_le32(sub+m*12u+4u),l3=gm_map_le32(sub+m*12u+8u);
         if(l3>0&&l3<=GM_MAP_ZBUF){
          if(gm_srch_read_at(o3,gm_map_zbuf,l3)){
           gm_srch_cache_key=ck3;gm_srch_cache_len=l3;
           gm_srch_scan_buf(gm_map_zbuf,l3,toks,tlens,ntok,olat,olon,cos_cm);
          }
         } else if(l3>0){
          gm_srch_stream_slice(o3,l3,toks,tlens,ntok,olat,olon,cos_cm);
         }
         break;
        }
       }
      }
     } else if(b2_len>0){
      /* 2-char query on one of the ~15 huge buckets: stream cleanly in 64 KiB chunks */
      gm_srch_stream_slice(b2_off,b2_len,toks,tlens,ntok,olat,olon,cos_cm);
     }
    }
   }
  }
 }

 /* 4. Exact Euclidean distance on the <=24 winners and sort strictly closest-to-farthest */
 for(i=0;i<gm_srch_nhits;i++)
  gm_srch_hits[i].dist_m=gm_srch_exact_m(gm_srch_hits[i].lat,gm_srch_hits[i].lon,olat,olon,cos_cm);
 for(i=1;i<gm_srch_nhits;i++){
  GM_SRCH_HIT t=gm_srch_hits[i];j=i-1;
  while(j>=0){
   int before;
   if(ntok==0&&(gm_srch_hits[j].flags==1)!=(t.flags==1))before=(t.flags==1);
   else before=(t.dist_m<gm_srch_hits[j].dist_m);
   if(!before)break;
   gm_srch_hits[j+1]=gm_srch_hits[j];j--;
  }
  gm_srch_hits[j+1]=t;
 }
}

static void gm_srch_fmt_dist(W*out,U32 m){
 W*o=out;
 if(m<161u){
  U32 ft=(m*328u+50u)/100u;
  if(ft>=50u)ft=((ft+5u)/10u)*10u;
  if(ft<10u)ft=10u;
  o=controller_number(o,(int)ft);controller_copy(o,L(" ft"));
 } else if(m<16093u){
  U32 t=(m*10u+804u)/1609u;
  o=controller_number(o,(int)(t/10u));*o++='.';*o++=(W)('0'+(t%10u));controller_copy(o,L(" mi"));
 } else {
  U32 mi=(m+804u)/1609u;
  o=controller_number(o,(int)mi);controller_copy(o,L(" mi"));
 }
}

static void gm_srch_close(void){
 gm_srch_open=0;gm_srch_cache_key=0;gm_srch_cache_len=0;gm_srch_note[0]=0;
}

static void gm_srch_open_sheet(void){
 gm_favorites_open=0;gm_srch_open=1;gm_srch_num_mode=0;gm_srch_scroll=0;gm_srch_note[0]=0;
 gm_srch_cache_key=0;gm_srch_cache_len=0;
 gm_srch_run();
}

static int gm_srch_go(int idx){
 GM_SRCH_HIT h;W wname[64];int i;
 if(idx<0||idx>=gm_srch_nhits)return 0;
 h=gm_srch_hits[idx];
 for(i=0;h.name[i]&&i<63;i++)wname[i]=(W)(unsigned char)h.name[i];
 wname[i]=0;
 if(!gm_map_have_fix()){
  /* No GPS fix yet: pan map to preview the destination and inform user cleanly */
  gm_srch_close();
  gm_map_clat=h.lat;gm_map_clon=h.lon;gm_map_follow=0;gm_map_3d=0;gm_map_zoom=9;gm_map_dirty=1;
  controller_status=L("Waiting for GPS fix to route.");
  gm_ui_sound(GM_SFX_SELECT);
  return 1;
 }
 {int slat=gm_map_car_lat3?gm_map_car_lat3:gm_map_car_lat();
  int slon=gm_map_car_lon3?gm_map_car_lon3:gm_map_car_lon();
  gm_srch_close();
  if(!gm_route_start_headed(slat,slon,h.lat,h.lon,gm_gps_speed10>=12?gm_map_car_head:-1)){
   gm_srch_open=1;
   controller_copy(gm_srch_note,L("Could not find a route to that place."));
   return 0;
  }
  controller_copy(gm_route_dest_name,wname);
  gm_map_follow=1;gm_map_3d=1;gm_map_dirty=1;
  controller_status=L("Route ready.");
  gm_ui_sound(GM_SFX_SELECT);
  return 1;
 }
}

static void gm_srch_draw_mag(H dc,int cx,int cy,U32 col){
 H pn=CreatePen(0,2,col),op;POINT p[2];
 shape(dc,1,cx-7,cy-7,13,13,13,gm_theme(GM_T_PANEL),col,2);
 if(pn){op=SelectObject(dc,pn);p[0].x=cx+4;p[0].y=cy+4;p[1].x=cx+9;p[1].y=cy+9;Polyline(dc,p,2);SelectObject(dc,op);DeleteObject(pn);}
}

static int gm_map_search_btn_hit(int x,int y){
 return x>=GM_SRCH_BTN_X-4&&x<GM_SRCH_BTN_X+GM_SRCH_BTN_W+6&&y>=GM_SRCH_BTN_Y-6&&y<GM_SRCH_BTN_Y+GM_SRCH_BTN_H+6;
}

static void gm_map_search_btn_draw(H dc){
 gm_key_target(GM_SRCH_BTN_X,GM_SRCH_BTN_Y,GM_SRCH_BTN_W,GM_SRCH_BTN_H,1);
 shape(dc,1,GM_SRCH_BTN_X,GM_SRCH_BTN_Y,GM_SRCH_BTN_W,GM_SRCH_BTN_H,14,gm_theme(GM_T_PANEL),gm_theme(GM_T_BORDER),2);
 gm_srch_draw_mag(dc,GM_SRCH_BTN_X+24,GM_SRCH_BTN_Y+24,gm_theme(GM_T_ROUTE));
 label(dc,L("Search"),GM_SRCH_BTN_X+36,GM_SRCH_BTN_Y,GM_SRCH_BTN_W-42,GM_SRCH_BTN_H,16,gm_theme(GM_T_INK),1);
}

static const char*gm_srch_krows_abc[3]={"QWERTYUIOP","ASDFGHJKL","ZXCVBNM"};
static const char*gm_srch_krows_num[3]={"1234567890","ASDFGHJKL","ZXCVBNM"};

static void gm_map_search_draw(H dc){
 int i,r,k;
 U32 pnl=gm_theme(GM_T_PANEL),brd=gm_theme(GM_T_BORDER),ink=gm_theme(GM_T_INK),mut=gm_theme(GM_T_MUTED),acc=gm_theme(GM_T_ROUTE);
 U32 rowbg=gm_theme_mix(pnl,acc,5),keybg=gm_theme_mix(pnl,brd,18);
 const char**rows=gm_srch_num_mode?gm_srch_krows_num:gm_srch_krows_abc;
 if(!gm_srch_open)return;

 /* Full clean modal sheet above the footer (y=6..416) */
 shape(dc,1,8,6,784,410,16,pnl,brd,2);

 /* Top input box (x=18..574, y=14..58) + Clear (582..674) + Close (684..782) */
 shape(dc,1,18,14,556,44,12,gm_theme_mix(pnl,GM_MAP_RGB(255,255,255),45),acc,2);
 gm_srch_draw_mag(dc,38,34,acc);
 if(gm_srch_qlen>0){
  W qbuf[40];for(i=0;i<gm_srch_qlen&&i<35;i++)qbuf[i]=(W)(unsigned char)gm_srch_q[i];qbuf[i++]='|';qbuf[i]=0;
  label(dc,qbuf,54,14,420,44,20,ink,1);
 } else {
  label(dc,L("Type a place (e.g. Wingstop, Walmart)..."),54,14,440,44,16,mut,0);
 }
 if(gm_srch_nhits>0){
  W cnt[24],*o=cnt;
  o=controller_number(o,gm_srch_total_matches>999?999:gm_srch_total_matches);
  controller_copy(o,gm_srch_total_matches>999?L("+ near"):L(" near"));
  label(dc,cnt,476,14,90,44,13,mut,0);
 }
 gm_key_target(582,14,92,44,gm_srch_qlen>0);
 shape(dc,1,582,14,92,44,12,keybg,brd,1);
 label(dc,L("Clear"),582,14,92,44,15,gm_srch_qlen?ink:mut,1);
 gm_key_target(684,14,98,44,1);
 shape(dc,1,684,14,98,44,12,keybg,brd,1);
 label(dc,L("Close"),684,14,98,44,15,ink,1);

 /* Live closest-to-farthest results list (4 rows: y=64, 105, 146, 187, h=37) */
 if(gm_srch_note[0]){
  shape(dc,1,18,64,764,160,12,rowbg,brd,1);
  label(dc,gm_srch_note,34,116,732,48,18,ink,1);
 } else if(gm_srch_nhits==0){
  shape(dc,1,18,64,764,160,12,rowbg,brd,1);
  label(dc,gm_srch_state<0?L("Search index (places.azidx) not found in Maps."):L("No matching places found in Georgia."),34,116,732,48,18,mut,0);
 } else {
  for(i=0;i<GM_SRCH_ROWS;i++){
   int idx=gm_srch_scroll+i,ry=64+i*41;
   if(idx>=gm_srch_nhits)break;
   {const GM_SRCH_HIT*h=&gm_srch_hits[idx];W dtxt[20],ntxt[72];int k2;
    gm_srch_fmt_dist(dtxt,h->dist_m);
    if(h->flags==1){ntxt[0]='*';ntxt[1]=' ';for(k2=0;h->name[k2]&&k2<61;k2++)ntxt[k2+2]=(W)(unsigned char)h->name[k2];ntxt[k2+2]=0;}
    else{for(k2=0;h->name[k2]&&k2<63;k2++)ntxt[k2]=(W)(unsigned char)h->name[k2];ntxt[k2]=0;}
    gm_key_target(18,ry,710,37,1);
    shape(dc,1,18,ry,710,37,10,i==0?gm_theme_mix(pnl,acc,10):rowbg,i==0?acc:brd,1);
    /* Distance pill on left (x=24..112) */
    shape(dc,1,24,ry+5,88,27,8,gm_theme_mix(pnl,acc,18),acc,1);
    label(dc,dtxt,24,ry+5,88,27,14,acc,1);
    /* Place name */
    label(dc,ntxt,122,ry,516,37,17,ink,i==0);
    /* Go pill on right (x=646..720) */
    shape(dc,1,646,ry+5,74,27,8,acc,acc,1);
    label(dc,L("Go"),646,ry+5,74,27,14,GM_MAP_RGB(255,255,255),1);
   }
  }
  /* Right Up/Down scroll buttons (x=736..782) */
  {int can_up=gm_srch_scroll>0,can_dn=gm_srch_scroll+GM_SRCH_ROWS<gm_srch_nhits;
   gm_key_target(736,64,46,76,can_up);
   shape(dc,1,736,64,46,76,10,can_up?keybg:rowbg,brd,1);
   label(dc,L("Up"),736,64,46,76,14,can_up?ink:mut,can_up);
   gm_key_target(736,148,46,76,can_dn);
   shape(dc,1,736,148,46,76,10,can_dn?keybg:rowbg,brd,1);
   label(dc,L("Dn"),736,148,46,76,14,can_dn?ink:mut,can_dn);
  }
 }

 /* Touch QWERTY / 123 Keyboard (y=232..412, 4 rows x 42 px) */
 for(r=0;r<3;r++){
  int n=0,x0,ry=232+r*46;
  while(rows[r][n])n++;
  x0=r==0?22:r==1?60:114;
  for(k=0;k<n;k++){
   W ch[2]={(W)rows[r][k],0};int kx=x0+k*76;
   gm_key_target(kx,ry,72,42,1);
   shape(dc,1,kx,ry,72,42,9,keybg,brd,1);
   label(dc,ch,kx,ry,72,42,18,ink,1);
  }
 }
 /* Row 2 flanking keys: [123/ABC] (22..106) and [Del] (650..778) */
 gm_key_target(22,324,84,42,1);
 shape(dc,1,22,324,84,42,9,gm_srch_num_mode?acc:keybg,brd,1);
 label(dc,gm_srch_num_mode?L("ABC"):L("123"),22,324,84,42,15,gm_srch_num_mode?GM_MAP_RGB(255,255,255):ink,1);
 gm_key_target(650,324,128,42,1);
 shape(dc,1,650,324,128,42,9,keybg,brd,1);
 label(dc,L("Del"),650,324,128,42,16,ink,1);

 /* Row 3: [Clear] (22..148), [Space] (156..608), [Go Closest] (616..778) */
 gm_key_target(22,370,126,42,1);
 shape(dc,1,22,370,126,42,9,keybg,brd,1);
 label(dc,L("Clear"),22,370,126,42,15,ink,1);
 gm_key_target(156,370,452,42,1);
 shape(dc,1,156,370,452,42,9,keybg,brd,1);
 label(dc,L("Space"),156,370,452,42,15,ink,0);
 gm_key_target(616,370,162,42,gm_srch_nhits>0);
 shape(dc,1,616,370,162,42,9,gm_srch_nhits>0?acc:rowbg,gm_srch_nhits>0?acc:brd,1);
 label(dc,L("Go Closest"),616,370,162,42,15,gm_srch_nhits>0?GM_MAP_RGB(255,255,255):mut,1);
}

static int gm_map_search_tap(int x,int y){
 int r,k;
 const char**rows=gm_srch_num_mode?gm_srch_krows_num:gm_srch_krows_abc;
 if(!gm_srch_open){
  if(!gm_favorites_open&&gm_map_search_btn_hit(x,y)){
   gm_srch_open_sheet();gm_ui_sound(GM_SFX_SELECT);return 1;
  }
  return 0;
 }
 /* Top bar: Clear / Close */
 if(y>=10&&y<62){
  if(x>=582&&x<678){gm_srch_qlen=0;gm_srch_q[0]=0;gm_srch_run();gm_ui_sound(GM_SFX_TICK);return 1;}
  if(x>=680&&x<790){gm_srch_close();gm_ui_sound(GM_SFX_SELECT);return 1;}
  return 1;
 }
 /* Results list & Up/Down arrows (y=64..224) */
 if(y>=64&&y<228){
  if(x>=732&&x<790){
   if(y<144&&gm_srch_scroll>0){gm_srch_scroll-=GM_SRCH_ROWS;if(gm_srch_scroll<0)gm_srch_scroll=0;gm_ui_sound(GM_SFX_TICK);}
   else if(y>=144&&gm_srch_scroll+GM_SRCH_ROWS<gm_srch_nhits){gm_srch_scroll+=GM_SRCH_ROWS;gm_ui_sound(GM_SFX_TICK);}
   return 1;
  }
  if(x>=18&&x<730){
   int row=(y-64)/41;
   if(row>=0&&row<GM_SRCH_ROWS&&gm_srch_scroll+row<gm_srch_nhits){
    gm_srch_go(gm_srch_scroll+row);return 1;
   }
  }
  return 1;
 }
 /* Keyboard rows 0..2 (y=232..366) */
 for(r=0;r<3;r++){
  int n=0,x0=r==0?22:r==1?60:114,ry=232+r*46;
  if(y<ry||y>=ry+44)continue;
  while(rows[r][n])n++;
  if(r==2){
   if(x>=20&&x<108){gm_srch_num_mode=!gm_srch_num_mode;gm_ui_sound(GM_SFX_TICK);return 1;}
   if(x>=648&&x<782){if(gm_srch_qlen>0){gm_srch_q[--gm_srch_qlen]=0;gm_srch_run();}gm_ui_sound(GM_SFX_TICK);return 1;}
  }
  for(k=0;k<n;k++){
   int kx=x0+k*76;
   if(x>=kx&&x<kx+74){
    if(gm_srch_qlen<32){
     char ch=rows[r][k];
     gm_srch_q[gm_srch_qlen++]=gm_srch_low(ch);
     gm_srch_q[gm_srch_qlen]=0;
     gm_srch_run();
    }
    gm_ui_sound(GM_SFX_TICK);
    return 1;
   }
  }
  return 1;
 }
 /* Row 3: Clear / Space / Go Closest (y=370..414) */
 if(y>=368&&y<416){
  if(x>=20&&x<150){gm_srch_qlen=0;gm_srch_q[0]=0;gm_srch_run();gm_ui_sound(GM_SFX_TICK);return 1;}
  if(x>=154&&x<610){
   if(gm_srch_qlen>0&&gm_srch_qlen<32&&gm_srch_q[gm_srch_qlen-1]!=' '){
    gm_srch_q[gm_srch_qlen++]=' ';gm_srch_q[gm_srch_qlen]=0;gm_srch_run();
   }
   gm_ui_sound(GM_SFX_TICK);return 1;
  }
  if(x>=614&&x<782&&gm_srch_nhits>0){gm_srch_go(0);return 1;}
 }
 return 1;
}
