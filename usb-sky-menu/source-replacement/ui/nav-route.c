/* 2.0.22: offline routing on the head unit (Map page). Graph file \DiskB\Maps\*.azroute
 * (analysis/navigation/azmap/build_route.py), tiled like the map's street level.
 * A* on travel time; within GM_ROUTE_LOCAL_M of the start or the destination every road is
 * used, farther away only secondary roads and up (how older in-car units keep long routes
 * fast). Fixed memory: a 2^18-entry node table and heap, a 48-tile cache.
 * Result: gm_route_pts (lat/lon microdegrees) for drawing, gm_route_turns for guidance. */
#define GM_ROUTE_SLOTS 10
#define GM_ROUTE_SLOT_BYTES (160u*1024u)   /* largest Georgia tile: see validate-nav-route.py */
#define GM_ROUTE_HASH (1u<<17)              /* 131k nodes x 20 B = 2.6 MB */
#define GM_ROUTE_LOCAL_M 8000               /* every road within 8 km of the start or the destination */
#define GM_ROUTE_MID_M 25000                /* secondary roads and up within 25 km; primary roads and motorways beyond */
#define GM_ROUTE_EDGES 12000                /* edges per tile, at most */
#define GM_ROUTE_MAXPTS 24000
#define GM_ROUTE_MAXTURNS 600
typedef struct{U32 key,off,zsize;}GM_RT_ROW;
typedef struct{U32 ord,used,len,nn,ne;unsigned char*raw;U32*eoff;}GM_RT_SLOT;   /* ord+1, 0 = empty */
typedef struct{U32 key,g,parent,edge;unsigned char closed,pad[3];}GM_RT_NODE;   /* edge: index of the edge into this node (in parent's tile) */
static H gm_rt_file;static int gm_rt_tried,gm_rt_ok;static U32 gm_rt_err;
static int gm_rt_minlat,gm_rt_minlon;static U32 gm_rt_tile,gm_rt_ntiles;static GM_RT_ROW*gm_rt_rows;
static GM_RT_SLOT gm_rt_slot[GM_ROUTE_SLOTS];static U32 gm_rt_clock;static unsigned char*gm_rt_zbuf;
static GM_RT_NODE*gm_rt_nodes;static U32*gm_rt_heap;static U32 gm_rt_heapn;
static int gm_route_pts[GM_ROUTE_MAXPTS][2];static U32 gm_route_npts;
typedef struct{U32 pt;int kind;U32 name;U32 dist_m;unsigned char exit_num,exit_dir;}GM_ROUTE_TURN;   /* pt: index into gm_route_pts; kind: see gm_route_kind_text */
static GM_ROUTE_TURN gm_route_turns[GM_ROUTE_MAXTURNS];static U32 gm_route_nturns,gm_route_total_m,gm_route_total_s,gm_route_explored,gm_route_ms;
static U32 gm_route_rb_spans[16][2];static U32 gm_route_nrb;
static int gm_route_active,gm_route_dest_lat,gm_route_dest_lon;
enum{GM_TURN_START,GM_TURN_STRAIGHT,GM_TURN_SLIGHT_RIGHT,GM_TURN_RIGHT,GM_TURN_SHARP_RIGHT,GM_TURN_UTURN,GM_TURN_SHARP_LEFT,GM_TURN_LEFT,GM_TURN_SLIGHT_LEFT,GM_TURN_ARRIVE,GM_TURN_ROUNDABOUT};
static U32 gm_rt_le32(const unsigned char*p){return (U32)p[0]|(U32)p[1]<<8|(U32)p[2]<<16|(U32)p[3]<<24;}
static U32 gm_rt_le16(const unsigned char*p){return (U32)p[0]|(U32)p[1]<<8;}
static int gm_rt_read(U32 off,void*dst,U32 n){U32 got=0;if(SetFilePointer(gm_rt_file,(int)off,0,0)==0xffffffffu)return 0;return ReadFile(gm_rt_file,dst,n,&got,0)&&got==n;}
static int gm_rt_open_dir(const W*dir){GM_STORAGE_FIND f;H h;W pat[260],path[260];U32 i=0,k;static const W*star=L("*.azroute");
 for(;dir[i]&&i<200;i++)pat[i]=path[i]=dir[i];for(k=0;star[k];k++)pat[i+k]=star[k];pat[i+k]=0;
 h=FindFirstFileW(pat,&f);if(h==(H)0xffffffffu)return 0;FindClose(h);for(k=0;f.name[k]&&i+k<258;k++)path[i+k]=f.name[k];path[i+k]=0;
 gm_rt_file=CreateFileW(path,0x80000000u,1,0,3,0x80,0);if(gm_rt_file==(H)0xffffffffu){gm_rt_file=0;return 0;}return 1;}
static int gm_route_open(void){unsigned char h[40];U32 i,idx;
 if(gm_rt_tried)return gm_rt_ok;gm_rt_tried=1;
 if(!gm_rt_open_dir(L("\\DiskB\\Maps\\"))&&!gm_rt_open_dir(L("\\DiskA3\\GMarket\\Maps\\"))){gm_rt_err=1;return 0;}
 if(!gm_rt_read(0,h,40)||h[0]!='A'||h[1]!='Z'||h[2]!='R'||h[3]!='T'||gm_rt_le16(h+4)!=1){gm_rt_err=2;return 0;}
 gm_rt_minlat=(int)gm_rt_le32(h+8);gm_rt_minlon=(int)gm_rt_le32(h+12);gm_rt_tile=gm_rt_le32(h+16);gm_rt_ntiles=gm_rt_le32(h+20);idx=gm_rt_le32(h+24);
 if(!gm_rt_tile||!gm_rt_ntiles||gm_rt_ntiles>200000u){gm_rt_err=2;return 0;}
 gm_rt_rows=(GM_RT_ROW*)gm_map_alloc(gm_rt_ntiles*12);gm_rt_zbuf=(unsigned char*)gm_map_alloc(GM_ROUTE_SLOT_BYTES);
 gm_rt_nodes=(GM_RT_NODE*)gm_map_alloc(GM_ROUTE_HASH*sizeof(GM_RT_NODE));gm_rt_heap=(U32*)gm_map_alloc(GM_ROUTE_HASH*8);
 if(!gm_rt_rows||!gm_rt_zbuf||!gm_rt_nodes||!gm_rt_heap||!gm_rt_read(idx,gm_rt_rows,gm_rt_ntiles*12)){gm_rt_err=3;return 0;}
 for(i=0;i<GM_ROUTE_SLOTS;i++){gm_rt_slot[i].raw=(unsigned char*)gm_map_alloc(GM_ROUTE_SLOT_BYTES);gm_rt_slot[i].eoff=(U32*)gm_map_alloc(GM_ROUTE_EDGES*4);if(!gm_rt_slot[i].raw||!gm_rt_slot[i].eoff){gm_rt_err=3;return 0;}}
 gm_rt_ok=1;return 1;}
