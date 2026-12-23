/* K.K. as a music visualizer & audio-reactive stage performer (fed by kk-listen.c -> music_analyze()):
 *  - mouth: opening follows the vocal bands (500-4000 Hz); shape is a cheap
 *    "viseme" from where the energy sits: low-heavy = O, mid = A, bright = E,
 *    quiet but not silent = U. Drawn by kk_mesh() / kk_mesh_perform() on the live pose.
 *  - notes: every detected strum (music-spectrum.c onset) and big performance vocal
 *    belt / jump spawns 3D music notes from K.K.'s guitar; they arc up, bounce once
 *    on the floor, then pop into sparkles.
 *  - Scripted Music (SM) performance choreography: K.K. dramatically stands up off his
 *    wooden stool, sings with emotion (leaning forward on ballads, tilting head & torso
 *    back on vocal belts), sways, struts across the stage, pumps his knees on bass kicks,
 *    hops on big chorus hits, lifts his guitar neck, and dances with secondary ear bounce!
 * All integer (zero float, zero 64-bit div); at most KK_FX_MAX particles; clipped to stage. */
#define KK_FX_MAX 28
#define KK_FX_L 204
#define KK_FX_T 218
#define KK_FX_R 642
#define KK_FX_B 424
enum{KK_V_CLOSED,KK_V_A,KK_V_O,KK_V_E,KK_V_U};
static int kk_mouth_open,kk_viseme;          /* 0..256, KK_V_* */
typedef struct{int x,y,vx,vy,kind,color,bounced;U32 born,life;} KK_PART;   /* x,y,vx,vy in 1/16 px */
static int kk_dance,kk_dance_dx,kk_dance_dy; /* stage dance state & X offset (-92..+92) */
/* Audio-reactive standing/singing/dancing choreography state (all integer). */
static int kk_stand_t;          /* 0 (seated on stool) .. 256 (fully standing & performing) */
static int kk_perf_energy;      /* 0..256 smoothed overall loudness */
static int kk_bass_pulse;       /* 0..256 fast-attack/smooth-decay kick/bass beat envelope */
static int kk_vocal_belt;       /* 0..256 sustained vocal belt emotion */
static int kk_groove_phase;     /* 0..1023 wrapping rhythmic groove oscillator */
static int kk_patrol_phase;     /* 0..1023 wrapping stage-walk patrol oscillator */
static int kk_jump_y;           /* 0..24 px parabolic hop height */
static int kk_jump_t;           /* 0..256 progress of active hop (0 = on floor) */
static int kk_jump_amp;         /* 12..24 px peak height of active hop */
static int kk_body_turn=34;     /* 3D body yaw (-70..+110, seated default = +34) */
static int kk_body_lean;        /* forward(+)/back(-) torso tilt (-24..+24) */
static int kk_torso_sway;       /* side-to-side shoulder/hip sway (-16..+16) */
static int kk_knee_bend;        /* rhythmic knee dip (0..14) */
static int kk_leg_stride;       /* alternating left/right leg stepping (-20..+20) */
static int kk_neck_lift;        /* guitar neck upward lift (0..26) */
static int kk_perf_head_pitch;  /* singing head pitch (-34..+28; negative = dramatic tilt-back) */
static int kk_perf_head_yaw;    /* expressive head yaw (-40..+40) */
static int kk_ear_flop;         /* secondary floppy-ear bounce (-14..+14) */
static int kk_prev_bass,kk_prev_lift,kk_walk_vel_sm;
static U32 kk_perf_clock,kk_jump_cd,kk_belt_note_at;

