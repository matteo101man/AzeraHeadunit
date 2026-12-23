/* A continuous shaft and a separate, closed arrowhead avoid the old bent
 * polygon's diagonal seam. Mirror the geometry for left/right instructions.
 * Roundabout icons render a CCW traffic ring with highlighted travel arc and
 * directional exit arrow (exit_dir: 0=right, 1=straight, 2=left, 3=U-turn). */
static void gm_route_arrow_ex(H dc,int x,int y,int kind,int exit_dir){
 POINT shaft[12],head[3];int n=0,i,side=1;H outline,fill,brush,op,ob;
 static const short straight[][2]={{26,46},{26,21}};
 static const short turn[][2]={{20,46},{20,27},{22,22},{27,20},{33,20}};
 static const short slight[][2]={{23,46},{23,34},{27,27},{32,22}};
 static const short sharp[][2]={{18,46},{18,20},{21,13},{28,13},{33,19},{34,24}};
 static const short uturn[][2]={{38,46},{38,20},{35,12},{28,8},{21,12},{17,20},{17,25}};
 const short(*path)[2]=straight;
 if(kind==GM_TURN_ARRIVE){POINT flag[3]={{x+16,y+9},{x+41,y+17},{x+16,y+25}};
  shape(dc,1,x+13,y+8,4,39,3,GM_MAP_RGB(72,117,171),GM_MAP_RGB(72,117,171),1);
  brush=CreateSolidBrush(GM_MAP_RGB(228,139,125));outline=CreatePen(0,gm_map_style?1:2,gm_map_style?gm_theme(GM_T_ROUTE):GM_MAP_RGB(72,117,171));
  if(brush&&outline){ob=SelectObject(dc,brush);op=SelectObject(dc,outline);Polygon(dc,flag,3);SelectObject(dc,op);SelectObject(dc,ob);}if(brush)DeleteObject(brush);if(outline)DeleteObject(outline);return;
 }
 if(kind==GM_TURN_ROUNDABOUT){
  /* 12-point CCW ring starting at 6 o'clock (idx 0 = bottom, 3 = right, 6 = top, 9 = left) */
  static const short ring[13][2]={{26,35},{32,33},{36,29},{37,24},{36,19},{32,15},{26,13},{20,15},{16,19},{15,24},{16,29},{20,33},{26,35}};
  POINT rp[13];H muted,edge;int arc_end=exit_dir==0?3:exit_dir==1?6:exit_dir==2?9:11;
  for(i=0;i<13;i++){rp[i].x=x+ring[i][0];rp[i].y=y+ring[i][1];}
  muted=CreatePen(0,4,gm_theme(GM_T_BORDER));
  outline=CreatePen(0,gm_map_style?6:7,gm_map_style?gm_theme(GM_T_ROUTE):GM_MAP_RGB(72,117,171));
  fill=CreatePen(0,gm_map_style?4:4,gm_map_style?gm_theme(GM_T_ROUTE):GM_MAP_RGB(151,204,226));
  brush=CreateSolidBrush(gm_map_style?gm_theme(GM_T_ROUTE):GM_MAP_RGB(151,204,226));
  edge=CreatePen(0,1,gm_map_style?gm_theme(GM_T_ROUTE):GM_MAP_RGB(72,117,171));
  if(muted&&outline&&fill&&brush){
   /* Full background circle */
   op=SelectObject(dc,muted);Polyline(dc,rp,13);
   /* Entry stem + CCW active arc */
   shaft[0].x=x+26;shaft[0].y=y+47;n=1;
   for(i=0;i<=arc_end&&n<12;i++){shaft[n].x=rp[i].x;shaft[n].y=rp[i].y;n++;}
   /* Exit stem + arrowhead oriented for 0=right, 1=straight, 2=left, 3=U-turn */
   if(exit_dir==0){shaft[n].x=x+43;shaft[n].y=y+24;n++;head[0].x=x+50;head[0].y=y+24;head[1].x=x+40;head[1].y=y+16;head[2].x=x+40;head[2].y=y+32;}
   else if(exit_dir==1){shaft[n].x=x+26;shaft[n].y=y+9;n++;head[0].x=x+26;head[0].y=y+2;head[1].x=x+18;head[1].y=y+12;head[2].x=x+34;head[2].y=y+12;}
   else if(exit_dir==2){shaft[n].x=x+9;shaft[n].y=y+24;n++;head[0].x=x+2;head[0].y=y+24;head[1].x=x+12;head[1].y=y+16;head[2].x=x+12;head[2].y=y+32;}
   else{shaft[n-1].x=x+19;shaft[n-1].y=y+36;shaft[n].x=x+19;shaft[n].y=y+42;n++;head[0].x=x+19;head[0].y=y+48;head[1].x=x+11;head[1].y=y+39;head[2].x=x+27;head[2].y=y+39;}
   SelectObject(dc,outline);Polyline(dc,shaft,n);
   SelectObject(dc,fill);Polyline(dc,shaft,n);
   ob=SelectObject(dc,brush);if(edge)SelectObject(dc,edge);Polygon(dc,head,3);
   SelectObject(dc,ob);SelectObject(dc,op);
  }
  if(muted)DeleteObject(muted);if(outline)DeleteObject(outline);if(fill)DeleteObject(fill);if(brush)DeleteObject(brush);if(edge)DeleteObject(edge);
  return;
 }
 if(kind==GM_TURN_LEFT||kind==GM_TURN_SLIGHT_LEFT||kind==GM_TURN_SHARP_LEFT)side=-1;
 if(kind==GM_TURN_UTURN){path=uturn;n=7;head[0].x=17;head[0].y=42;head[1].x=5;head[1].y=25;head[2].x=29;head[2].y=25;}
 else if(kind==GM_TURN_SLIGHT_LEFT||kind==GM_TURN_SLIGHT_RIGHT){path=slight;n=4;head[0].x=45;head[0].y=7;head[1].x=25;head[1].y=14;head[2].x=38;head[2].y=28;}
 else if(kind==GM_TURN_SHARP_LEFT||kind==GM_TURN_SHARP_RIGHT){path=sharp;n=6;head[0].x=44;head[0].y=39;head[1].x=23;head[1].y=31;head[2].x=41;head[2].y=17;}
 else if(kind==GM_TURN_LEFT||kind==GM_TURN_RIGHT){path=turn;n=5;head[0].x=48;head[0].y=20;head[1].x=32;head[1].y=8;head[2].x=32;head[2].y=32;}
 else{n=2;head[0].x=26;head[0].y=4;head[1].x=13;head[1].y=22;head[2].x=39;head[2].y=22;}
 for(i=0;i<n;i++){shaft[i].x=x+(side<0?52-path[i][0]:path[i][0]);shaft[i].y=y+path[i][1];}
 for(i=0;i<3;i++){head[i].x=x+(side<0?52-head[i].x:head[i].x);head[i].y+=y;}
 outline=CreatePen(0,gm_map_style?8:10,gm_map_style?gm_theme(GM_T_ROUTE):GM_MAP_RGB(72,117,171));fill=CreatePen(0,gm_map_style?5:6,gm_map_style?gm_theme(GM_T_ROUTE):GM_MAP_RGB(151,204,226));brush=CreateSolidBrush(gm_map_style?gm_theme(GM_T_ROUTE):GM_MAP_RGB(151,204,226));
 if(outline&&fill&&brush){H edge=CreatePen(0,gm_map_style?1:2,gm_map_style?gm_theme(GM_T_ROUTE):GM_MAP_RGB(72,117,171));op=SelectObject(dc,outline);Polyline(dc,shaft,n);SelectObject(dc,fill);Polyline(dc,shaft,n);
  ob=SelectObject(dc,brush);if(edge)SelectObject(dc,edge);Polygon(dc,head,3);SelectObject(dc,ob);SelectObject(dc,op);if(edge)DeleteObject(edge);}
 if(outline)DeleteObject(outline);if(fill)DeleteObject(fill);if(brush)DeleteObject(brush);
}
static void gm_route_arrow(H dc,int x,int y,int kind){gm_route_arrow_ex(dc,x,y,kind,1);}