/* decoded tile by ordinal; edge offsets indexed for random access */
static GM_RT_SLOT*gm_rt_get(U32 ord){U32 i,best=0,p,e;GM_RT_SLOT*s;int n;
 if(ord>=gm_rt_ntiles)return 0;
 for(i=0;i<GM_ROUTE_SLOTS;i++)if(gm_rt_slot[i].ord==ord+1){gm_rt_slot[i].used=++gm_rt_clock;return gm_rt_slot[i].len?&gm_rt_slot[i]:0;}
 for(i=1;i<GM_ROUTE_SLOTS;i++)if(gm_rt_slot[i].used<gm_rt_slot[best].used)best=i;
 s=&gm_rt_slot[best];s->ord=ord+1;s->used=++gm_rt_clock;s->len=0;
 if(gm_rt_rows[ord].zsize>GM_ROUTE_SLOT_BYTES||!gm_rt_read(gm_rt_rows[ord].off,gm_rt_zbuf,gm_rt_rows[ord].zsize))return 0;
 n=gm_inflate_zlib(gm_rt_zbuf,gm_rt_rows[ord].zsize,s->raw,GM_ROUTE_SLOT_BYTES);if(n<4)return 0;
 s->nn=gm_rt_le16(s->raw);p=2+s->nn*11;if(p+2>(U32)n)return 0;s->ne=gm_rt_le16(s->raw+p);p+=2;
 if(s->ne>GM_ROUTE_EDGES)return 0;for(e=0;e<s->ne&&p+12<=(U32)n;e++){U32 ns,k;s->eoff[e]=p;p+=12;   /* u32 target, u16 time, u16 length, u8 class, u24 name */ns=gm_map_varint(s->raw,&p,(U32)n);for(k=0;k<ns*2&&p<(U32)n;k++)gm_map_varint(s->raw,&p,(U32)n);}
 if(e!=s->ne)return 0;s->len=(U32)n;return s;}
static void gm_rt_node_pos(GM_RT_SLOT*s,U32 local,int*lat,int*lon){const unsigned char*q=s->raw+2+local*11;*lat=(int)gm_rt_le32(q);*lon=(int)gm_rt_le32(q+4);}
static U32 gm_rt_ord_of(int lat,int lon){U32 key=(U32)(((long long)lat-gm_rt_minlat)/(long long)gm_rt_tile)<<16|(U32)(((long long)lon-gm_rt_minlon)/(long long)gm_rt_tile),lo=0,hi=gm_rt_ntiles;
 while(lo<hi){U32 mid=(lo+hi)/2;if(gm_rt_rows[mid].key<key)lo=mid+1;else hi=mid;}return lo<gm_rt_ntiles&&gm_rt_rows[lo].key==key?lo:0xffffffffu;}
/* straight-line metres (equirectangular, fine for a heuristic) */
static U32 gm_rt_dist(int la1,int lo1,int la2,int lo2){long long dy=(long long)(la2-la1)*111/1000,dx=(long long)(lo2-lo1)*111*gm_map_cos[(la1<0?-la1:la1)/1000000>89?89:(la1<0?-la1:la1)/1000000]/(1000LL*16384);
 long long d2=dx*dx+dy*dy,r=0,b=1LL<<40;while(b>d2)b>>=2;while(b){if(d2>=r+b){d2-=r+b;r=(r>>1)+b;}else r>>=1;b>>=2;}return (U32)r;}
/* Reject tiny disconnected service-road islands before A* searches the state
 * for an unreachable parking lot. A bounded 16-node probe accepts ordinary
 * two-way access networks; no edges or driveway connections are fabricated. */
static int gm_rt_access_connected(U32 start){U32 queue[16],count=1,at=0;queue[0]=start;
 while(at<count){U32 key=queue[at++],e0,ne,e;GM_RT_SLOT*s=gm_rt_get(key>>16);if(!s)continue;
  e0=gm_rt_le16(s->raw+2+(key&0xffff)*11+8);ne=s->raw[2+(key&0xffff)*11+10];
  for(e=e0;e<e0+ne&&e<s->ne;e++){const unsigned char*q=s->raw+s->eoff[e];U32 target=gm_rt_le32(q),j,back=0;GM_RT_SLOT*t;
   if(q[8]<8)return 1;
   /* A one-way exit from an isolated lot does not make it reachable as a
    * destination. Prefer a demonstrably two-way access chain or a road node. */
   t=gm_rt_get(target>>16);if(t){U32 f=gm_rt_le16(t->raw+2+(target&0xffff)*11+8),n=t->raw[2+(target&0xffff)*11+10],b;
    for(b=f;b<f+n&&b<t->ne;b++)if(gm_rt_le32(t->raw+t->eoff[b])==key){back=1;break;}}
   s=gm_rt_get(key>>16);if(!s)return 0;if(!back)continue;
   for(j=0;j<count&&queue[j]!=target;j++){}if(j<count)continue;
   if(count==16)return 1;queue[count++]=target;
  }
 }return 0;
}
/* Nearest reachable access node, searching this tile and the eight around it. */
static U32 gm_rt_nearest(int lat,int lon){U32 keys[32],distances[32],count=0,k;int dy,dx;
 for(dy=-1;dy<=1;dy++)for(dx=-1;dx<=1;dx++){U32 ord=gm_rt_ord_of(lat+dy*(int)gm_rt_tile,lon+dx*(int)gm_rt_tile),i;GM_RT_SLOT*s;if(ord==0xffffffffu||!(s=gm_rt_get(ord)))continue;
  for(i=0;i<s->nn;i++){int la,lo;U32 d,j;const unsigned char*q=s->raw+2+i*11;if(!q[10])continue;gm_rt_node_pos(s,i,&la,&lo);d=gm_rt_dist(lat,lon,la,lo);if(d>=2000)continue;
   j=count;while(j&&distances[j-1]>d){if(j<32){distances[j]=distances[j-1];keys[j]=keys[j-1];}j--;}
   if(j<32){distances[j]=d;keys[j]=ord<<16|i;if(count<32)count++;}
  }}
 for(k=0;k<count;k++)if(gm_rt_access_connected(keys[k]))return keys[k];return 0xffffffffu;}
/* node table: open addressing on the node id */
static GM_RT_NODE*gm_rt_slotfor(U32 key,int make){U32 h=(key*2654435761u)>>14,i;for(i=0;i<GM_ROUTE_HASH;i++){GM_RT_NODE*n=&gm_rt_nodes[(h+i)&(GM_ROUTE_HASH-1)];if(n->key==key+1)return n;if(!n->key){if(!make)return 0;n->key=key+1;n->g=0xffffffffu;n->closed=0;return n;}}return 0;}
static void gm_rt_push(U32 f,U32 key){U32 i;if(gm_rt_heapn>=GM_ROUTE_HASH)return;i=gm_rt_heapn++;
 while(i){U32 pa=(i-1)/2;if(gm_rt_heap[pa*2]<=f)break;gm_rt_heap[i*2]=gm_rt_heap[pa*2];gm_rt_heap[i*2+1]=gm_rt_heap[pa*2+1];i=pa;}gm_rt_heap[i*2]=f;gm_rt_heap[i*2+1]=key;}
