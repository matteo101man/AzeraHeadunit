/* K.K. as a music visualizer (fed by kk-listen.c -> music_analyze()):
 *  - mouth: opening follows the vocal bands (500-4000 Hz); shape is a cheap
 *    "viseme" from where the energy sits: low-heavy = O, mid = A, bright = E,
 *    quiet but not silent = U. Drawn by kk_mesh() on the live pose.
 *  - notes: every detected strum (music-spectrum.c onset) spawns music notes from
 *    the guitar; they arc up, bounce once on the floor, then pop into debris.
 * All integer; at most KK_FX_MAX particles; clipped to the K.K. stage. */
#define KK_FX_MAX 28
#define KK_FX_L 200
#define KK_FX_T 218
#define KK_FX_R 600
#define KK_FX_B 424
enum{KK_V_CLOSED,KK_V_A,KK_V_O,KK_V_E,KK_V_U};
static int kk_mouth_open,kk_viseme;          /* 0..256, KK_V_* */
typedef struct{int x,y,vx,vy,kind,color,bounced;U32 born,life;} KK_PART;   /* x,y,vx,vy in 1/16 px */
static KK_PART kk_part[KK_FX_MAX];static int kk_parts;static U32 kk_fx_seen_strum,kk_fx_clock,kk_fx_seed=12345;
static const U32 kk_note_colors[5]={0x0040a0f0u,0x00f07850u,0x0060c060u,0x00e0a030u,0x00b070d0u};   /* BGR */
static int kk_rand(int n){kk_fx_seed=kk_fx_seed*1103515245u+12345u;return (int)((kk_fx_seed>>16)%(U32)n);}
static void kk_spawn(int kind,int x,int y,int vx,int vy,U32 life,U32 now){KK_PART*p;
 if(kk_parts>=KK_FX_MAX)return;p=&kk_part[kk_parts++];
 p->x=x*16;p->y=y*16;p->vx=vx;p->vy=vy;p->kind=kind;p->color=(int)kk_note_colors[kk_rand(5)];p->bounced=0;p->born=now;p->life=life;}
/* A strum: 1-3 notes leave the sound hole (stage coordinates on screen). */
static void kk_fx_beat(int strength,U32 now){int n=1+(strength>60)+(strength>140),i;
 /* Launch from the guitar body and arc out to either side (apex ~60-110 px up). */
 for(i=0;i<n;i++)kk_spawn(kk_rand(2),GM_KK_X+112+kk_rand(16),218+160,(kk_rand(2)?1:-1)*(32+kk_rand(40)),-(85+kk_rand(30)+strength/8),1400+kk_rand(500),now);}
static void kk_fx_pop(KK_PART*p,U32 now){int i;for(i=0;i<5;i++)kk_spawn(2,p->x/16,p->y/16,kk_rand(64)-32,-(10+kk_rand(40)),260+kk_rand(200),now);}
static int kk_fx_active(void){return kk_parts>0;}
static int kk_fx_was_active;   /* one more stage restore after the last particle goes */

/* Mouth + particle physics; call every frame from the UI timer. */
static void kk_fx_update(U32 now){int i,dt,voice,low,high,target,open;
 dt=(int)(now-kk_fx_clock);kk_fx_clock=now;if(dt>60)dt=60;if(dt<0)dt=0;
 if(music_available){
  voice=music_band[2]+music_band[3];low=music_band[1];high=music_band[4]+music_band[5]/2;
  target=voice<18?0:(voice-18)*2;if(target>256)target=256;
  open=kk_mouth_open+(target-kk_mouth_open)*(target>kk_mouth_open?3:1)/4;   /* fast open, softer close */
  kk_mouth_open=open<8?0:open;
  if(!kk_mouth_open)kk_viseme=KK_V_CLOSED;
  else if(voice<40)kk_viseme=KK_V_U;
  else if(high*3>voice*2)kk_viseme=KK_V_E;
  else if(low>music_band[3]+music_band[3]/2)kk_viseme=KK_V_O;
  else kk_viseme=KK_V_A;
  if(music_strum_seen&&music_last_strum!=kk_fx_seen_strum){kk_fx_seen_strum=music_last_strum;kk_fx_beat(music_treble_flux,now);}
 }else{kk_mouth_open=kk_mouth_open*3/4;if(kk_mouth_open<8){kk_mouth_open=0;kk_viseme=KK_V_CLOSED;}}
 for(i=0;i<kk_parts;){KK_PART*p=&kk_part[i];U32 age=now-p->born;
  p->vy+=(p->kind==2?5:4)*dt/16;p->x+=p->vx*dt/16;p->y+=p->vy*dt/16;
  if(p->kind!=2&&!p->bounced&&p->y>(KK_FX_B-18)*16&&p->vy>0){p->vy=-p->vy*55/100;p->bounced=1;}  /* one bounce on the floor */
  if(age>=p->life||p->x<KK_FX_L*16||p->x>KK_FX_R*16||p->y>KK_FX_B*16){
   if(p->kind!=2&&age>=p->life)kk_fx_pop(p,now);
   kk_part[i]=kk_part[--kk_parts];continue;}
  i++;}}

static void kk_fx_note(H dc,int x,int y,int kind,U32 color,int scale){   /* eighth note / beamed pair */
 scale*=2;   /* ~18 px note heads at full size */
 shape(dc,2,x,y,9*scale/8,7*scale/8,0,color,rgb(29,61,99),1);
 shape(dc,0,x+8*scale/8,y-14*scale/8,2,16*scale/8,0,rgb(29,61,99),0,0);
 if(kind==0)shape(dc,0,x+8*scale/8,y-14*scale/8,6*scale/8,3,0,rgb(29,61,99),0,0);
 else{shape(dc,2,x+12*scale/8,y-3,9*scale/8,7*scale/8,0,color,rgb(29,61,99),1);shape(dc,0,x+20*scale/8,y-17*scale/8,2,16*scale/8,0,rgb(29,61,99),0,0);
  shape(dc,0,x+8*scale/8,y-15*scale/8,14*scale/8,3,0,rgb(29,61,99),0,0);}}
/* One TransparentImage per note from pre-rendered sprites (scene.c), instead of 3-6 GDI shapes. */
static int kk_note_blit(H dc,int x,int y,int kind,U32 color,int scale);
/* Draw every particle (notes grow in, shrink as they age; debris = sparkles). */
static void kk_fx_draw(H dc,U32 now){int i;
 for(i=0;i<kk_parts;i++){KK_PART*p=&kk_part[i];U32 age=now-p->born;int x=p->x/16,y=p->y/16,scale;
  if(x<KK_FX_L+4||x>KK_FX_R-48||y<KK_FX_T+36||y>KK_FX_B-18)continue;   /* whole note stays inside the restored stage */
  if(p->kind==2){sparkle(dc,x,y,age<p->life/2?5:3,(U32)p->color);continue;}
  scale=age<120?4+(int)age/30:age>p->life-200?4+(int)(p->life-age)/50:8;if(scale>8)scale=8;if(scale<3)scale=3;
  if(!kk_note_blit(dc,x,y,p->kind,(U32)p->color,scale))kk_fx_note(dc,x,y,p->kind,(U32)p->color,scale);}}
