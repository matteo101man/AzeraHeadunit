#ifndef GM_PEN_POLICY_H
#define GM_PEN_POLICY_H
/* Single contact; 12 px jitter allowance. Drags cancel until the next contact.
 * Activate the press point so release wobble cannot select an adjacent control.
 * Orphan releases, page changes and contacts older than 3s never activate. */
typedef struct {int active,x,y,mode;unsigned at;} GM_PEN_POLICY;
static int gm_pen_inside(int x,int y){return x>=0&&x<800&&y>=0&&y<480;}
static void gm_pen_cancel(GM_PEN_POLICY*p){p->active=0;}
static int gm_pen_begin(GM_PEN_POLICY*p,int x,int y,unsigned now,int mode){
 if(p->active){p->active=0;return 0;}
 if(!gm_pen_inside(x,y))return 0;
 p->active=1;p->x=x;p->y=y;p->at=now;p->mode=mode;return 1;
}
static int gm_pen_current(GM_PEN_POLICY*p,unsigned now,int mode){
 if(p->active&&((unsigned)(now-p->at)>3000||p->mode!=mode))p->active=0;
 return p->active;
}
static int gm_pen_move(GM_PEN_POLICY*p,int x,int y,unsigned now,int mode){
 int dx=x-p->x,dy=y-p->y;
 if(!gm_pen_current(p,now,mode))return 0;
 if(!gm_pen_inside(x,y)||dx < -12||dx>12||dy < -12||dy>12)p->active=0;
 return p->active;
}
static int gm_pen_end(GM_PEN_POLICY*p,int x,int y,unsigned now,int mode){
 int accept=gm_pen_move(p,x,y,now,mode);p->active=0;return accept;
}
#endif
