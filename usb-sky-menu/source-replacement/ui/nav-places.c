/* Offline named places: curated Fort Gordon spots (satellite-verified, zero heap)
 * plus optional statewide AZPO v1 index for destinations outside Fort Gordon. */
typedef struct{int lat,lon;unsigned char pri;const W*name;}GM_FG_SPOT;
/* pri: 1 = major post landmark, 2 = building/facility/dining, 3 = detail spot */
static const GM_FG_SPOT gm_fg_spots[]={
 /* Favorites & major post landmarks */
 {33409953,-82133808,1,L("Candlewood Suites")},
 {33408302,-82135446,1,L("Post Exchange (PX)")},
 {33409825,-82137247,1,L("Fort Eisenhower Commissary")},
 {33418191,-82154324,1,L("DFAC 13")},
 {33426162,-82139270,1,L("Fisher Hall")},
 {33422457,-82149427,1,L("Student Parking 1")},
 {33424313,-82136377,1,L("Darling Hall")},
 {33420450,-82144500,1,L("Barton Field")},
 {33430338,-82125856,1,L("Eisenhower Med Ctr")},
 {33433892,-82117859,1,L("Gate 1 (Main Gate)")},
 {33395921,-82119897,1,L("Gate 5")},
 {33413431,-82168630,1,L("ARCYBER HQ")},
 {33424325,-82140529,1,L("Cyber Ctr Excellence")},
 {33420646,-82136476,1,L("Freedom Park")},
 {33418151,-82161572,1,L("The Gordon Club")},
 {33383209,-82139920,1,L("Eisenhower Golf Club")},
 /* Major facilities, gyms, chapels, dining, medical & recreation */
 {33413753,-82139419,2,L("Gordon Lanes Bowling")},
 {33419167,-82137467,2,L("Woodworth Library")},
 {33413094,-82138426,2,L("Command Support Ctr")},
 {33414179,-82135986,2,L("Burger King")},
 {33413532,-82136507,2,L("Huddle House")},
 {33416576,-82131208,2,L("Outdoor Pool")},
 {33419031,-82149893,2,L("Victory Gym (Gym 3)")},
 {33422375,-82140743,2,L("Gordon Gym (Gym 4)")},
 {33422415,-82152927,2,L("Signal Theater")},
 {33418331,-82146545,2,L("Bicentennial Chapel")},
 {33422343,-82139907,2,L("Good Shepherd Chapel")},
 {33424335,-82141743,2,L("Connelly Clinic")},
 {33419140,-82152015,2,L("Snyder Dental Clinic")},
 {33427286,-82128122,2,L("Tingay Dental Clinic")},
 {33420720,-82153988,2,L("Barton Softball")},
 {33422820,-82147414,2,L("15th Signal Bde HQ")},
 {33422924,-82141861,2,L("DFAC 6")},
 {33422965,-82148913,2,L("Cyber Hall")},
 {33432864,-82118557,2,L("Visitor Center")},
 {33430646,-82117316,2,L("Gate 1 Express")},
 {33398442,-82123110,2,L("Gate 5 Express")},
 {33405695,-82127095,2,L("Freedom Park School")},
 {33426139,-82122135,2,L("IHG Army Hotel")},
 {33417622,-82131790,2,L("IHG Ring Hall")},
 {33419350,-82123500,2,L("Olive Terrace Housing")},
 {33417325,-82171630,2,L("Bingo Palace")},
 {33415705,-82144663,2,L("Qdoba")},
 {33423513,-82158051,2,L("30th AG / TMC 4")},
 {33419394,-82162833,2,L("Child Dev Center")},
 {33422472,-82144037,2,L("Fire Station")},
 /* Detail spots, halls, tracks, ponds & food */
 {33407835,-82135295,3,L("Starbucks (PX)")},
 {33407659,-82134859,3,L("Popeyes")},
 {33407924,-82135301,3,L("Subway (PX)")},
 {33424266,-82138319,3,L("Subway")},
 {33425161,-82151137,3,L("Starbucks (Signal)")},
 {33406033,-82132574,3,L("Half-Mile Track")},
 {33405873,-82123273,3,L("Community Gardens")},
 {33420700,-82158300,3,L("Barton Field Track")},
 {33419750,-82140800,3,L("Barton East Track")},
 {33418138,-82158902,3,L("Vincent Hall")},
 {33418295,-82160171,3,L("Luketina Hall")},
 {33422951,-82143945,3,L("551st Signal Bn")},
 {33424042,-82155168,3,L("Gasiewicz Annex")},
 {33424958,-82153398,3,L("Back Hall")},
 {33425993,-82151592,3,L("Cobb Hall")},
 {33426001,-82153221,3,L("Dixon Hall")},
 {33426111,-82148885,3,L("Brant Hall")},
 {33426989,-82142406,3,L("Saltzman Hall")},
 {33427318,-82141101,3,L("Allen Hall")},
 {33422200,-82122000,3,L("Olive Terrace Pond")},
 {33426300,-82134200,3,L("Hospital Track")},
 {33428500,-82134200,3,L("Medical Barracks")},
 {33409000,-82170000,3,L("ARCYBER Solar Lot")},
 {33415821,-82163202,3,L("Wilkerson Playground")},
 {33416300,-82165200,3,L("Wilkerson Pond")},
 {33404600,-82137500,3,L("PX Logistics Yard")},
 {33397500,-82118000,3,L("Gate 5 Housing")}
};
#define GM_FG_SPOTS_COUNT ((int)(sizeof gm_fg_spots/sizeof gm_fg_spots[0]))

