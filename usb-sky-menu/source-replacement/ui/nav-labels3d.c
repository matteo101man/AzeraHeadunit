/* Street names anchored to the projected road, with a readable rotated baseline.
 * Bounds reserve the control rail, guidance banner, car and street card.
 * One candidate per name, longest visible segment; bounded scratch storage. */
static int gm_map_labels3_count;
static void gm_map_labels3d(H dc,const GM_MAP_CAM*k,int cty,int ctx){
 typedef struct{U32 id;int x,y,w,score,cls,angle;}CAND;
 CAND a[96];int count=0,ty,tx,i,j,placed=0;RECT taken[24];
 gm_map_labels3_count=0;if(!gm_map_names_load())return;
 /* 3x3 tile window + 4-plane frustum cull: skip unseen tiles behind/beside camera! */
 for(ty=cty-1;ty<=cty+1;ty++)for(tx=ctx-1;tx<=ctx+1;tx++){
  GM_MAP_SLOT*s;U32 p=2,end,nl,line,size=gm_map_lv[2].size;long long ox,oy;
  if(!gm_map_tile_in_frustum(k,ty,tx,size,16000))continue;
  s=gm_map_tile(2,ty,tx);
  if(!s)continue;end=s->len;nl=s->raw[0]|s->raw[1]<<8;
  ox=(long long)gm_map_minlon+(long long)tx*size;oy=(long long)gm_map_minlat+(long long)ty*size;
  for(line=0;line<nl&&p+4<=end;line++){
   const unsigned char*b=s->raw;int cls=b[p],x=0,y=0,px=0,py=0,prev=0;U32 id=b[p+1]|(U32)b[p+2]<<8|(U32)b[p+3]<<16,n,q;p+=4;n=gm_map_varint(b,&p,end);
   if(cls>8||id>=gm_map_names_count){for(q=0;q<n*2&&p<end;q++)gm_map_varint(b,&p,end);continue;}
   for(q=0;q<n&&p<end;q++){
    long long r,z;int sx,sy;x+=gm_map_unzz(gm_map_varint(b,&p,end));y+=gm_map_unzz(gm_map_varint(b,&p,end));
    gm_map_to_cam(k,(int)(oy+(((long long)y*size)>>12)),(int)(ox+(((long long)x*size)>>12)),&r,&z);
    if(z<GM_MAP_NEAR||z>16000||r*3<-(z*2+480)||r*3>(z*2+480)){prev=0;continue;}
    sx=gm_map_proj_x(k,r,z);sy=gm_map_proj_y(k,z);
    if(prev){int anchor,cx=(sx+px)/2,cy=(sy+py)/2,dx=sx-px,dy=sy-py,score,len=0,w,at=-1;const char*name=gm_map_names+gm_map_name_at[id];
     {W abbreviated[48];len=gm_map_short_name(abbreviated,name);}w=len*7+12;score=dx*dx+dy*dy;
     for(anchor=1;anchor<=3;anchor++){
     cx=px+(sx-px)*anchor/4;cy=py+(sy-py)*anchor/4;
     if(cx+w/2>gm_map_car_bounds.left-12&&cx-w/2<gm_map_car_bounds.right+12&&cy+12>gm_map_car_bounds.top-12&&cy-12<gm_map_car_bounds.bottom+12)continue;
     if(len&&score>1800&&cx-w/2>24&&cx+w/2<700&&cy>92&&cy<GM_MAP_H-20&&!(cx-w/2<252&&cy>GM_MAP_H-78)){
      for(j=0;j<count;j++)if(a[j].id==id){at=j;break;}
      if(at<0&&count<96){at=count++;a[at].score=-1;}
      if(at>=0&&score>a[at].score){a[at].id=id;a[at].x=cx;a[at].y=cy;a[at].w=w;a[at].score=score;a[at].cls=cls;a[at].angle=90-gm_map_atan_deg(-dy,dx);if(a[at].angle>90)a[at].angle-=180;if(a[at].angle<-90)a[at].angle+=180;}
      break;
     }
    }}px=sx;py=sy;prev=1;
   }
  }
 }
 /* Important roads first, then nearer labels, stable across frames. */
 for(i=1;i<count;i++){CAND v=a[i];j=i-1;while(j>=0&&(a[j].cls>v.cls||(a[j].cls==v.cls&&a[j].y<v.y))){a[j+1]=a[j];j--;}a[j+1]=v;}
#ifdef GM_MAP_HOST
 #define GM_LAB3_MAX 24
#else
 #define GM_LAB3_MAX 8
#endif
 for(i=0;i<count&&placed<GM_LAB3_MAX;i++){CAND*v=&a[i];RECT box;W text[48];const char*name;int len=0,hit=0;
  {int angle=v->angle,sa=gm_map_sin(angle),ca=gm_map_cosd(angle),bw,bh;if(sa<0)sa=-sa;if(ca<0)ca=-ca;bw=(v->w*ca+24*sa)/16384;bh=(v->w*sa+24*ca)/16384;box.left=v->x-bw/2;box.right=v->x+bw/2;box.top=v->y-bh/2;box.bottom=v->y+bh/2;}
  if(box.top<70||box.bottom>GM_MAP_H-18||box.left<12||box.right>704)continue;
  if(box.left<252&&box.bottom>GM_MAP_H-78)continue;
  if(box.right>gm_map_car_bounds.left-10&&box.left<gm_map_car_bounds.right+10&&box.bottom>gm_map_car_bounds.top-10&&box.top<gm_map_car_bounds.bottom+10)continue;
  if(!gm_route_label_clear(k,&box))continue;
  for(j=0;j<placed;j++)if(box.left<taken[j].right+12&&box.right>taken[j].left-12&&box.top<taken[j].bottom+8&&box.bottom>taken[j].top-8)hit=1;
  if(hit)continue;taken[placed++]=box;name=gm_map_names+gm_map_name_at[v->id];len=gm_map_short_name(text,name);
  gm_map_road_text(dc,text,v->x,v->y,v->angle,13);
 }
 gm_map_labels3_count=placed;
}