static KK_PART kk_part[KK_FX_MAX];static int kk_parts;static U32 kk_fx_seen_strum,kk_fx_clock,kk_fx_seed=12345;
/* App palette (BGR): sky blue, aqua, gold, mint, periwinkle; shaded in scene.c kk_note_3d. */
static const U32 kk_note_colors[5]={0x00dc9648u,0x00c8be2eu,0x0040c4fau,0x0096c85au,0x00dc826eu};
static int kk_clamp(int v,int lo,int hi){return v<lo?lo:v>hi?hi:v;}
static int kk_sin256(int a){int v;a&=1023;v=a<512?music_sin[a]:-music_sin[a-512];return (v>=0?v+64:v-64)/128;}
static int kk_cos256(int a){return kk_sin256(a+256);}
static int kk_rand(int n){kk_fx_seed=kk_fx_seed*1103515245u+12345u;return (int)((kk_fx_seed>>16)%(U32)n);}
static void kk_spawn(int kind,int x,int y,int vx,int vy,U32 life,U32 now){KK_PART*p;
 if(kk_parts>=KK_FX_MAX)return;p=&kk_part[kk_parts++];
 p->x=x*16;p->y=y*16;p->vx=vx;p->vy=vy;p->kind=kind;p->color=(int)kk_note_colors[kk_rand(5)];p->bounced=0;p->born=now;p->life=life;}
/* A strum: 1-3 notes leave the sound hole (tracks K.K.'s moving/jumping/tilted guitar!). */
static void kk_fx_beat(int strength,U32 now){int n=1+(strength>60)+(strength>140),i;
 int gx=GM_KK_X+kk_dance_dx+112+kk_torso_sway/2,gy=218+160-kk_stand_t*10/256-kk_jump_y-kk_neck_lift/2;
 if(kk_stand_t>128&&kk_perf_energy>140&&n<3)n++;
 for(i=0;i<n;i++)kk_spawn(kk_rand(2),gx+kk_rand(16),gy,(kk_rand(2)?1:-1)*(32+kk_rand(44)),-(86+kk_rand(32)+strength/8+kk_perf_energy/16),1400+kk_rand(500),now);}
static void kk_fx_pop(KK_PART*p,U32 now){int i;for(i=0;i<5;i++)kk_spawn(2,p->x/16,p->y/16,kk_rand(64)-32,-(10+kk_rand(40)),260+kk_rand(200),now);}
static int kk_fx_active(void){return kk_parts>0;}
static int gm_usb_mouth(U32 now,int*viseme);   /* ui/usb-music.c: mouth from the song's lyrics, -1 = none */
static int gm_usb_playing(void);
static int gm_usb_scripted_playing(void);      /* ui/usb-music.c: true only when Scripted Music (SM) is playing */

/* Audio-reactive standing/singing/dancing choreography for Scripted Music (SM).
 * Uses music_band[0..5], music_raw[0..5], music_treble_flux, kk_mouth_open & kk_viseme
 * to dynamically vary movement from gentle romantic ballad sway to energetic chorus
 * stage struts, bass-driven knee pumps, guitar-neck lifts, vocal-belt head/torso leans,
 * parabolic hops, and secondary floppy-ear bounce. */