static U32 gm_rt_pop(void){U32 key=gm_rt_heap[1],lf,lk,i=0;gm_rt_heapn--;lf=gm_rt_heap[gm_rt_heapn*2];lk=gm_rt_heap[gm_rt_heapn*2+1];
 for(;;){U32 c=i*2+1;if(c>=gm_rt_heapn)break;if(c+1<gm_rt_heapn&&gm_rt_heap[(c+1)*2]<gm_rt_heap[c*2])c++;if(gm_rt_heap[c*2]>=lf)break;gm_rt_heap[i*2]=gm_rt_heap[c*2];gm_rt_heap[i*2+1]=gm_rt_heap[c*2+1];i=c;}
 gm_rt_heap[i*2]=lf;gm_rt_heap[i*2+1]=lk;return key;}
static const W*gm_route_kind_text(int k){static const W*t[]={L("Start"),L("Continue"),L("Bear right"),L("Turn right"),L("Sharp right"),L("Make a U-turn"),L("Sharp left"),L("Turn left"),L("Bear left"),L("Arrive"),L("Roundabout")};return k>=0&&k<=10?t[k]:L("");}
static int gm_route_turn_kind(int in_deg,int out_deg){int d=((out_deg-in_deg)%360+540)%360-180;
 if(d>-20&&d<20)return GM_TURN_STRAIGHT;if(d>=20&&d<45)return GM_TURN_SLIGHT_RIGHT;if(d>=45&&d<135)return GM_TURN_RIGHT;if(d>=135&&d<170)return GM_TURN_SHARP_RIGHT;
 if(d<=-20&&d>-45)return GM_TURN_SLIGHT_LEFT;if(d<=-45&&d>-135)return GM_TURN_LEFT;if(d<=-135&&d>-170)return GM_TURN_SHARP_LEFT;return GM_TURN_UTURN;}
static int gm_rt_bearing(int la1,int lo1,int la2,int lo2){int d=(la1<0?-la1:la1)/1000000;return gm_map_atan_deg((long long)(la2-la1)*11054/10000,(long long)(lo2-lo1)*11132*gm_map_cos[d>89?89:d]/(10000LL*16384));}
static int gm_rt_turn_delta(int b1,int b2){return ((b2-b1)%360+540)%360-180;}
static int gm_rt_has_edge(U32 u,U32 v){GM_RT_SLOT*s=gm_rt_get(u>>16);U32 e0,ne,e;
 if(!s)return 0;e0=gm_rt_le16(s->raw+2+(u&0xffff)*11+8);ne=s->raw[2+(u&0xffff)*11+10];
 for(e=e0;e<e0+ne&&e<s->ne;e++)if(gm_rt_le32(s->raw+s->eoff[e])==v)return 1;
 return 0;}
/* Decode a short road edge's entry/exit bearings and cumulative signed CCW arc.
 * Returns 0 if cls>=8, len>110 m, or any internal shape bend curves CW > +30 deg. */
static int gm_rt_edge_arc(U32 u,U32 e,U32*out_tgt,U32*out_len,int*b_in,int*b_out,int*arc_turn){
 GM_RT_SLOT*s=gm_rt_get(u>>16);const unsigned char*q;U32 tgt,len,cls,p,ns,j;
 int nla,nlo,tla,tlo,pla,plo,la,lo,first_b=-1,prev_b=-1,arc=0;
 if(!s||e>=s->ne)return 0;q=s->raw+s->eoff[e];tgt=gm_rt_le32(q);len=gm_rt_le16(q+6);cls=q[8];
 if(cls>=8||len>110)return 0;
 gm_rt_node_pos(s,u&0xffff,&nla,&nlo);
 if((tgt>>16)==(u>>16))gm_rt_node_pos(s,tgt&0xffff,&tla,&tlo);
 else{GM_RT_SLOT*ts=gm_rt_get(tgt>>16);if(!ts)return 0;gm_rt_node_pos(ts,tgt&0xffff,&tla,&tlo);if(!(s=gm_rt_get(u>>16)))return 0;}
 p=s->eoff[e]+12;ns=gm_map_varint(s->raw,&p,s->len);pla=la=nla;plo=lo=nlo;
 for(j=0;j<=ns;j++){
  if(j<ns){la+=gm_map_unzz(gm_map_varint(s->raw,&p,s->len));lo+=gm_map_unzz(gm_map_varint(s->raw,&p,s->len));}
  else{la=tla;lo=tlo;}
  if(la!=pla||lo!=plo){int b=gm_rt_bearing(pla,plo,la,lo);
   if(first_b<0)first_b=b;
   else{int td=gm_rt_turn_delta(prev_b,b);if(td>30)return 0;arc+=td;}
   prev_b=b;pla=la;plo=lo;}
 }
 if(first_b<0)return 0;*out_tgt=tgt;*out_len=len;*b_in=first_b;*b_out=prev_b;*arc_turn=arc;return 1;
}
/* Detect whether directed edge (u, e) belongs to a CCW roundabout ring.
 * Only called on edges of the final route (~20-200 edges), never inside A*. */
static int gm_rt_is_rb_edge(U32 u,U32 e){
 U32 v,len0,qn[24],qd[24],vis[24];int b0,b1,arc0,qb[24],qt[24],qh[24],head=0,tail=1,nvis=1;
 if(!gm_rt_edge_arc(u,e,&v,&len0,&b0,&b1,&arc0))return 0;
 if(gm_rt_has_edge(v,u))return 0;
 qn[0]=v;qd[0]=len0;qb[0]=b1;qt[0]=arc0;qh[0]=1;vis[0]=v;
 while(head<tail){
  U32 cur=qn[head],dist=qd[head],e0,ne,oe;int prev_b=qb[head],tsum=qt[head],hops=qh[head];GM_RT_SLOT*s;head++;
  if(hops>=14||dist>420)continue;
  if(!(s=gm_rt_get(cur>>16)))continue;
  e0=gm_rt_le16(s->raw+2+(cur&0xffff)*11+8);ne=s->raw[2+(cur&0xffff)*11+10];
  for(oe=e0;oe<e0+ne;oe++){
   U32 ntgt,nlen;int eb0,eb1,earc,td;
   if(!gm_rt_edge_arc(cur,oe,&ntgt,&nlen,&eb0,&eb1,&earc))continue;
   if(dist+nlen>420)continue;
   td=gm_rt_turn_delta(prev_b,eb0);if(td>28||td<-135)continue;
   if(gm_rt_has_edge(ntgt,cur))continue;
   if(ntgt==u){int ctd=gm_rt_turn_delta(eb1,b0),tot=tsum+td+earc+ctd;
    if(ctd<=28&&ctd>=-135&&hops>=1&&tot<=-290&&tot>=-430)return 1;}
   else if(tail<24){int k,seen=0;for(k=0;k<nvis;k++)if(vis[k]==ntgt){seen=1;break;}
    if(!seen){vis[nvis++]=ntgt;qn[tail]=ntgt;qd[tail]=dist+nlen;qb[tail]=eb1;qt[tail]=tsum+td+earc;qh[tail]=hops+1;tail++;}}
  }
 }
 return 0;
}
static int gm_route_in_roundabout(U32 pt){U32 i;
 for(i=0;i<gm_route_nrb;i++){U32 a=gm_route_rb_spans[i][0]>2?gm_route_rb_spans[i][0]-2:0,b=gm_route_rb_spans[i][1]+2;
  if(pt>=a&&pt<=b)return 1;}
 return 0;
}
/* Snap route origin onto the actual road edge under the vehicle (not an off-road
 * parking-lot junction), preferring drivable roads aligned with travel heading,
 * and capture the forward sub-segment to prepend directly from the car. */
