#ifndef GM_TOUCH_LAYOUT_H
#define GM_TOUCH_LAYOUT_H
/* Physical 800x480 panel coordinates. Rectangles have exclusive right/bottom. */
enum { GM_NAV_LEFT=24, GM_NAV_TOP=424, GM_NAV_WIDTH=144,
       GM_NAV_HEIGHT=48, GM_NAV_STEP=152, GM_NAV_COUNT=5 };
static int gm_nav_hit(int x,int y){
 int offset=x-GM_NAV_LEFT;
 if(offset<0||y<GM_NAV_TOP||y>=GM_NAV_TOP+GM_NAV_HEIGHT)return -1;
 if(offset/GM_NAV_STEP>=GM_NAV_COUNT||offset%GM_NAV_STEP>=GM_NAV_WIDTH)return -1;
 return offset/GM_NAV_STEP;
}
/* Match the 160px home controls: an icon should fill a button, not float in a bar. */
enum { GM_HUB_LEFT=125, GM_HUB_STEP=380, GM_HUB_WIDTH=160, GM_HUB_HEIGHT=70 };
static int gm_source_hit(int x,int y){
 int row,col;
 if(y<74||y>=402)return -1;
 if(x>=GM_HUB_LEFT&&x<GM_HUB_LEFT+GM_HUB_WIDTH)col=0;
 else if(x>=GM_HUB_LEFT+GM_HUB_STEP&&x<GM_HUB_LEFT+GM_HUB_STEP+GM_HUB_WIDTH)col=1;
 else return -1;
 row=(y-74)/82;
 if((y-74)%82>=70)return -1;
 return row*2+col;
}
#endif
