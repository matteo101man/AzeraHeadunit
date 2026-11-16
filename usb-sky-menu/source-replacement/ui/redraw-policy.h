#ifndef GM_REDRAW_POLICY_H
#define GM_REDRAW_POLICY_H
/* Animation runs at a 20 ms (50 fps) cadence; motion is time-interpolated. Static controls need a periodic refresh,
 * while taps and queued status events can always request immediate feedback.
 * The policy never gates worker polling or changes hardware ownership. */
typedef struct {unsigned int at;int mode,visible,valid;} GM_REDRAW_POLICY;
enum {GM_REDRAW_ANIMATED_MS=20,GM_REDRAW_STATIC_MS=200};
static int gm_redraw_due(GM_REDRAW_POLICY*p,unsigned int now,int mode,int visible,int animated,int force){
 unsigned int interval=animated?GM_REDRAW_ANIMATED_MS:GM_REDRAW_STATIC_MS;
 if(!visible){p->visible=0;return 0;}
 if(force||!p->valid||!p->visible||p->mode!=mode||(unsigned int)(now-p->at)>=interval){
  p->at=now;p->mode=mode;p->visible=p->valid=1;return 1;
 }
 return 0;
}
static void gm_redraw_mark(GM_REDRAW_POLICY*p,unsigned int now,int mode){p->at=now;p->mode=mode;p->visible=p->valid=1;}
#endif