typedef struct{U32 node,u,e,name;int proj_lat,proj_lon,npts,pts[64][2];U32 len_m;int ok;}GM_RT_START_SNAP;
static void gm_rt_snap_start(int lat,int lon,int heading,GM_RT_START_SNAP*out){
 typedef struct{long long score;U32 ord,e,seg,tgt,name;int proj_lat,proj_lon;}CAND;
 CAND cands[8];int nc=0,k,dy,dx,ddeg=lat<0?-lat/1000000:lat/1000000,cosq=gm_map_cos[ddeg>89?89:ddeg];
 out->ok=0;out->npts=0;out->len_m=0;out->name=0xffffff;
 for(dy=-1;dy<=1;dy++)for(dx=-1;dx<=1;dx++){
  U32 ord=gm_rt_ord_of(lat+dy*(int)gm_rt_tile,lon+dx*(int)gm_rt_tile),i;GM_RT_SLOT*s;
  if(ord==0xffffffffu||!(s=gm_rt_get(ord)))continue;
  for(i=0;i<s->nn;i++){
   int nla,nlo;U32 e0=gm_rt_le16(s->raw+2+i*11+8),ne=s->raw[2+i*11+10],e;
   if(!ne)continue;
   gm_rt_node_pos(s,i,&nla,&nlo);
   /* Skip junctions > 350 m away (edges within 350 m of car always have a nearby endpoint). */
   if(nla-lat>3500||lat-nla>3500||nlo-lon>4200||lon-nlo>4200)continue;
   for(e=e0;e<e0+ne&&e<s->ne;e++){
    const unsigned char*q=s->raw+s->eoff[e];U32 tgt=gm_rt_le32(q),cls=q[8],name=q[9]|(U32)q[10]<<8|(U32)q[11]<<16,ns,j,p=s->eoff[e]+12;
    int tla,tlo,pla=nla,plo=nlo,la=nla,lo=nlo;
    if((tgt>>16)==ord){gm_rt_node_pos(s,tgt&0xffff,&tla,&tlo);}
    else{GM_RT_SLOT*ts=gm_rt_get(tgt>>16);if(!ts)continue;gm_rt_node_pos(ts,tgt&0xffff,&tla,&tlo);if(!(s=gm_rt_get(ord)))break;p=s->eoff[e]+12;}
    ns=gm_map_varint(s->raw,&p,s->len);
    for(j=0;j<=ns;j++){
     if(j<ns){la+=gm_map_unzz(gm_map_varint(s->raw,&p,s->len));lo+=gm_map_unzz(gm_map_varint(s->raw,&p,s->len));}
     else{la=tla;lo=tlo;}
     {long long ax=(long long)(plo-lon)*11132*cosq/(10000LL*16384),ay=(long long)(pla-lat)*11054/10000;
      long long sx=(long long)(lo-plo)*11132*cosq/(10000LL*16384),sy=(long long)(la-pla)*11054/10000;
      long long l2=sx*sx+sy*sy,tt=l2?(-ax*sx-ay*sy)*1024/l2:0,qx,qy,d2,pen=0,sc;
      if(tt<0)tt=0;if(tt>1024)tt=1024;qx=ax+sx*tt/1024;qy=ay+sy*tt/1024;d2=qx*qx+qy*qy;
      if(d2<450LL*450){
       if(cls==8)pen+=250LL*250; /* avoid snapping into side parking lots when on a road */
       if(heading>=0&&l2>4){int sb=gm_map_atan_deg(sy,sx),dh=((sb-heading)%360+540)%360-180;
        if(dh<0)dh=-dh;
        if(dh>110)pen+=420LL*420; /* strongly prefer forward-going direction of travel */
        else pen+=(long long)(dh*2)*(dh*2);}
       sc=d2+pen;
       if(nc<8||sc<cands[nc-1].score){
        int pos=nc<8?nc++:7;
        while(pos>0&&cands[pos-1].score>sc){cands[pos]=cands[pos-1];pos--;}
        cands[pos].score=sc;cands[pos].ord=ord;cands[pos].e=e;cands[pos].seg=j;cands[pos].tgt=tgt;cands[pos].name=name;
        cands[pos].proj_lat=pla+(int)((long long)(la-pla)*tt/1024);cands[pos].proj_lon=plo+(int)((long long)(lo-plo)*tt/1024);
       }
      }
     }
     pla=la;plo=lo;
    }
   }
  }
 }
 /* Pick the highest-ranked connected edge candidate (never mutating cache inside the scan). */
 for(k=0;k<nc;k++){
  if(!gm_rt_access_connected(cands[k].tgt))continue;
  {U32 best_ord=cands[k].ord,best_e=cands[k].e,best_seg=cands[k].seg,i,p,ns,j,tgt=cands[k].tgt,src_i=0;
   GM_RT_SLOT*s=gm_rt_get(best_ord),*ts;int nla=0,nlo=0,tla=0,tlo=0,la,lo;
   if(!s)continue;
   for(i=0;i<s->nn;i++){U32 e0=gm_rt_le16(s->raw+2+i*11+8),ne=s->raw[2+i*11+10];if(best_e>=e0&&best_e<e0+ne){src_i=i;gm_rt_node_pos(s,i,&nla,&nlo);break;}}
   if(!(ts=gm_rt_get(tgt>>16)))continue;
   gm_rt_node_pos(ts,tgt&0xffff,&tla,&tlo);
   if(!(s=gm_rt_get(best_ord)))continue;
   p=s->eoff[best_e]+12;ns=gm_map_varint(s->raw,&p,s->len);
   la=nla;lo=nlo;
   out->node=tgt;out->u=(best_ord<<16)|src_i;out->e=best_e;out->name=cands[k].name;out->proj_lat=cands[k].proj_lat;out->proj_lon=cands[k].proj_lon;
   out->pts[0][0]=out->proj_lat;out->pts[0][1]=out->proj_lon;out->npts=1;
   for(j=0;j<ns;j++){
    la+=gm_map_unzz(gm_map_varint(s->raw,&p,s->len));lo+=gm_map_unzz(gm_map_varint(s->raw,&p,s->len));
    if(j>=best_seg&&out->npts<62){out->pts[out->npts][0]=la;out->pts[out->npts][1]=lo;out->npts++;}
   }
   if(out->npts<63){out->pts[out->npts][0]=tla;out->pts[out->npts][1]=tlo;out->npts++;}
   for(j=0;j+1<(U32)out->npts;j++)out->len_m+=gm_rt_dist(out->pts[j][0],out->pts[j][1],out->pts[j+1][0],out->pts[j+1][1]);
   out->ok=1;return;
  }
 }
}
/* 1 = route found (gm_route_*), 0 = no route / no graph / too far for memory.
 * Snaps origin onto the actual road edge under the car (respecting travel heading)
 * and prepends the forward leg from our actual position to the first junction. */