static void kk_dance_update(U32 now){
 int want=gm_usb_scripted_playing(),dt,s,tx=0,old_dx=kk_dance_dx,vel;
 int gs,gc,g2s,cur_lift,lift_vel;
 if(!kk_perf_clock)kk_perf_clock=now;
 dt=(int)(now-kk_perf_clock);kk_perf_clock=now;
 if(dt<=0)return;
 if(dt>60)dt=60;
 /* 1. Smooth stand-up (when SM plays) and walk-back-then-sit-down (when SM stops/pauses). */
 if(want){
  kk_stand_t+=(12*dt+15)/30;
  if(kk_stand_t>256)kk_stand_t=256;
 }else{
  if(kk_dance_dx>=-6&&kk_dance_dx<=6&&kk_jump_t==0){
   kk_stand_t-=(12*dt+15)/30;
   if(kk_stand_t<0)kk_stand_t=0;
  }
 }
 s=kk_stand_t;
 /* 2. Live audio features: overall loudness, kick/bass pulse, vocal belt emotion. */
 if(want&&music_available){
  int raw_e=(music_band[0]*3+music_band[1]*3+music_band[2]*3+music_band[3]*2+music_band[4]+music_band[5])/10;
  int bass_flux=music_raw[0]>kk_prev_bass?(music_raw[0]-kk_prev_bass):0;
  int kick,voice,belt_t;
  kk_prev_bass=music_raw[0];
  if(raw_e>256)raw_e=256;
  if(raw_e>kk_perf_energy)kk_perf_energy+=(raw_e-kk_perf_energy+2)/3;
  else kk_perf_energy+=(raw_e-kk_perf_energy)/6;
  kick=bass_flux*3+(music_band[0]>68?(music_band[0]-68)*2:0)+music_treble_flux/2;
  if(kick>256)kick=256;
  if(kick>kk_bass_pulse)kk_bass_pulse+=(kick-kk_bass_pulse)*3/4;
  else{int dec=kk_bass_pulse*(256-dt*3)/256;kk_bass_pulse=dec>0?dec:0;}
  voice=music_band[2]+music_band[3];
  if(kk_mouth_open>120&&voice>88)belt_t=kk_clamp((kk_mouth_open-100)+(voice-80)*2/3,0,256);
  else if(kk_mouth_open>76&&voice>56)belt_t=kk_clamp((kk_mouth_open-76)+(voice-56)/2,0,140);
  else belt_t=0;
  if(belt_t>kk_vocal_belt)kk_vocal_belt+=(belt_t-kk_vocal_belt+2)/3;
  else kk_vocal_belt+=(belt_t-kk_vocal_belt)/6;
 }else{
  kk_prev_bass=0;
  kk_perf_energy=kk_perf_energy*7/8;if(kk_perf_energy<4)kk_perf_energy=0;
  kk_bass_pulse=kk_bass_pulse*3/4;if(kk_bass_pulse<4)kk_bass_pulse=0;
  kk_vocal_belt=kk_vocal_belt*3/4;if(kk_vocal_belt<4)kk_vocal_belt=0;
 }
 /* 3. Groove & stage-patrol oscillators (slow dreamy sway on ballads, fast groove on upbeat tracks). */
 if(want){
  int g_step=(14+kk_perf_energy/8+kk_bass_pulse/16)*dt/30;
  int p_step=(3+kk_perf_energy/34)*dt/30;
  if(g_step<1)g_step=1;
  if(p_step<1)p_step=1;
  kk_groove_phase=(kk_groove_phase+g_step)&1023;
  kk_patrol_phase=(kk_patrol_phase+p_step)&1023;
 }
 gs=kk_sin256(kk_groove_phase);
 gc=kk_cos256(kk_groove_phase);
 g2s=kk_sin256(kk_groove_phase*2);
 /* 4. Parabolic hop on strong kick/strum hits during high-energy moments (with musical cooldown). */
 if(want&&s>=220&&kk_jump_t==0&&(U32)(now-kk_jump_cd)>=780u){
  if((kk_bass_pulse>140&&kk_perf_energy>92)||(music_treble_flux>90&&kk_perf_energy>108)){
   kk_jump_t=1;
   kk_jump_amp=kk_clamp(12+kk_perf_energy/22+kk_bass_pulse/40,12,24);
   kk_jump_cd=now;
   /* Celebratory note & sparkle burst on hop launch! */
   kk_fx_beat(160,now);
   {int gx=GM_KK_X+kk_dance_dx+120,gy=218+150-kk_neck_lift/2;
    kk_spawn(2,gx-14,gy,-(26+kk_rand(24)),-(40+kk_rand(30)),360+kk_rand(160),now);
    kk_spawn(2,gx+14,gy,(26+kk_rand(24)),-(40+kk_rand(30)),360+kk_rand(160),now);}
  }
 }
 if(kk_jump_t>0){
  kk_jump_t+=(22*dt+15)/30;
  if(kk_jump_t>=256){kk_jump_t=0;kk_jump_y=0;}
  else{int u=kk_jump_t;kk_jump_y=kk_jump_amp*u*(256-u)/16384;}
 }else kk_jump_y=0;
 /* Extra notes & sparkles on sustained dramatic vocal belts while standing. */
 if(want&&s>128&&kk_vocal_belt>148&&(U32)(now-kk_belt_note_at)>=340u){
  int gx=GM_KK_X+kk_dance_dx+118+kk_torso_sway/2,gy=218+120-kk_jump_y;
  kk_belt_note_at=now;
  kk_spawn(kk_rand(2),gx,gy,(kk_rand(2)?1:-1)*(24+kk_rand(36)),-(90+kk_rand(30)),1350+kk_rand(450),now);
  kk_spawn(2,gx+kk_rand(20)-10,gy-8,kk_rand(56)-28,-(30+kk_rand(34)),320+kk_rand(160),now);
 }
 /* 5. Stage horizontal travel (-92..+92 px, wider on loud sections, gentler on ballads). */
 if(want&&s>=80){
  int patrol_amp=26+kk_perf_energy*64/256;
  int move_w=(s-80)*256/176;if(move_w>256)move_w=256;
  tx=(kk_sin256(kk_patrol_phase)*patrol_amp+gs*(4+kk_perf_energy/36))/256;
  tx=kk_clamp(tx*move_w/256,-92,92);
 }else tx=0;
 {int max_step=(6*dt+15)/30;if(max_step<1)max_step=1;
  kk_dance_dx+=tx>kk_dance_dx+max_step?max_step:tx<kk_dance_dx-max_step?-max_step:tx-kk_dance_dx;}
 vel=kk_dance_dx-old_dx;
 kk_walk_vel_sm+=(vel*16-kk_walk_vel_sm)/4;
 /* 6. Full-body expressive articulation blended cleanly by stand factor s (0..256). */
 if(s>0){
  int turn_t,lean_t,sway_t,knee_t,stride_t,neck_t,hp_t,hy_t,ear_t;
  /* Body yaw: swings with groove & turns toward stage walking direction (-70..+110). */
  turn_t=34+(kk_walk_vel_sm*5/8)+gs*(20+kk_perf_energy/5)/256;
  turn_t=kk_clamp(34+(turn_t-34)*s/256,-70,110);
  kk_body_turn+=(turn_t-kk_body_turn)/3;
  /* Torso lean: leans forward affectionately on ballads, leans dramatically BACK on vocal belts! */
  lean_t=0;
  if(kk_perf_energy<115&&kk_mouth_open>24)lean_t+=6+(kk_mouth_open*8/256);
  lean_t-=kk_vocal_belt*26/256;
  lean_t+=kk_bass_pulse/26+gc*4/256;
  lean_t=kk_clamp(lean_t*s/256,-24,24);
  kk_body_lean+=(lean_t-kk_body_lean)/3;
  /* Shoulder/hip side sway (-16..+16). */
  sway_t=kk_clamp((gs*(6+kk_perf_energy*10/256)/256)*s/256,-16,16);
  kk_torso_sway+=(sway_t-kk_torso_sway)/2;
  /* Rhythmic knee bend (0..14): pumps on kick & double-time groove, straightens mid-jump. */
  knee_t=kk_bass_pulse*8/256+(g2s>0?g2s*(3+kk_perf_energy/56)/256:0);
  if(kk_jump_y>4)knee_t=kk_jump_y/6;
  knee_t=kk_clamp(knee_t*s/256,0,14);
  kk_knee_bend+=(knee_t-kk_knee_bend)/2;
  /* Alternating left/right leg stepping (-20..+20). */
  stride_t=gs*(7+kk_perf_energy*9/256)/256+kk_walk_vel_sm/3;
  if(kk_jump_y>4)stride_t=stride_t*2/3;
  stride_t=kk_clamp(stride_t*s/256,-20,20);
  kk_leg_stride+=(stride_t-kk_leg_stride)/2;
  /* Guitar neck lift (0..26): rises dramatically on big strums, choruses & vocal belts. */
  neck_t=(kk_perf_energy*7+kk_bass_pulse*6+kk_vocal_belt*11+music_strum*9)/256;
  neck_t=kk_clamp(neck_t*s/256,0,26);
  if(neck_t>kk_neck_lift)kk_neck_lift+=(neck_t-kk_neck_lift+1)/2;
  else kk_neck_lift+=(neck_t-kk_neck_lift)/5;
  /* Singing head pitch (-34..+28; negative tilts snout up toward sky on belts!). */
  hp_t=-kk_vocal_belt*34/256+kk_bass_pulse*18/256+gc*(5+kk_perf_energy/36)/256;
  hp_t=kk_clamp(hp_t*s/256,-34,28);
  kk_perf_head_pitch+=(hp_t-kk_perf_head_pitch)/2;
  /* Expressive head yaw (-40..+40): keeps connecting with the audience + groovy turns. */
  hy_t=kk_clamp((-(kk_body_turn-34)/2+gs*(10+kk_perf_energy/16)/256)*s/256,-40,40);
  kk_perf_head_yaw+=(hy_t-kk_perf_head_yaw)/2;
  /* Secondary floppy-ear bounce (-14..+14) lagging vertical jump/knee velocity + sway. */
  cur_lift=kk_jump_y-kk_knee_bend;
  lift_vel=cur_lift-kk_prev_lift;kk_prev_lift=cur_lift;
  ear_t=kk_clamp((-lift_vel*2+kk_bass_pulse/24+kk_vocal_belt/32+(kk_torso_sway<0?-kk_torso_sway:kk_torso_sway)/3)*s/256,-14,14);
  kk_ear_flop+=(ear_t-kk_ear_flop)/2;
 }else{
  kk_body_turn=34;kk_body_lean=0;kk_torso_sway=0;kk_knee_bend=0;kk_leg_stride=0;
  kk_neck_lift=0;kk_perf_head_pitch=0;kk_perf_head_yaw=0;kk_ear_flop=0;kk_prev_lift=0;kk_walk_vel_sm=0;
 }
 kk_dance_dy=0;
 kk_dance=(kk_stand_t>0||kk_dance_dx!=0||kk_jump_y!=0);
}
static int kk_fx_was_active;   /* one more stage restore after the last particle / dance goes */

