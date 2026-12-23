/* The same Comic Sans face as Home, with its baseline aligned to the road.
 * CE supports LOGFONT escapement and ExtTextOutW. Cache the 19 readable angles. */
static int gm_map_short_name(W*out,const char*s){
 static const char*full[]={"Street","Avenue","Boulevard","Parkway","Road","Drive","Northeast","Northwest","Southeast","Southwest"};
 static const char*shorter[]={"St","Ave","Blvd","Pkwy","Rd","Dr","NE","NW","SE","SW"};
 int n=0;while(*s&&n<42){int i,k,hit=0;
  for(i=0;i<10;i++){for(k=0;full[i][k]&&s[k]==full[i][k];k++){}if(!full[i][k]&&(!s[k]||s[k]==' ')){
   int j;for(j=0;shorter[i][j]&&n<42;j++)out[n++]=(W)shorter[i][j];s+=k;hit=1;break;}}
  if(!hit){do{out[n++]=(W)(unsigned char)*s++;}while(*s&&*s!=' '&&n<42);}
  if(*s==' '&&n<42){out[n++]=' ';s++;}
 }out[n]=0;return n;
}
#ifndef GM_MAP_HOST
extern int ExtTextOutW(H,int,int,U32,const void*,const W*,U32,const int*);
extern U32 SetTextAlign(H,U32);
static void gm_map_road_text(H dc,const W*t,int cx,int cy,int angle,int size){
 static H cache[2][2][19];H(*fonts)[19]=cache[gm_map_style!=0];FONT f={0};H old;U32 align;int i,n=0,index,level=size>13;
 angle=((angle+95)/10)*10-90;if(angle<-90)angle=-90;if(angle>90)angle=90;index=(angle+90)/10;
 if(!fonts[level][index]){const W*name=gm_map_style?L("HDR"):L("Comic Sans MS");f.height=-size;f.weight=400;f.quality=4;f.escapement=f.orientation=angle*10;for(i=0;name[i];i++)f.face[i]=name[i];fonts[level][index]=CreateFontIndirectW(&f);}
 if(!fonts[level][index])return;while(t[n])n++;
 old=SelectObject(dc,fonts[level][index]);align=SetTextAlign(dc,30);SetBkMode(dc,1);
 SetTextColor(dc,gm_aerial_visible?GM_MAP_RGB(18,26,32):gm_map_style?gm_theme(GM_T_PANEL):GM_MAP_RGB(252,250,231));
 /* Crisp single drop-shadow + fill (2 rotated TrueType draws instead of 5: 2.5x faster on WinCE). */
 ExtTextOutW(dc,cx+1,cy+5,0,0,t,(U32)n,0);
 SetTextColor(dc,gm_aerial_visible?GM_MAP_RGB(252,254,255):gm_map_style?gm_theme(GM_T_INK):GM_MAP_RGB(89,99,87));ExtTextOutW(dc,cx,cy+4,0,0,t,(U32)n,0);
 SetTextAlign(dc,align);SelectObject(dc,old);
}
#else
static void gm_map_road_text(H dc,const W*t,int cx,int cy,int angle,int size){int prior=host_font_variant;U32 oldink=host_road_ink,oldhalo=host_road_halo;host_font_variant=gm_map_style?1:0;host_road_ink=gm_aerial_visible?rgb(252,254,255):gm_map_style?gm_theme(GM_T_INK):rgb(89,99,87);host_road_halo=gm_aerial_visible?rgb(18,26,32):gm_map_style?gm_theme(GM_T_GROUND):rgb(252,250,231);host_road_text(dc,t,cx,cy,angle,size);host_font_variant=prior;host_road_ink=oldink;host_road_halo=oldhalo;}
#endif