static int gm_route_compute_ex(int slat,int slon,int dlat,int dlon,int heading){U32 start,goal,i,t0=GetTickCount(),explored=0;GM_RT_NODE*n;int glat,glon;GM_RT_START_SNAP ssnap;
 gm_route_active=0;gm_route_npts=gm_route_nturns=gm_route_nrb=0;if(!gm_route_open())return 0;
 gm_rt_snap_start(slat,slon,heading,&ssnap);
 start=ssnap.ok?ssnap.node:gm_rt_nearest(slat,slon);
 goal=gm_rt_nearest(dlat,dlon);if(start==0xffffffffu||goal==0xffffffffu){gm_rt_err=4;return 0;}
 {GM_RT_SLOT*s=gm_rt_get(goal>>16);if(!s){gm_rt_err=5;return 0;}gm_rt_node_pos(s,goal&0xffff,&glat,&glon);}
 for(i=0;i<GM_ROUTE_HASH;i++)gm_rt_nodes[i].key=0;gm_rt_heapn=0;
 n=gm_rt_slotfor(start,1);n->g=0;n->parent=0xffffffffu;n->edge=0xffffffffu;gm_rt_push(0,start);
 while(gm_rt_heapn){U32 cur=gm_rt_pop(),ord=cur>>16,loc=cur&0xffff,e0,ne,e;GM_RT_SLOT*s;GM_RT_NODE*cn=gm_rt_slotfor(cur,0);int la,lo,near_end;
  if(!cn||cn->closed)continue;cn->closed=1;explored++;if(cur==goal)break;
  if(explored>GM_ROUTE_HASH*3/4){gm_rt_err=6;return 0;}   /* memory budget: route too long/complex for the node table */
  if(!(s=gm_rt_get(ord)))continue;gm_rt_node_pos(s,loc,&la,&lo);
  {U32 de=gm_rt_dist(la,lo,slat,slon),dg=gm_rt_dist(la,lo,glat,glon),dm=de<dg?de:dg;near_end=dm<GM_ROUTE_LOCAL_M?8:dm<GM_ROUTE_MID_M?5:4;}   /* highest road class allowed here */
  e0=gm_rt_le16(s->raw+2+loc*11+8);ne=s->raw[2+loc*11+10];
  for(e=e0;e<e0+ne&&e<s->ne;e++){const unsigned char*q=s->raw+s->eoff[e];U32 tgt=gm_rt_le32(q),tm=gm_rt_le16(q+4),cls=q[8],g;GM_RT_NODE*tn;GM_RT_SLOT*ts;int tla,tlo;
   if((int)cls>near_end)continue;
   if(!(ts=gm_rt_get(tgt>>16)))continue;gm_rt_node_pos(ts,tgt&0xffff,&tla,&tlo);
   if(cur==start&&heading>=0){int eb=gm_rt_bearing(la,lo,tla,tlo),dh=((eb-heading)%360+540)%360-180;if(dh<0)dh=-dh;if(dh>110)tm+=150;}
   g=cn->g+tm;tn=gm_rt_slotfor(tgt,1);if(!tn){gm_rt_err=6;return 0;}if(tn->closed||g>=tn->g)continue;
   tn->g=g;tn->parent=cur;tn->edge=ord<<16|e;
   gm_rt_push(g+gm_rt_dist(tla,tlo,glat,glon)*10*115/(31*100),tgt);   /* heuristic: straight line at 70 mph, in 0.1 s, weighted 1.15 */
   s=gm_rt_get(ord);if(!s)break;}}   /* (the target lookup may have evicted the current tile) */
 n=gm_rt_slotfor(goal,0);if(!n||!n->closed){gm_rt_err=7;return 0;}
 gm_route_explored=explored;gm_route_total_s=n->g/10;
 /* walk back: collect edges, then emit points forward */
 {static U32 path[20000];U32 np=0,k=goal;GM_RT_NODE*m;int prev_bear=-1;U32 prev_name=0xffffffffu,dist=0;
  while((m=gm_rt_slotfor(k,0))&&m->edge!=0xffffffffu&&np<20000){path[np++]=m->edge;k=m->parent;}
  {GM_RT_SLOT*s=gm_rt_get(start>>16);int la,lo;if(!s)return 0;gm_rt_node_pos(s,start&0xffff,&la,&lo);
   gm_route_npts=0;gm_route_total_m=0;
   if(ssnap.ok&&ssnap.npts>=2){int q;
    if(gm_rt_dist(slat,slon,ssnap.proj_lat,ssnap.proj_lon)>3){gm_route_pts[gm_route_npts][0]=slat;gm_route_pts[gm_route_npts][1]=slon;gm_route_npts++;}
    for(q=0;q<ssnap.npts&&gm_route_npts<GM_ROUTE_MAXPTS;q++){gm_route_pts[gm_route_npts][0]=ssnap.pts[q][0];gm_route_pts[gm_route_npts][1]=ssnap.pts[q][1];gm_route_npts++;}
    dist=ssnap.len_m;gm_route_total_m=ssnap.len_m;prev_name=ssnap.name;
    prev_bear=gm_rt_bearing(gm_route_pts[gm_route_npts-2][0],gm_route_pts[gm_route_npts-2][1],gm_route_pts[gm_route_npts-1][0],gm_route_pts[gm_route_npts-1][1]);
   }else{
    if(gm_rt_dist(slat,slon,la,lo)>3){gm_route_pts[gm_route_npts][0]=slat;gm_route_pts[gm_route_npts][1]=slon;gm_route_npts++;}
    gm_route_pts[gm_route_npts][0]=la;gm_route_pts[gm_route_npts][1]=lo;gm_route_npts++;
   }}
  gm_route_turns[0].pt=0;gm_route_turns[0].kind=GM_TURN_START;gm_route_turns[0].name=ssnap.ok?ssnap.name:0xffffff;gm_route_turns[0].dist_m=0;gm_route_turns[0].exit_num=0;gm_route_turns[0].exit_dir=1;gm_route_nturns=1;
  {U32 cur_u=start,rb_start_pt=0,rb_start_dist=0;int in_rb=0,rb_exits=0,rb_in_bear=-1;
   if(ssnap.ok&&gm_rt_is_rb_edge(ssnap.u,ssnap.e)){in_rb=1;rb_start_pt=0;rb_start_dist=0;rb_exits=0;rb_in_bear=prev_bear>=0?prev_bear:0;}
   while(np){U32 eid=path[--np],ord=eid>>16,e=eid&0xffff,tgt,ns,j,p,len,name;GM_RT_SLOT*s=gm_rt_get(ord),*ts;int la,lo,first_pt=(int)gm_route_npts,bear,is_rb;const unsigned char*q;
    if(!s)return 0;q=s->raw+s->eoff[e];tgt=gm_rt_le32(q);len=gm_rt_le16(q+6);name=q[9]|(U32)q[10]<<8|(U32)q[11]<<16;p=s->eoff[e]+12;
    la=gm_route_pts[gm_route_npts-1][0];lo=gm_route_pts[gm_route_npts-1][1];ns=gm_map_varint(s->raw,&p,s->len);
    for(j=0;j<ns&&gm_route_npts<GM_ROUTE_MAXPTS;j++){la+=gm_map_unzz(gm_map_varint(s->raw,&p,s->len));lo+=gm_map_unzz(gm_map_varint(s->raw,&p,s->len));gm_route_pts[gm_route_npts][0]=la;gm_route_pts[gm_route_npts][1]=lo;gm_route_npts++;}
    if(!(ts=gm_rt_get(tgt>>16)))return 0;gm_rt_node_pos(ts,tgt&0xffff,&la,&lo);if(gm_route_npts<GM_ROUTE_MAXPTS){gm_route_pts[gm_route_npts][0]=la;gm_route_pts[gm_route_npts][1]=lo;gm_route_npts++;}
    bear=gm_rt_bearing(gm_route_pts[first_pt-1][0],gm_route_pts[first_pt-1][1],gm_route_pts[first_pt][0],gm_route_pts[first_pt][1]);
    is_rb=gm_rt_is_rb_edge(cur_u,e);
    if(is_rb){
     if(!in_rb){in_rb=1;rb_start_pt=(U32)first_pt-1;rb_start_dist=dist;rb_exits=0;rb_in_bear=prev_bear>=0?prev_bear:bear;}
     else{
      /* Passing a roundabout node while staying on the ring: count if it has a non-ring road exit. */
      GM_RT_SLOT*us=gm_rt_get(cur_u>>16);
      if(us){U32 e0=gm_rt_le16(us->raw+2+(cur_u&0xffff)*11+8),ne=us->raw[2+(cur_u&0xffff)*11+10],oe;int found_exit=0;
       for(oe=e0;oe<e0+ne&&!found_exit;oe++){if(oe==e)continue;
        us=gm_rt_get(cur_u>>16);if(!us||oe>=us->ne)break;
        if(us->raw[us->eoff[oe]+8]<8&&!gm_rt_is_rb_edge(cur_u,oe))found_exit=1;}
       if(found_exit&&rb_exits<9)rb_exits++;}
     }
    }else if(in_rb){
     /* Exiting the roundabout onto (cur_u -> tgt): emit ONE clean roundabout instruction. */
     int ex_bear=gm_rt_bearing(gm_route_pts[first_pt-1][0],gm_route_pts[first_pt-1][1],gm_route_pts[gm_route_npts-1][0],gm_route_pts[gm_route_npts-1][1]);
     int ex_ang=gm_rt_turn_delta(rb_in_bear>=0?rb_in_bear:ex_bear,ex_bear);
     unsigned char ex_dir=(unsigned char)(ex_ang>=52&&ex_ang<145?0:ex_ang>-52&&ex_ang<52?1:ex_ang<=-52&&ex_ang>-145?2:3);
     rb_exits++;if(rb_exits<1)rb_exits=1;if(rb_exits>9)rb_exits=9;
     if(gm_route_nturns<GM_ROUTE_MAXTURNS-1){
      /* Anchor turn pt at exit node so the roundabout guidance stays up while circling until exit. */
      gm_route_turns[gm_route_nturns].pt=(U32)first_pt-1;
      gm_route_turns[gm_route_nturns].kind=GM_TURN_ROUNDABOUT;
      gm_route_turns[gm_route_nturns].name=name;
      gm_route_turns[gm_route_nturns].dist_m=rb_start_dist;
      gm_route_turns[gm_route_nturns].exit_num=(unsigned char)rb_exits;
      gm_route_turns[gm_route_nturns].exit_dir=ex_dir;
      gm_route_nturns++;
     }
     if(gm_route_nrb<16){gm_route_rb_spans[gm_route_nrb][0]=rb_start_pt;gm_route_rb_spans[gm_route_nrb][1]=(U32)first_pt;gm_route_nrb++;}
     in_rb=0;
    }else{
     if(prev_bear>=0){int kind=gm_route_turn_kind(prev_bear,bear);
      if((kind!=GM_TURN_STRAIGHT||name!=prev_name)&&gm_route_nturns<GM_ROUTE_MAXTURNS-1){gm_route_turns[gm_route_nturns].pt=(U32)first_pt-1;gm_route_turns[gm_route_nturns].kind=kind==GM_TURN_STRAIGHT?GM_TURN_STRAIGHT:kind;
       gm_route_turns[gm_route_nturns].name=name;gm_route_turns[gm_route_nturns].dist_m=dist;gm_route_turns[gm_route_nturns].exit_num=0;gm_route_turns[gm_route_nturns].exit_dir=1;gm_route_nturns++;}}
     else gm_route_turns[0].name=name;
    }
    prev_name=name;dist+=len;gm_route_total_m+=len;cur_u=tgt;
    prev_bear=gm_rt_bearing(gm_route_pts[gm_route_npts-2][0],gm_route_pts[gm_route_npts-2][1],gm_route_pts[gm_route_npts-1][0],gm_route_pts[gm_route_npts-1][1]);}
   if(in_rb&&gm_route_nrb<16){gm_route_rb_spans[gm_route_nrb][0]=rb_start_pt;gm_route_rb_spans[gm_route_nrb][1]=gm_route_npts-1;gm_route_nrb++;}
  }
  gm_route_turns[gm_route_nturns].pt=gm_route_npts-1;gm_route_turns[gm_route_nturns].kind=GM_TURN_ARRIVE;gm_route_turns[gm_route_nturns].name=0xffffff;gm_route_turns[gm_route_nturns].dist_m=dist;gm_route_turns[gm_route_nturns].exit_num=0;gm_route_turns[gm_route_nturns].exit_dir=1;gm_route_nturns++;}
 if(!gm_route_dest_name[0]||gm_route_dest_lat!=dlat||gm_route_dest_lon!=dlon)gm_route_name_destination(dlat,dlon);
 gm_route_dest_lat=dlat;gm_route_dest_lon=dlon;gm_route_active=1;gm_route_ms=GetTickCount()-t0;return 1;}