static unsigned char*gm_places_data;static U32 gm_places_count,gm_places_strings;static int gm_places_tried;
static int gm_places_load(void){H file;unsigned char hdr[16];U32 got,n;
 if(gm_places_tried)return gm_places_data!=0;gm_places_tried=1;
#ifdef GM_MAP_HOST
 file=(H)fopen("D:/AzeraMapBuild/out/surfaces/places.azpoi","rb");if(!file)return 0;
#else
 file=CreateFileW(L("\\DiskB\\Maps\\places.azpoi"),0x80000000u,1,0,3,0x80,0);
 if(file==(H)0xffffffffu)file=CreateFileW(L("\\DiskA3\\GMarket\\Maps\\places.azpoi"),0x80000000u,1,0,3,0x80,0);
 if(file==(H)0xffffffffu)return 0;
#endif
 if(!ReadFile(file,hdr,16,&got,0)||got!=16||hdr[0]!='A'||hdr[1]!='Z'||hdr[2]!='P'||hdr[3]!='O'||gm_map_le32(hdr+4)!=1)goto done;
 gm_places_count=gm_map_le32(hdr+8);gm_places_strings=gm_map_le32(hdr+12);
 if(gm_places_count>200000u||gm_places_strings>10000000u)goto done;n=gm_places_count*12+gm_places_strings;
 gm_places_data=(unsigned char*)gm_map_alloc(n);if(gm_places_data&&(!ReadFile(file,gm_places_data,n,&got,0)||got!=n))gm_places_data=0;
done:
#ifdef GM_MAP_HOST
 fclose((FILE*)file);
#else
 CloseHandle(file);
#endif
 return gm_places_data!=0;
}

static void gm_route_name_destination(int lat,int lon){U32 i,at=0;long long best=1200LL*1200;int cosq=gm_map_cos[(lat<0?-lat:lat)/1000000];
 gm_route_dest_name[0]=0;
 /* Check curated Fort Gordon spots first (avoids loading 5 MB statewide index while on post). */
 {int k,bestk=-1;long long bd=1500LL*1500;
  for(k=0;k<GM_FG_SPOTS_COUNT;k++){
   long long dy=(long long)(gm_fg_spots[k].lat-lat)*11054/10000,dx=(long long)(gm_fg_spots[k].lon-lon)*11132*cosq/(10000LL*16384),d=dx*dx+dy*dy;
   if(d<bd){bd=d;bestk=k;}}
  if(bestk>=0){controller_copy(gm_route_dest_name,gm_fg_spots[bestk].name);return;}}
 if(gm_places_load())for(i=0;i<gm_places_count;i++){unsigned char*r=gm_places_data+i*12;long long dy=((int)gm_map_le32(r)-lat)*11054LL/10000,dx=((int)gm_map_le32(r+4)-lon)*11132LL*cosq/(10000LL*16384),d=dx*dx+dy*dy;
  if(d<best){best=d;at=i+1;}}
 if(at){U32 off=gm_map_le32(gm_places_data+(at-1)*12+8),k=0;unsigned char*s=gm_places_data+gm_places_count*12;
  while(off+1<gm_places_strings&&k<127){W ch=(W)(s[off]|s[off+1]<<8);off+=2;if(!ch)break;gm_route_dest_name[k++]=ch;}gm_route_dest_name[k]=0;}
 if(!gm_route_dest_name[0]){W*o=controller_copy(gm_route_dest_name,L("Map point "));o=controller_number(o,lat);o=controller_copy(o,L(", "));controller_number(o,lon);}
}

/* Draw crisp Fort Gordon landmark pins & pill labels on 2D and 3D maps (vector & satellite). */
static void gm_places_draw_badge(H dc,int sx,int sy,const W*name,int pri){
 int len=0,bw,bh=18,lx,ly;U32 fill,edge,ink,dotc;
 while(name[len]&&len<32)len++;
 bw=len*6+14;if(bw<44)bw=44;if(bw>170)bw=170;
 lx=sx-bw/2;ly=sy-bh-6;
 if(lx<8)lx=8;if(lx+bw>708)lx=708-bw;
 dotc=pri==1?GM_MAP_RGB(232,74,62):pri==2?GM_MAP_RGB(46,134,222):GM_MAP_RGB(56,168,116);
 if(gm_aerial_visible||gm_map_style==2){fill=GM_MAP_RGB(24,34,42);edge=GM_MAP_RGB(190,214,222);ink=GM_MAP_RGB(248,252,255);}
 else{fill=GM_MAP_RGB(252,253,249);edge=GM_MAP_RGB(142,162,160);ink=GM_MAP_RGB(34,54,60);}
 shape(dc,1,sx-4,sy-4,9,9,9,dotc,GM_MAP_RGB(255,255,255),1);
 shape(dc,1,lx,ly,bw,bh,8,fill,edge,1);
 gm_map_text(dc,name,lx+2,ly,bw-4,bh,11,ink,pri==1);
}