/* Mouth + particle physics; call every frame from the UI timer. */
static void kk_fx_update(U32 now){int i,dt,voice,low,high,target,open;
 dt=(int)(now-kk_fx_clock);kk_fx_clock=now;if(dt>60)dt=60;if(dt<0)dt=0;
 if(music_available){
  voice=music_band[2]+music_band[3];low=music_band[1];high=music_band[4]+music_band[5]/2;
  /* Syllables: opening follows the vocal energy above its own slow average (a
   * held note stays half open, each new syllable snaps it open), not the raw
   * level, so loud mixes do not leave the mouth stuck open. */
  {static int avg;int lift;avg+=(voice-avg)/8;lift=voice-avg;
   target=voice<18?0:(voice-18)+(lift>0?lift*3:0);if(target>256)target=256;}
  open=target>kk_mouth_open?target:kk_mouth_open+(target-kk_mouth_open)/2;   /* instant open, quick close */
  kk_mouth_open=open<8?0:open;
  if(!kk_mouth_open)kk_viseme=KK_V_CLOSED;
  else if(voice<40)kk_viseme=KK_V_U;
  else if(high*3>voice*2)kk_viseme=KK_V_E;
  else if(low>music_band[3]+music_band[3]/2)kk_viseme=KK_V_O;
  else kk_viseme=KK_V_A;
  /* USB Music folder song with lyrics: the lyrics time the syllables (closed between
   * lines), the vocal energy only scales how wide each one opens. */
  {int v=kk_viseme,m=gm_usb_mouth(now,&v);if(m>=0){int amp=voice<18?150:voice>200?256:150+(voice-18)*106/182;
    kk_mouth_open=m*amp/256;if(kk_mouth_open<8)kk_mouth_open=0;kk_viseme=kk_mouth_open?v:KK_V_CLOSED;}}
  if(music_strum_seen&&music_last_strum!=kk_fx_seen_strum){kk_fx_seen_strum=music_last_strum;kk_fx_beat(music_treble_flux,now);}
 }else{kk_mouth_open=kk_mouth_open*3/4;if(kk_mouth_open<8){kk_mouth_open=0;kk_viseme=KK_V_CLOSED;}}
 /* Run choreography AFTER mouth/viseme update so vocal belts react on the exact same frame! */
 kk_dance_update(now);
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
