#ifndef GM_KEYBOARD_POLICY_H
#define GM_KEYBOARD_POLICY_H
/* Focus follows the enabled buttons actually painted, never hidden hitboxes.
 * No heap or OS keyboard hook. Mouse/touch remains on the existing pen path. */
typedef struct{int x,y,w,h;} GM_KEY_RECT;
typedef struct{int collecting,count,mode,visible,shift;GM_KEY_RECT chosen,targets[128];} GM_KEY_FOCUS;
static GM_KEY_FOCUS gm_key_focus;
static int gm_key_same(GM_KEY_RECT a,GM_KEY_RECT b){return a.x==b.x&&a.y==b.y&&a.w==b.w&&a.h==b.h;}
static void gm_key_cancel(void){gm_key_focus.visible=gm_key_focus.shift=0;}
static void gm_key_begin(int mode){if(mode!=gm_key_focus.mode)gm_key_cancel();gm_key_focus.mode=mode;gm_key_focus.count=0;gm_key_focus.collecting=1;}
static void gm_key_target(int x,int y,int w,int h,int enabled){GM_KEY_RECT r={x,y,w,h};int i;if(!gm_key_focus.collecting||!enabled||x<0||y<0||w<12||h<12||x+w>800||y+h>480)return;for(i=0;i<gm_key_focus.count;i++)if(gm_key_same(r,gm_key_focus.targets[i]))return;if(gm_key_focus.count<128)gm_key_focus.targets[gm_key_focus.count++]=r;}
static int gm_key_index(void){int i;for(i=0;i<gm_key_focus.count;i++)if(gm_key_same(gm_key_focus.chosen,gm_key_focus.targets[i]))return i;return -1;}
static void gm_key_end(void){gm_key_focus.collecting=0;if(gm_key_index()<0)gm_key_focus.visible=0;}
/* Returns 1 for focus movement, 2 for activation, 0 for legacy/unhandled keys. */
static int gm_key_press(int key,int mode,int repeat,int*x,int*y){int i,best=-1,index=gm_key_focus.visible?gm_key_index():-1,dx,dy,primary,cross,score,bestscore=0;GM_KEY_RECT a,b;
 if(mode!=gm_key_focus.mode){int stale=gm_key_focus.visible;gm_key_cancel();return key==9||stale?1:0;}
 if(key==16){gm_key_focus.shift=1;return 0;}
 if(key!=9&&!gm_key_focus.visible)return 0;
 if(!gm_key_focus.count)return key==9?1:0;
 if(key==13||key==32){if(index<0||repeat)return 1;a=gm_key_focus.chosen;*x=a.x+a.w/2;*y=a.y+a.h/2;return 2;}
 if(key==9)best=index<0?(gm_key_focus.shift?gm_key_focus.count-1:0):(index+(gm_key_focus.shift?gm_key_focus.count-1:1))%gm_key_focus.count;
 else if(key>=37&&key<=40){
  if(index<0)best=0;else{a=gm_key_focus.chosen;for(i=0;i<gm_key_focus.count;i++){b=gm_key_focus.targets[i];dx=2*b.x+b.w-2*a.x-a.w;dy=2*b.y+b.h-2*a.y-a.h;primary=key==37?-dx:key==39?dx:key==38?-dy:dy;cross=(key==37||key==39)?dy:dx;if(primary<=0)continue;if(cross<0)cross=-cross;score=primary+3*cross;if(best<0||score<bestscore){best=i;bestscore=score;}}}
 }else return 0;
 if(best>=0)gm_key_focus.chosen=gm_key_focus.targets[best];gm_key_focus.visible=1;return 1;
}
#endif