/* ---- route on the map, guidance and progress (called from ui/nav-map.c) ---- */
static U32 gm_route_at,gm_route_off_count,gm_route_wrong_count,gm_route_next_turn,gm_route_reroute_at,gm_route_reroute_note_until;
static int gm_route_left_m,gm_route_min_left_m,gm_route_to_turn_m,gm_route_arrived,gm_route_need_reroute,gm_route_snap_lat,gm_route_snap_lon;
static int gm_route_forward_bearing(U32 idx){U32 j=idx+1;
 while(j+1<gm_route_npts&&gm_rt_dist(gm_route_pts[idx][0],gm_route_pts[idx][1],gm_route_pts[j][0],gm_route_pts[j][1])<20)j++;
 if(j>=gm_route_npts)j=gm_route_npts-1;
 if(j<=idx)return -1;
 return gm_rt_bearing(gm_route_pts[idx][0],gm_route_pts[idx][1],gm_route_pts[j][0],gm_route_pts[j][1]);
}
/* Project onto the route segment, measure untravelled leg, and detect both
 * off-route (>35 m) and wrong-way travel (heading >110 deg opposite or growing distance). */
static void gm_route_progress_ex(int lat,int lon,int heading,int speed10){U32 i,from,to,best=gm_route_at;long long bd=-1;int snaplat=lat,snaplon=lon,d=lat<0?-lat/1000000:lat/1000000,cosq=gm_map_cos[d>89?89:d];
 if(!gm_route_active||gm_route_npts<2||!gm_route_nturns)return;
 from=gm_route_at>4?gm_route_at-4:0;to=gm_route_at+400<gm_route_npts-1?gm_route_at+400:gm_route_npts-1;
 for(i=from;i<to;i++){
  long long ax=(long long)(gm_route_pts[i][1]-lon)*11132*cosq/(10000LL*16384),ay=(long long)(gm_route_pts[i][0]-lat)*11054/10000;
  long long dx=(long long)(gm_route_pts[i+1][1]-gm_route_pts[i][1])*11132*cosq/(10000LL*16384),dy=(long long)(gm_route_pts[i+1][0]-gm_route_pts[i][0])*11054/10000;
  long long len=dx*dx+dy*dy,t=len?(-ax*dx-ay*dy)*1024/len:0,x,y,e;if(t<0)t=0;if(t>1024)t=1024;
  x=ax+dx*t/1024;y=ay+dy*t/1024;e=x*x+y*y;
  if(bd<0||e<bd||(e==bd&&i>best)){bd=e;best=i;snaplat=gm_route_pts[i][0]+(int)((long long)(gm_route_pts[i+1][0]-gm_route_pts[i][0])*t/1024);snaplon=gm_route_pts[i][1]+(int)((long long)(gm_route_pts[i+1][1]-gm_route_pts[i][1])*t/1024);}
 }
 gm_route_at=best;gm_route_snap_lat=snaplat;gm_route_snap_lon=snaplon;gm_route_off_count=bd>350LL*350?gm_route_off_count+1:0;
 while(gm_route_next_turn<gm_route_nturns-1&&gm_route_turns[gm_route_next_turn].pt<=gm_route_at)gm_route_next_turn++;
 {U32 k;int to_turn=(int)gm_rt_dist(lat,lon,snaplat,snaplon),left;
  to_turn+=(int)gm_rt_dist(snaplat,snaplon,gm_route_pts[best+1][0],gm_route_pts[best+1][1]);
  for(k=best+1;k+1<=gm_route_turns[gm_route_next_turn].pt&&k+1<gm_route_npts;k++)to_turn+=(int)gm_rt_dist(gm_route_pts[k][0],gm_route_pts[k][1],gm_route_pts[k+1][0],gm_route_pts[k+1][1]);
  left=to_turn;for(;k+1<gm_route_npts;k++)left+=(int)gm_rt_dist(gm_route_pts[k][0],gm_route_pts[k][1],gm_route_pts[k+1][0],gm_route_pts[k+1][1]);
  gm_route_to_turn_m=to_turn;gm_route_left_m=left;gm_route_arrived=left<=15&&gm_route_next_turn==gm_route_nturns-1;
  if(gm_route_min_left_m<=0||left<gm_route_min_left_m)gm_route_min_left_m=left;
  if(heading>=0&&speed10>=18&&!gm_route_arrived&&!gm_route_in_roundabout(best)){int rb=gm_route_forward_bearing(best);
   if(rb>=0){int dh=((heading-rb)%360+540)%360-180;if(dh<0)dh=-dh;
    if(dh>=110)gm_route_wrong_count++;else if(dh<=75)gm_route_wrong_count=0;}}
  else if(speed10<10||gm_route_in_roundabout(best))gm_route_wrong_count=0;
  gm_route_need_reroute=!gm_route_arrived&&(gm_route_off_count>=3||gm_route_wrong_count>=5||(speed10>=18&&!gm_route_in_roundabout(best)&&gm_route_left_m>gm_route_min_left_m+45));
 }}
