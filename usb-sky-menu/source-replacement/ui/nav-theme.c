/* Layer profiles: 0 = illustrated baseline, 1 = shaded vector daylight, 2 = night, 3 = blended 3D hybrid (default).
 * Hybrid uses soft-blended Fort Gordon satellite + shaded 3D buildings + translucent painted hardball roads,
 * falling back automatically to shaded vector daylight outside imagery coverage. */
static int gm_map_style=3;
enum{GM_T_GROUND,GM_T_ROAD,GM_T_ROAD_EDGE,GM_T_PARKING,GM_T_PANEL,GM_T_BORDER,GM_T_INK,GM_T_MUTED,GM_T_ROUTE,GM_T_ROOF,GM_T_WALL_LIGHT,GM_T_WALL_DARK,GM_T_TREE_LIGHT,GM_T_TREE_DARK,GM_T_SKY,GM_T_SKY_LOW};
static U32 gm_theme(int token){
 static const unsigned char colors[3][16][3]={
  {{236,232,218},{123,136,140},{84,104,111},{166,175,173},{248,255,253},{72,117,171},{29,61,99},{72,117,171},{41,98,255},{223,222,200},{192,199,181},{172,188,173},{123,170,124},{95,147,110},{161,212,229},{219,234,238}},
  {{231,236,223},{104,112,120},{68,76,84},{164,172,168},{248,250,247},{205,214,210},{42,58,64},{104,123,123},{49,112,212},{224,226,216},{214,218,208},{184,194,186},{134,174,126},{96,138,102},{216,232,238},{236,243,238}},
  {{44,59,62},{54,66,74},{86,102,110},{68,80,86},{33,48,55},{68,89,94},{225,238,238},{154,178,181},{96,181,235},{77,97,102},{63,84,90},{48,69,77},{67,108,94},{47,85,79},{24,39,51},{49,68,77}}
 };const unsigned char*c=colors[gm_map_style==3?1:gm_map_style][token];return rgb(c[0],c[1],c[2]);
}
static U32 gm_theme_mix(U32 a,U32 b,int weight){U32 c=0;int i;for(i=0;i<24;i+=8)c|=((((a>>i)&255)*(100-weight)+((b>>i)&255)*weight)/100)<<i;return c;}
static U32 gm_theme_fog(U32 color,int depth){int t;if(!gm_map_style)return color;t=depth>1600?(depth-1600)*75/8400:0;if(t>75)t=75;return gm_theme_mix(color,gm_theme(GM_T_SKY_LOW),t);}
static int gm_theme_camera_distance(int percent){return (gm_map_style?640:520)*percent/100;}
static int gm_theme_camera_height(int percent){return (gm_map_style?198:150)*percent/100;}
static int gm_theme_car_scale(void){return gm_map_style?138:175;}
#ifndef GM_MAP_HOST
static void gm_map_text(H dc,const W*t,int x,int y,int w,int h,int size,U32 color,int bold){
 static H faces[2][32];static int heights[32],used;int i;H f=0,old;RECT r={x,y,x+w,y+h};
 if(!gm_map_style){label(dc,t,x,y,w,h,size,color,bold);return;}
 for(i=0;i<used;i++)if(heights[i]==size){f=faces[bold!=0][i];break;}
 if(i==used&&used<32){heights[used++]=size;}
 if(i<32&&!f){FONT lf={0};int j;const W*name=bold?L("HDB"):L("HDR");lf.height=-size;lf.weight=400;lf.quality=4;for(j=0;name[j];j++)lf.face[j]=name[j];f=faces[bold!=0][i]=CreateFontIndirectW(&lf);}
 if(!f)return;old=SelectObject(dc,f);SetBkMode(dc,1);SetTextColor(dc,color);DrawTextW(dc,t,-1,&r,0x8025);SelectObject(dc,old);
}
#else
static void gm_map_text(H dc,const W*t,int x,int y,int w,int h,int size,U32 color,int bold){int prior=host_font_variant;host_font_variant=gm_map_style?1:0;label(dc,t,x,y,w,h,size,color,bold);host_font_variant=prior;}
#endif