static void gm_places_draw2d(H dc,const GM_MAP_VIEW*v){
 RECT taken[24];int placed=0,maxpri,pass,i,j;
 if(v->span>120000)return;
 maxpri=v->span<=15000?3:v->span<=40000?2:1;
 for(pass=1;pass<=maxpri&&placed<20;pass++){
  for(i=0;i<GM_FG_SPOTS_COUNT&&placed<20;i++){const GM_FG_SPOT*s=&gm_fg_spots[i];int sx,sy,len=0,bw,hit=0;RECT b;
   if(s->pri!=pass)continue;
   sx=gm_map_sx(v,s->lon);sy=gm_map_sy(v,s->lat);
   if(sx<28||sx>692||sy<76||sy>GM_MAP_H-18)continue;
   if(sx<160&&sy>GM_MAP_H-84)continue; /* keep clear of driver-side Satellite button */
   if(gm_route_active&&sx<220&&sy<112)continue; /* keep clear of ETA pill */
   while(s->name[len]&&len<32)len++;bw=len*6+14;if(bw<44)bw=44;if(bw>170)bw=170;
   b.left=sx-bw/2-4;b.right=sx+bw/2+4;b.top=sy-26;b.bottom=sy+6;
   for(j=0;j<placed;j++)if(b.left<taken[j].right&&b.right>taken[j].left&&b.top<taken[j].bottom&&b.bottom>taken[j].top){hit=1;break;}
   if(hit)continue;
   taken[placed++]=b;
   gm_places_draw_badge(dc,sx,sy,s->name,s->pri);
  }
 }
}

static void gm_places_draw3d(H dc,const GM_MAP_CAM*k){
 typedef struct{int idx,sx,sy,z,pri;}SC;
 SC cand[32];int nc=0,placed=0,i,j;RECT taken[14];
 /* Quick reject if outside Fort Gordon area */
 if(k->lat<33370000||k->lat>33450000||k->lon<-82190000||k->lon>-82090000)return;
 for(i=0;i<GM_FG_SPOTS_COUNT;i++){const GM_FG_SPOT*s=&gm_fg_spots[i];long long r,z;int sx,sy;
  gm_map_to_cam(k,s->lat,s->lon,&r,&z);
  if(z<120||z>(s->pri==1?16000:s->pri==2?10000:6000))continue;
  sx=gm_map_proj_x(k,r,z);sy=gm_map_proj_y(k,z);
  if(sx<36||sx>688||sy<GM_MAP_HORIZON+38||sy>GM_MAP_H-22)continue;
  if(sx<160&&sy>GM_MAP_H-84)continue;
  if(gm_route_active&&sx<220&&sy<112)continue;
  if(nc<32){cand[nc].idx=i;cand[nc].sx=sx;cand[nc].sy=sy;cand[nc].z=(int)z;cand[nc].pri=s->pri;nc++;}
 }
 /* Sort: higher priority first, then closer to camera */
 for(i=1;i<nc;i++){SC t=cand[i];j=i-1;while(j>=0&&(cand[j].pri>t.pri||(cand[j].pri==t.pri&&cand[j].z>t.z))){cand[j+1]=cand[j];j--;}cand[j+1]=t;}
 for(i=0;i<nc&&placed<12;i++){const GM_FG_SPOT*s=&gm_fg_spots[cand[i].idx];int sx=cand[i].sx,sy=cand[i].sy,len=0,bw,hit=0;RECT b;
  while(s->name[len]&&len<32)len++;bw=len*6+14;if(bw<44)bw=44;if(bw>170)bw=170;
  b.left=sx-bw/2-6;b.right=sx+bw/2+6;b.top=sy-28;b.bottom=sy+6;
  if(b.right>gm_map_car_bounds.left-10&&b.left<gm_map_car_bounds.right+10&&b.bottom>gm_map_car_bounds.top-10&&b.top<gm_map_car_bounds.bottom+10)continue;
  if(gm_route_active&&!gm_route_label_clear(k,&b))continue;
  for(j=0;j<placed;j++)if(b.left<taken[j].right&&b.right>taken[j].left&&b.top<taken[j].bottom&&b.bottom>taken[j].top){hit=1;break;}
  if(hit)continue;
  taken[placed++]=b;
  gm_places_draw_badge(dc,sx,sy,s->name,s->pri);
 }
}