static void gm_route_progress(int lat,int lon){gm_route_progress_ex(lat,lon,-1,0);}
static int gm_route_start_headed(int slat,int slon,int dlat,int dlon,int heading){int ok=gm_route_compute_ex(slat,slon,dlat,dlon,heading);gm_route_at=0;gm_route_arrived=0;gm_route_next_turn=gm_route_nturns>1?1:0;gm_route_off_count=0;gm_route_wrong_count=0;gm_route_need_reroute=0;gm_route_min_left_m=0;if(ok)gm_route_progress(slat,slon);return ok;}
static int gm_route_start(int slat,int slon,int dlat,int dlon){return gm_route_start_headed(slat,slon,dlat,dlon,-1);}
static void gm_route_end(void){gm_route_active=gm_route_arrived=gm_route_need_reroute=0;gm_route_npts=gm_route_nturns=gm_route_nrb=0;gm_route_off_count=gm_route_wrong_count=0;gm_route_min_left_m=0;}
/* Keep road lettering out of the active ribbon. Test the projected centreline
 * against the label box padded by the maximum half-width of the ribbon.
 * Cohen-Sutherland clipping avoids rejecting labels merely inside a diagonal
 * segment's bounding box, without reading pixels back from the CE framebuffer. */
static int gm_route_label_code(int x,int y,const RECT*b){return (x<b->left?1:x>b->right?2:0)|(y<b->top?4:y>b->bottom?8:0);}
static int gm_route_label_clear(const GM_MAP_CAM*k,const RECT*box){U32 i;RECT b=*box;
 if(!gm_route_active)return 1;b.left-=7;b.right+=7;b.top-=7;b.bottom+=7;
 for(i=gm_route_at;i+1<gm_route_npts&&i<gm_route_at+3000;i++){
  long long r0,z0,r1,z1;int x0,y0,x1,y1,step;
  gm_map_to_cam(k,gm_route_pts[i][0],gm_route_pts[i][1],&r0,&z0);gm_map_to_cam(k,gm_route_pts[i+1][0],gm_route_pts[i+1][1],&r1,&z1);
  if((z0<GM_MAP_NEAR&&z1<GM_MAP_NEAR)||(z0>40000&&z1>40000))continue;
  if(z0<GM_MAP_NEAR){r0=r1+(r0-r1)*(z1-GM_MAP_NEAR)/(z1-z0);z0=GM_MAP_NEAR;}
  if(z1<GM_MAP_NEAR){r1=r0+(r1-r0)*(z0-GM_MAP_NEAR)/(z0-z1);z1=GM_MAP_NEAR;}
  x0=gm_map_proj_x(k,r0,z0);y0=gm_map_proj_y(k,z0);x1=gm_map_proj_x(k,r1,z1);y1=gm_map_proj_y(k,z1);
  for(step=0;step<8;step++){int c0=gm_route_label_code(x0,y0,&b),c1=gm_route_label_code(x1,y1,&b),c,x,y;
   if(!(c0|c1))return 0;if(c0&c1)break;c=c0?c0:c1;
   if(c&8){if(y1==y0)break;x=x0+(int)((long long)(x1-x0)*(b.bottom-y0)/(y1-y0));y=b.bottom;}
   else if(c&4){if(y1==y0)break;x=x0+(int)((long long)(x1-x0)*(b.top-y0)/(y1-y0));y=b.top;}
   else if(c&2){if(x1==x0)break;y=y0+(int)((long long)(y1-y0)*(b.right-x0)/(x1-x0));x=b.right;}
   else{if(x1==x0)break;y=y0+(int)((long long)(y1-y0)*(b.left-x0)/(x1-x0));x=b.left;}
   if(c0){x0=x;y0=y;}else{x1=x;y1=y;}
  }
 }return 1;
}
static void gm_route_draw2d(H dc,const GM_MAP_VIEW*v){static POINT pts[GM_ROUTE_MAXPTS];U32 i,n=0,start_i=gm_route_at+1;H pen,old;int pass;
 if(!gm_route_active||gm_route_npts<2)return;
 /* Always start the drawn route from our actual current car position forward. */
 {int cla=gm_map_car_lat3?gm_map_car_lat3:(gm_route_snap_lat?gm_route_snap_lat:gm_route_pts[gm_route_at][0]);
  int clo=gm_map_car_lon3?gm_map_car_lon3:(gm_route_snap_lon?gm_route_snap_lon:gm_route_pts[gm_route_at][1]);
  pts[n].x=gm_map_sx(v,clo);pts[n].y=gm_map_sy(v,cla);n++;
  while(start_i+1<gm_route_npts&&gm_rt_dist(cla,clo,gm_route_pts[start_i][0],gm_route_pts[start_i][1])<6)start_i++;
  for(i=start_i;i<gm_route_npts&&n<GM_ROUTE_MAXPTS;i++){pts[n].x=gm_map_sx(v,gm_route_pts[i][1]);pts[n].y=gm_map_sy(v,gm_route_pts[i][0]);n++;}}
 if(n<2)return;
 for(pass=0;pass<2;pass++){pen=CreatePen(0,pass?3:5,pass?gm_theme(GM_T_ROUTE):gm_theme(GM_T_PANEL));if(!pen)continue;old=SelectObject(dc,pen);Polyline(dc,pts,(int)n);SelectObject(dc,old);DeleteObject(pen);}}
