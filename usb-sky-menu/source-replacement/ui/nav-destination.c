/* Camera-facing UI pin anchored to the requested geographic destination at
 * eight metres above ground. No edge clamping: behind/offscreen points hide.
 * The connector is projected from the same world point down to the ground. */
static int gm_route_pin_visible,gm_route_pin_label_visible;static RECT gm_route_pin_bounds,gm_route_pin_label_bounds;
static int gm_route_pin_x,gm_route_pin_tip_y,gm_route_pin_ground_y;
static void gm_route_destination3d(H dc,const GM_MAP_CAM*k){
 long long r,z;int cx,gy,tip,w,h,i,lx,ly,lw,len;POINT p[10],line[2],ring[9];H br,pn,ob,op;
 static const short outline[9][2]={{0,0},{-38,-48},{-50,-78},{-44,-111},{-22,-134},{22,-134},{44,-111},{50,-78},{38,-48}};
 gm_route_pin_visible=gm_route_pin_label_visible=0;if(!gm_route_active)return;
 gm_map_to_cam(k,gm_route_dest_lat,gm_route_dest_lon,&r,&z);if(z<GM_MAP_NEAR||z>40000)return;
 cx=gm_map_proj_x(k,r,z);gy=gm_map_proj_y(k,z);tip=gy-(int)((long long)GM_MAP_F*80/z);
 w=(int)((long long)GM_MAP_F*38/z);if(w<22)w=22;if(w>42)w=42;h=w*134/100;
 if(cx+w/2<8||cx-w/2>708||tip<74||tip-h>GM_MAP_H-18)return;
 gm_route_pin_x=cx;gm_route_pin_tip_y=tip;gm_route_pin_ground_y=gy;gm_route_pin_visible=1;
 gm_route_pin_bounds.left=cx-w/2-3;gm_route_pin_bounds.right=cx+w/2+3;gm_route_pin_bounds.top=tip-h-3;gm_route_pin_bounds.bottom=tip+3;
 pn=CreatePen(0,1,gm_theme(GM_T_MUTED));if(pn){op=SelectObject(dc,pn);
  for(i=tip+5;i<gy&&i<GM_MAP_H-64;i+=7){line[0].x=line[1].x=cx;line[0].y=i;line[1].y=i+3;Polyline(dc,line,2);}SelectObject(dc,op);DeleteObject(pn);}
 for(i=0;i<9;i++){p[i].x=cx+outline[i][0]*w/100;p[i].y=tip+outline[i][1]*w/100;}
 br=CreateSolidBrush(gm_map_style?gm_theme(GM_T_ROUTE):GM_MAP_RGB(255,249,224));pn=CreatePen(0,gm_map_style?1:2,gm_map_style?gm_theme(GM_T_PANEL):gm_theme(GM_T_MUTED));
 if(br&&pn){ob=SelectObject(dc,br);op=SelectObject(dc,pn);Polygon(dc,p,9);SelectObject(dc,op);SelectObject(dc,ob);}if(br)DeleteObject(br);if(pn)DeleteObject(pn);
 for(i=0;i<9;i++){int a=i*45;ring[i].x=cx+gm_map_cosd(a)*w/(16384*4);ring[i].y=tip-w*86/100+gm_map_sin(a)*w/(16384*4);}
 br=CreateSolidBrush(gm_map_style?gm_theme(GM_T_PANEL):GM_MAP_RGB(151,204,226));pn=CreatePen(0,1,gm_theme(GM_T_MUTED));
 if(br&&pn){ob=SelectObject(dc,br);op=SelectObject(dc,pn);Polygon(dc,ring,8);SelectObject(dc,op);SelectObject(dc,ob);}if(br)DeleteObject(br);if(pn)DeleteObject(pn);
 for(len=0;len<127&&gm_route_dest_name[len];len++){}lw=len*7+24;if(lw<120)lw=120;if(lw>300)lw=300;
 lx=cx+w/2+7;if(lx+lw>704)lx=cx-w/2-lw-7;ly=tip-w*86/100-11;
 if(lx>=12&&ly>=74&&ly+22<GM_MAP_H-18){
  shape(dc,1,lx,ly,lw,22,10,gm_theme(GM_T_PANEL),gm_theme(GM_T_BORDER),1);
  label(dc,gm_route_dest_name,lx,ly,lw,22,13,gm_theme(GM_T_INK),1);
  gm_route_pin_label_visible=1;gm_route_pin_label_bounds.left=lx;gm_route_pin_label_bounds.right=lx+lw;gm_route_pin_label_bounds.top=ly;gm_route_pin_label_bounds.bottom=ly+22;
 }
}
