#ifndef GM_TOUCH_LAYOUT_H
#define GM_TOUCH_LAYOUT_H
/* Physical 800x480 panel coordinates. Rectangles have exclusive right/bottom. */
enum { GM_NAV_LEFT=20, GM_NAV_TOP=424, GM_NAV_WIDTH=120,
       GM_NAV_HEIGHT=48, GM_NAV_STEP=128, GM_NAV_COUNT=6 };
static int gm_nav_hit(int x,int y){
 int offset=x-GM_NAV_LEFT;
 if(offset<0||y<GM_NAV_TOP||y>=GM_NAV_TOP+GM_NAV_HEIGHT)return -1;
 if(offset/GM_NAV_STEP>=GM_NAV_COUNT||offset%GM_NAV_STEP>=GM_NAV_WIDTH)return -1;
 return offset/GM_NAV_STEP;
}
/* Match the 160px home controls: an icon should fill a button, not float in a bar. */
enum { GM_HUB_LEFT=125, GM_HUB_STEP=380, GM_HUB_WIDTH=160, GM_HUB_HEIGHT=70 };
/* Sources hub: 3x3 grid (9 tiles: FM/HD, USB, CD, AUX, Bluetooth, Karaoke, Net radio, ChatGPT, Decades). */
enum { GM_SRC_LEFT=50, GM_SRC_STEP_X=244, GM_SRC_WIDTH=212,
       GM_SRC_TOP=78, GM_SRC_STEP_Y=106, GM_SRC_HEIGHT=86,
       GM_SRC_COLS=3, GM_SRC_ROWS=3, GM_SRC_COUNT=9 };
static int gm_source_hit(int x,int y){
 int row,col,ox,oy;
 if(x<GM_SRC_LEFT||y<GM_SRC_TOP)return -1;
 ox=x-GM_SRC_LEFT;oy=y-GM_SRC_TOP;
 col=ox/GM_SRC_STEP_X;row=oy/GM_SRC_STEP_Y;
 if(col>=GM_SRC_COLS||row>=GM_SRC_ROWS)return -1;
 if(ox%GM_SRC_STEP_X>=GM_SRC_WIDTH||oy%GM_SRC_STEP_Y>=GM_SRC_HEIGHT)return -1;
 return row*GM_SRC_COLS+col;
}
#endif