static void gm_route_draw3d(H dc,const GM_MAP_CAM*k){U32 i,start_i=gm_route_at+1;static H pens[2][GM_MAP_CLASSES][GM_MAP_PENS];static int rstyle=-1;int pass,a,b,c,st_key=gm_map_style==3?1:gm_map_style;
 int cla,clo;
 if(!gm_route_active||gm_route_npts<2)return;
 if(rstyle!=st_key){for(a=0;a<2;a++)for(b=0;b<GM_MAP_CLASSES;b++)for(c=0;c<GM_MAP_PENS;c++)if(pens[a][b][c]){DeleteObject(pens[a][b][c]);pens[a][b][c]=0;}rstyle=st_key;}
 cla=gm_map_car_lat3?gm_map_car_lat3:(gm_route_snap_lat?gm_route_snap_lat:gm_route_pts[gm_route_at][0]);
 clo=gm_map_car_lon3?gm_map_car_lon3:(gm_route_snap_lon?gm_route_snap_lon:gm_route_pts[gm_route_at][1]);
 /* Skip route vertices already behind or within 8 m of the car so the ribbon
  * emerges cleanly from directly under the car forward down the road. */
 while(start_i+1<gm_route_npts&&gm_rt_dist(cla,clo,gm_route_pts[start_i][0],gm_route_pts[start_i][1])<8)start_i++;
 for(pass=0;pass<2;pass++){
  if(start_i<gm_route_npts)gm_map_segment3d(dc,k,cla,clo,gm_route_pts[start_i][0],gm_route_pts[start_i][1],12,pass==0,pens);
  for(i=start_i;i+1<gm_route_npts&&i<gm_route_at+3000;i++){
   gm_map_segment3d(dc,k,gm_route_pts[i][0],gm_route_pts[i][1],gm_route_pts[i+1][0],gm_route_pts[i+1][1],12,pass==0,pens);}}
}
static W*gm_route_miles(W*o,int m){int tenths=(m*10+804)/1609;if(m<300){o=controller_number(o,(m*328+50)/100/10*10);return controller_copy(o,L(" ft"));}o=controller_number(o,tenths/10);*o++='.';*o++=(W)('0'+tenths%10);*o=0;return controller_copy(o,L(" mi"));}
#include "nav-turn-icon.c"
#include "nav-destination.c"
static void gm_route_eta_text(W*t){W*o=t;U32 left_s=gm_route_total_m?(U32)((long long)gm_route_total_s*gm_route_left_m/gm_route_total_m):0;
 o=controller_number(o,(int)((left_s+30)/60));o=controller_copy(o,L(" min  "));gm_route_miles(o,gm_route_left_m);}
static void gm_route_guidance_draw(H dc){W t[160],*o;const GM_ROUTE_TURN*tr;
 if(!gm_route_active||!gm_route_nturns)return;tr=&gm_route_turns[gm_route_next_turn<gm_route_nturns?gm_route_next_turn:gm_route_nturns-1];
 shape(dc,1,8,GM_MAP_Y0+6,600,62,gm_map_style?12:14,gm_theme(GM_T_PANEL),gm_theme(GM_T_BORDER),gm_map_style?1:2);
 if(gm_route_arrived){gm_route_arrow(dc,16,GM_MAP_Y0+11,GM_TURN_ARRIVE);label(dc,L("Arrived"),80,GM_MAP_Y0+8,510,58,24,gm_theme(GM_T_INK),1);return;}
 gm_route_arrow_ex(dc,16,GM_MAP_Y0+11,tr->kind,tr->exit_dir);
 o=gm_route_miles(t,gm_route_to_turn_m);label(dc,t,76,GM_MAP_Y0+8,120,58,gm_map_style?22:24,gm_theme(GM_T_INK),1);
 if(tr->kind==GM_TURN_ROUNDABOUT){
  static const W*ord[]={L("Exit"),L("1st exit"),L("2nd exit"),L("3rd exit"),L("4th exit"),L("5th exit"),L("6th exit")};
  int ex=tr->exit_num;
  if(ex>=1&&ex<=6)o=controller_copy(t,ord[ex]);
  else{o=controller_copy(t,L("Exit "));o=controller_number(o,ex>0?ex:1);}
  if(!(tr->name<gm_map_names_count&&gm_map_names_load())){o=controller_copy(t,L("Roundabout, "));if(ex>=1&&ex<=6)o=controller_copy(o,ord[ex]);else o=controller_number(o,ex>0?ex:1);}
 }else{
  o=controller_copy(t,gm_route_kind_text(tr->kind));
 }
 if(tr->kind!=GM_TURN_ARRIVE&&tr->name<gm_map_names_count&&gm_map_names_load()){const char*s=gm_map_names+gm_map_name_at[tr->name];int i=0;o=controller_copy(o,L(" onto "));while(s[i]&&i<40){*o++=(W)(unsigned char)s[i];i++;}*o=0;}
 label(dc,t,200,GM_MAP_Y0+8,400,58,gm_map_style?16:17,gm_theme(GM_T_INK),1);
 /* Compact ETA badge directly under the top guidance card (no bottom road bar). */
 {int rerouted=gm_route_reroute_note_until?(int)(gm_route_reroute_note_until-GetTickCount())>0:0;
  if(!rerouted)gm_route_reroute_note_until=0;
  o=t;if(rerouted)o=controller_copy(o,L("Rerouted  "));gm_route_eta_text(o);
  shape(dc,1,8,GM_MAP_Y0+72,rerouted?248:176,28,10,gm_theme(GM_T_PANEL),gm_theme(GM_T_BORDER),1);
  label(dc,t,14,GM_MAP_Y0+72,rerouted?236:164,28,13,rerouted?gm_theme(GM_T_ROUTE):gm_theme(GM_T_MUTED),rerouted);}}
