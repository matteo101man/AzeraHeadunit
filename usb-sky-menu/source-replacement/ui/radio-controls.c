/* Page 17: FM Radio & Offline Augusta, GA Station Directory.
 * Values are observed from runtime/radio.c; a request never fabricates readback.
 * Layout sits cleanly above GM_NAV_TOP (424):
 *   - Left panel  (x=12..392, y=58..416): Live / Preview station card + tactile tuner controls.
 *   - Right panel (x=400..788, y=58..416): Genre filter pills + scrollable Augusta FM directory. */
static GM_RADIO_VIEW gm_tuner_view;
static int gm_tuner_valid;

/* Directory browse & safe auto-step tuning state */
static int gm_tuner_genre;                /* 0 = All, 1..8 = genre filter */
static U32 gm_tuner_first;                /* First visible station row index */
static int gm_tuner_preview_idx=-1;       /* -1 = live tuned view; 0..29 = inspecting station */
static unsigned char gm_tuner_list[GM_FM_STATION_COUNT];
static U32 gm_tuner_list_n;
static int gm_tuner_list_genre=-1;

static U32 gm_tuner_auto_target;          /* 0 = idle; else target freq_10khz */
static U32 gm_tuner_auto_last_at;
static U32 gm_tuner_auto_started_at;
static U32 gm_tuner_auto_prev_freq;
static int gm_tuner_auto_steps;
static int gm_tuner_auto_stall;
static U32 gm_tuner_last_rev;

#define GM_FM_LIST_ROWS 5
#define GM_FM_L_X 12
#define GM_FM_L_W 380
#define GM_FM_R_X 400
#define GM_FM_R_W 388

static void gm_tuner_rebuild_list(void){
 if(gm_tuner_list_genre==gm_tuner_genre)return;
 gm_tuner_list_n=gm_fm_filter_genre(gm_tuner_genre,gm_tuner_list,GM_FM_STATION_COUNT);
 gm_tuner_list_genre=gm_tuner_genre;
 if(gm_tuner_first>=gm_tuner_list_n)gm_tuner_first=0;
}

static void gm_tuner_auto_cancel(void){
 gm_tuner_auto_target=0;
 gm_tuner_auto_steps=0;
 gm_tuner_auto_stall=0;
}

static void gm_tuner_auto_start(U32 target_freq){
 U32 now=GetTickCount();
 if(!gm_tuner_valid||!gm_tuner_view.capable){
  controller_status=L("Radio tuner not ready; switch to FM first.");
  gm_ui_sound(GM_SFX_ERROR);
  return;
 }
 if(!gm_fm_is_fm_band(gm_tuner_view.band)){
  controller_status=L("Select FM1 or FM2 before tuning FM stations.");
  gm_ui_sound(GM_SFX_ERROR);
  return;
 }
 if(gm_tuner_view.frequency){
  U32 diff=gm_tuner_view.frequency>target_freq?gm_tuner_view.frequency-target_freq:target_freq-gm_tuner_view.frequency;
  if(diff<=5u){
   gm_tuner_auto_cancel();
   gm_tuner_preview_idx=-1;
   controller_status=L("Already tuned to this station.");
   gm_ui_sound(GM_SFX_SELECT);
   return;
  }
 }
 gm_tuner_auto_target=target_freq;
 gm_tuner_auto_started_at=now;
 gm_tuner_auto_last_at=now-200u; /* Allow immediate first step */
 gm_tuner_auto_prev_freq=gm_tuner_view.frequency;
 gm_tuner_auto_steps=0;
 gm_tuner_auto_stall=0;
 controller_status=L("Auto-tuning toward station...");
 gm_ui_sound(GM_SFX_SELECT);
}

/* Periodic poll (call from UI timer in scene.c). Returns 1 if page 17 needs repaint. */
static int gm_tuner_poll(U32 now){
 int repaint=0;
 if(gm_page!=17){
  if(gm_tuner_auto_target)gm_tuner_auto_cancel();
  return 0;
 }
 gm_tuner_valid=gm_runtime_radio(&gm_tuner_view);
 if(gm_tuner_valid&&gm_tuner_view.revision!=gm_tuner_last_rev){
  gm_tuner_last_rev=gm_tuner_view.revision;
  repaint=1;
 }
 if(!gm_tuner_auto_target)return repaint;

 if(!gm_tuner_valid||!gm_tuner_view.capable||!gm_fm_is_fm_band(gm_tuner_view.band)){
  gm_tuner_auto_cancel();
  controller_status=L("Auto-tune stopped: FM tuner unavailable.");
  return 1;
 }
 if((U32)(now-gm_tuner_auto_started_at)>=18000u||gm_tuner_auto_steps>=110){
  gm_tuner_auto_cancel();
  controller_status=L("Auto-tune timed out.");
  return 1;
 }
 if(gm_tuner_view.frequency){
  U32 cur=gm_tuner_view.frequency;
  U32 diff=cur>gm_tuner_auto_target?cur-gm_tuner_auto_target:gm_tuner_auto_target-cur;
  if(diff<=5u){
   gm_tuner_auto_cancel();
   gm_tuner_preview_idx=-1;
   controller_status=L("Tuned to station.");
   gm_ui_sound(GM_SFX_DONE);
   return 1;
  }
  if(!gm_tuner_view.busy&&(U32)(now-gm_tuner_auto_last_at)>=180u){
   int dir;GM_U32 res;
   if(gm_tuner_auto_steps>0){
    if(cur==gm_tuner_auto_prev_freq){
     if(++gm_tuner_auto_stall>=3){
      gm_tuner_auto_cancel();
      controller_status=L("Auto-tune stopped; tuner did not advance.");
      return 1;
     }
    }else gm_tuner_auto_stall=0;
   }
   dir=cur<gm_tuner_auto_target?1:-1;
   res=gm_runtime_radio_control(GM_TUNE,dir);
   if(res==GM_ACCEPTED){
    gm_tuner_auto_prev_freq=cur;
    gm_tuner_auto_last_at=now;
    gm_tuner_auto_steps++;
    repaint=1;
   }else if(res!=GM_BUSY){
    gm_tuner_auto_cancel();
    controller_status=L("Auto-tune unavailable.");
    repaint=1;
   }
  }
 }
 return repaint;
}

static void gm_tuner_ctl_btn(H dc,const W *text,int sym,int x,int y,int w,int h,int enabled,int selected){
 U32 col=enabled?rgb(29,61,99):rgb(125,140,152);
 gm_puffy_button(dc,x,y,w,h,enabled,selected);
 if(sym>=0){
  gm_symbol(dc,sym,x+w/2-10,y+4,20,enabled);
  label(dc,text,x+2,y+22,w-4,h-24,12,col,1);
 }else{
  label(dc,text,x+4,y,w-8,h-2,17,col,1);
 }
}

static void gm_tuner_draw_card(H dc,int ready,int live_idx){
 int show_preview=gm_tuner_preview_idx>=0&&gm_tuner_preview_idx<GM_FM_STATION_COUNT&&gm_tuner_preview_idx!=live_idx;
 int disp_idx=show_preview?gm_tuner_preview_idx:live_idx;
 const GM_FM_STATION *st=gm_fm_station(disp_idx);
 W buf[96],*o;
 U32 disp_freq=st?st->freq_10khz:(gm_tuner_valid&&gm_tuner_view.capable?gm_tuner_view.frequency:0u);

 /* Card frame (x=12..392, y=58..254) */
 shape(dc,1,GM_FM_L_X,58,GM_FM_L_W,196,20,GM_FM_CREAM,GM_FM_INK,3);

 /* 64x64 bespoke station icon (or generic FM badge) */
 gm_fm_draw_icon(dc,st?(int)st->icon_id:GM_FM_ICON_GENERIC,GM_FM_L_X+12,72,64);

 /* Top-right band / status badge */
 if(gm_tuner_auto_target){
  shape(dc,1,GM_FM_L_X+286,68,82,24,12,rgb(249,212,110),GM_FM_BROWN,2);
  gm_fm_text(dc,L("TUNING"),GM_FM_L_X+286,68,82,24,12,700,GM_FM_BROWN,0x25);
 }else if(show_preview){
  shape(dc,1,GM_FM_L_X+286,68,82,24,12,GM_FM_SEL,GM_FM_BROWN,2);
  gm_fm_text(dc,L("PREVIEW"),GM_FM_L_X+286,68,82,24,12,700,GM_FM_BROWN,0x25);
 }else if(gm_tuner_valid&&gm_tuner_view.capable){
  const W *bl=gm_tuner_view.band==0x71?L("AM"):gm_tuner_view.band==0x82?L("FM2"):L("FM1");
  shape(dc,1,GM_FM_L_X+306,68,62,24,12,rgb(212,245,232),rgb(35,126,84),2);
  gm_fm_text(dc,bl,GM_FM_L_X+306,68,62,24,13,700,rgb(24,96,62),0x25);
 }else{
  shape(dc,1,GM_FM_L_X+292,68,76,24,12,rgb(232,238,242),GM_FM_TAN,1);
  gm_fm_text(dc,L("CSRA FM"),GM_FM_L_X+292,68,76,24,12,700,GM_FM_TAN,0x25);
 }

 /* Large frequency readout */
 if(gm_tuner_valid&&gm_tuner_view.capable&&!show_preview&&gm_tuner_view.band==0x71&&disp_freq){
  o=controller_number(buf,(int)disp_freq);controller_copy(o,L(" AM"));
 }else if(disp_freq){
  gm_fm_format_freq_fm(buf,disp_freq);
 }else{
  controller_copy(buf,L("--.- FM"));
 }
 gm_fm_text(dc,buf,GM_FM_L_X+86,66,198,34,26,700,GM_FM_BROWN,0x24|0x8000);

 /* Station Title */
 if(st){
  gm_fm_text(dc,st->title,GM_FM_L_X+86,102,282,28,19,700,rgb(29,61,99),0x24|0x8000);
 }else if(gm_tuner_valid&&gm_tuner_view.capable&&gm_tuner_view.frequency){
  gm_fm_text(dc,gm_tuner_view.band==0x71?L("AM Broadcast"):L("Augusta FM Tuner"),GM_FM_L_X+86,102,282,28,18,700,rgb(29,61,99),0x24|0x8000);
 }else{
  gm_fm_text(dc,L("Augusta, GA FM Guide"),GM_FM_L_X+86,102,282,28,18,700,rgb(29,61,99),0x24|0x8000);
 }

 /* Metadata row: Call Sign + Genre Pill + City of License */
 if(st){
  gm_fm_text(dc,st->callsign,GM_FM_L_X+14,142,88,22,14,700,GM_FM_TAN,0x24|0x8000);
  gm_fm_draw_genre_pill(dc,(int)st->genre_id,GM_FM_L_X+104,140,146,24,0);
  gm_fm_text(dc,st->city,GM_FM_L_X+256,142,112,22,12,700,GM_FM_TAN,0x24|0x8000);
 }else{
  gm_fm_text(dc,L("30 Local CSRA Stations  -  100% Offline"),GM_FM_L_X+14,142,354,22,13,700,GM_FM_TAN,0x24|0x8000);
 }

 /* Subtle divider */
 shape(dc,0,GM_FM_L_X+14,170,GM_FM_L_W-28,1,0,rgb(218,205,180),rgb(218,205,180),1);

 /* Slogan & Sub-format */
 if(st){
  gm_fm_text(dc,st->slogan,GM_FM_L_X+14,174,354,22,14,700,GM_FM_BROWN,0x24|0x8000);
  gm_fm_text(dc,st->subformat,GM_FM_L_X+14,195,354,18,12,400,GM_FM_TAN,0x24|0x8000);
 }else if(gm_tuner_valid&&gm_tuner_view.capable&&gm_tuner_view.frequency){
  gm_fm_text(dc,L("Between listed Augusta stations"),GM_FM_L_X+14,174,354,22,14,700,GM_FM_BROWN,0x24|0x8000);
  gm_fm_text(dc,L("Tap any station on the right to inspect or tune"),GM_FM_L_X+14,195,354,18,12,400,GM_FM_TAN,0x24|0x8000);
 }else{
  gm_fm_text(dc,L("Tap any Augusta station to browse details"),GM_FM_L_X+14,174,354,22,14,700,GM_FM_BROWN,0x24|0x8000);
  gm_fm_text(dc,L("Waiting for live car radio status readback..."),GM_FM_L_X+14,195,354,18,12,400,GM_FM_TAN,0x24|0x8000);
 }

 /* Bottom action/status strip inside card (y=216..246) */
 if(gm_tuner_auto_target){
  o=controller_copy(buf,L("Tuning to "));o=gm_fm_format_freq_fm(o,gm_tuner_auto_target);controller_copy(o,L("..."));
  gm_fm_text(dc,buf,GM_FM_L_X+14,218,248,26,14,700,GM_FM_BROWN,0x24|0x8000);
  gm_puffy_button(dc,GM_FM_L_X+272,216,96,30,1,0);
  label(dc,L("Cancel"),GM_FM_L_X+272,216,96,28,13,rgb(170,50,40),1);
 }else if(show_preview&&st){
  int can_tune=ready&&gm_fm_is_fm_band(gm_tuner_view.band);
  o=controller_copy(buf,L("Tune to "));gm_fm_format_freq_fm(o,st->freq_10khz);
  gm_puffy_button(dc,GM_FM_L_X+14,216,232,30,can_tune,can_tune);
  label(dc,buf,GM_FM_L_X+14,216,232,28,14,can_tune?rgb(29,61,99):rgb(125,140,152),1);
  gm_puffy_button(dc,GM_FM_L_X+254,216,114,30,1,0);
  label(dc,L("Back to live"),GM_FM_L_X+254,216,114,28,13,rgb(29,61,99),1);
 }else{
  const W *msg=!gm_tuner_valid||!gm_tuner_view.capable?L("Waiting for fresh car radio status."):
   gm_tuner_view.busy?L("Request pending; awaiting readback..."):
   L("Radio ready  -  tap any station on the right.");
  gm_fm_text(dc,msg,GM_FM_L_X+14,218,354,24,12,400,GM_FM_TAN,0x24|0x8000);
 }
}

static void gm_tuner_draw(H dc){
 U32 i;int ready,live_idx;W buf[64],*o;
 gm_tuner_valid=gm_runtime_radio(&gm_tuner_view);
 ready=gm_tuner_valid&&gm_tuner_view.capable&&!gm_tuner_view.busy;
 live_idx=(gm_tuner_valid&&gm_tuner_view.capable&&gm_tuner_view.frequency)?
  gm_fm_find_for_band(gm_tuner_view.band,gm_tuner_view.frequency):-1;
 gm_tuner_rebuild_list();

 /* ---- Left Panel: Live/Preview Card + Tactile Tuner Controls ---- */
 gm_tuner_draw_card(dc,ready,live_idx);

 /* Row 1 (y=262, h=46): FM1 | FM2 */
 gm_tuner_ctl_btn(dc,L("FM1"),-1,GM_FM_L_X,262,186,46,ready,gm_tuner_view.capable&&gm_tuner_view.band==0x81u);
 gm_tuner_ctl_btn(dc,L("FM2"),-1,GM_FM_L_X+194,262,186,46,ready,gm_tuner_view.capable&&gm_tuner_view.band==0x82u);

 /* Row 2 (y=314, h=48): Seek - | Tune - | Tune + | Seek + */
 gm_tuner_ctl_btn(dc,L("Seek -"),GM_ICON_SEEK_PREVIOUS,GM_FM_L_X,314,90,48,ready,0);
 gm_tuner_ctl_btn(dc,L("Tune -"),GM_ICON_PREVIOUS,GM_FM_L_X+96,314,90,48,ready,0);
 gm_tuner_ctl_btn(dc,L("Tune +"),GM_ICON_NEXT,GM_FM_L_X+192,314,90,48,ready,0);
 gm_tuner_ctl_btn(dc,L("Seek +"),GM_ICON_SEEK_NEXT,GM_FM_L_X+288,314,92,48,ready,0);

 /* Row 3 (y=368, h=46): Presets | Sources */
 gm_tuner_ctl_btn(dc,L("Presets"),-1,GM_FM_L_X,368,186,46,1,0);
 gm_tuner_ctl_btn(dc,L("Sources"),-1,GM_FM_L_X+194,368,186,46,1,0);

 /* ---- Right Panel: Augusta FM Directory by Genre ---- */
 shape(dc,1,GM_FM_R_X,58,GM_FM_R_W,358,20,GM_FM_CREAM,GM_FM_INK,3);

 /* Genre filter row 1 (y=66, h=26): 0..4 (All, Country, Hip-Hop, Pop, Rock) */
 for(i=0;i<5;i++){
  int bx=GM_FM_R_X+8+(int)i*75,sel=(gm_tuner_genre==(int)i);
  shape(dc,1,bx,66,71,26,13,sel?gm_fm_genres[i].color:GM_FM_CARD,sel?GM_FM_INK:GM_FM_TAN,sel?2:1);
  gm_fm_text(dc,gm_fm_genres[i].short_name,bx+2,66,67,26,12,700,sel?rgb(255,255,255):GM_FM_BROWN,0x25|0x8000);
 }
 /* Genre filter row 2 (y=96, h=26): 5..8 (Hits/AC, Jazz/R&B, News, Gospel) */
 for(i=0;i<4;i++){
  int g=5+(int)i,bx=GM_FM_R_X+8+(int)i*94,sel=(gm_tuner_genre==g);
  shape(dc,1,bx,96,90,26,13,sel?gm_fm_genres[g].color:GM_FM_CARD,sel?GM_FM_INK:GM_FM_TAN,sel?2:1);
  gm_fm_text(dc,gm_fm_genres[g].short_name,bx+2,96,86,26,12,700,sel?rgb(255,255,255):GM_FM_BROWN,0x25|0x8000);
 }

 /* Station rows (y=128..358, 5 rows x 46px step, 42px card height) */
 for(i=0;i<GM_FM_LIST_ROWS&&gm_tuner_first+i<gm_tuner_list_n;i++){
  int st_idx=(int)gm_tuner_list[gm_tuner_first+i];
  const GM_FM_STATION *st=&gm_fm_stations[st_idx];
  int ry=128+(int)i*46;
  int is_live=(st_idx==live_idx);
  int is_sel=(st_idx==gm_tuner_preview_idx);
  U32 bg=is_live?rgb(225,252,235):is_sel?GM_FM_SEL:GM_FM_CARD;
  U32 br=is_live?rgb(35,136,84):is_sel?GM_FM_BROWN:GM_FM_TAN;

  shape(dc,1,GM_FM_R_X+8,ry,GM_FM_R_W-16,42,12,bg,br,is_live||is_sel?3:2);
  gm_fm_draw_icon(dc,(int)st->icon_id,GM_FM_R_X+14,ry+5,32);

  /* Line 1: "99.5  Kicks 99" */
  o=gm_fm_format_freq(buf,st->freq_10khz);
  o=controller_copy(o,L("  "));
  gm_fm_cat_lim(o,buf+64,st->title);
  gm_fm_text(dc,buf,GM_FM_R_X+52,ry+3,240,20,14,700,GM_FM_BROWN,0x24|0x8000);

  /* Line 2: "WKXC-FM  -  Aiken, SC" */
  o=gm_fm_cat_lim(buf,buf+64,st->callsign);
  o=gm_fm_cat_lim(o,buf+64,L("  -  "));
  gm_fm_cat_lim(o,buf+64,st->city);
  gm_fm_text(dc,buf,GM_FM_R_X+52,ry+22,240,17,11,400,GM_FM_TAN,0x24|0x8000);

  /* Right badge: LIVE pill or genre pill */
  if(is_live){
   shape(dc,1,GM_FM_R_X+296,ry+10,76,22,11,rgb(32,148,88),GM_FM_INK,1);
   gm_fm_text(dc,L("ON AIR"),GM_FM_R_X+296,ry+10,76,22,11,700,rgb(255,255,255),0x25);
  }else{
   gm_fm_draw_genre_pill(dc,(int)st->genre_id,GM_FM_R_X+296,ry+10,76,22,1);
  }
 }

 /* Bottom paging bar inside Right Panel (y=364..404) */
 {
  int less=gm_tuner_first>0;
  int more=gm_tuner_first+GM_FM_LIST_ROWS<gm_tuner_list_n;
  U32 cur_pg=gm_tuner_first/GM_FM_LIST_ROWS+1u;
  U32 tot_pg=(gm_tuner_list_n+GM_FM_LIST_ROWS-1u)/GM_FM_LIST_ROWS;
  if(!tot_pg)tot_pg=1u;
  gm_puffy_button(dc,GM_FM_R_X+8,364,96,40,less,0);
  label(dc,L("Prev"),GM_FM_R_X+8,364,96,38,14,less?rgb(29,61,99):rgb(140,160,175),1);
  gm_puffy_button(dc,GM_FM_R_X+112,364,96,40,more,0);
  label(dc,L("Next"),GM_FM_R_X+112,364,96,38,14,more?rgb(29,61,99):rgb(140,160,175),1);
  o=controller_number(buf,(int)cur_pg);
  o=controller_copy(o,L(" / "));
  o=controller_number(o,(int)tot_pg);
  o=controller_copy(o,L("  ("));
  o=controller_number(o,(int)gm_tuner_list_n);
  controller_copy(o,L(")"));
  label(dc,buf,GM_FM_R_X+214,364,166,40,14,GM_FM_TAN,1);
 }
}

static void gm_tuner_tap(int x,int y){
 GM_U32 operation=0,result;int argument=0;
 int live_idx=(gm_tuner_valid&&gm_tuner_view.capable&&gm_tuner_view.frequency)?
  gm_fm_find_for_band(gm_tuner_view.band,gm_tuner_view.frequency):-1;
 gm_tuner_rebuild_list();

 /* ---- Right Panel taps (x >= 400) ---- */
 if(x>=GM_FM_R_X&&x<GM_FM_R_X+GM_FM_R_W){
  /* Genre row 1 (y=66..92): genres 0..4 */
  if(y>=64&&y<94&&x>=GM_FM_R_X+8&&x<GM_FM_R_X+383){
   int col=(x-(GM_FM_R_X+8))/75;
   if(col>=0&&col<5&&(x-(GM_FM_R_X+8))%75<71){
    gm_tuner_genre=col;gm_tuner_first=0;gm_tuner_list_genre=-1;
    gm_ui_sound(GM_SFX_TICK);
   }
   return;
  }
  /* Genre row 2 (y=96..122): genres 5..8 */
  if(y>=94&&y<124&&x>=GM_FM_R_X+8&&x<GM_FM_R_X+384){
   int col=(x-(GM_FM_R_X+8))/94;
   if(col>=0&&col<4&&(x-(GM_FM_R_X+8))%94<90){
    gm_tuner_genre=5+col;gm_tuner_first=0;gm_tuner_list_genre=-1;
    gm_ui_sound(GM_SFX_TICK);
   }
   return;
  }
  /* Station rows (y=128..358) */
  if(y>=128&&y<128+GM_FM_LIST_ROWS*46&&(y-128)%46<42&&x>=GM_FM_R_X+8&&x<GM_FM_R_X+GM_FM_R_W-8){
   U32 row=gm_tuner_first+(U32)((y-128)/46);
   if(row<gm_tuner_list_n){
    int st_idx=(int)gm_tuner_list[row];
    if(gm_tuner_preview_idx==st_idx&&st_idx!=live_idx&&gm_tuner_valid&&gm_tuner_view.capable){
     /* Second tap on already-selected station starts safe auto-step tuning */
     gm_tuner_auto_start(gm_fm_stations[st_idx].freq_10khz);
    }else{
     gm_tuner_auto_cancel();
     gm_tuner_preview_idx=(st_idx==live_idx)?-1:st_idx;
     gm_ui_sound(GM_SFX_SELECT);
    }
   }
   return;
  }
  /* Paging buttons (y=364..404) */
  if(y>=364&&y<404){
   if(x>=GM_FM_R_X+8&&x<GM_FM_R_X+104&&gm_tuner_first){
    gm_tuner_first=gm_tuner_first>=GM_FM_LIST_ROWS?gm_tuner_first-GM_FM_LIST_ROWS:0u;
    gm_ui_sound(GM_SFX_TICK);
   }else if(x>=GM_FM_R_X+112&&x<GM_FM_R_X+208&&gm_tuner_first+GM_FM_LIST_ROWS<gm_tuner_list_n){
    gm_tuner_first+=GM_FM_LIST_ROWS;
    gm_ui_sound(GM_SFX_TICK);
   }
   return;
  }
  return;
 }

 /* ---- Left Panel taps (x=12..392) ---- */
 if(x<GM_FM_L_X||x>=GM_FM_L_X+GM_FM_L_W)return;

 /* Inside Station Card (y=58..254) */
 if(y>=58&&y<254){
  if(gm_tuner_auto_target){
   if(y>=212&&y<250&&x>=GM_FM_L_X+268){
    gm_tuner_auto_cancel();
    controller_status=L("Auto-tune cancelled.");
    gm_ui_sound(GM_SFX_TICK);
   }
   return;
  }
  if(gm_tuner_preview_idx>=0&&gm_tuner_preview_idx<GM_FM_STATION_COUNT&&gm_tuner_preview_idx!=live_idx){
   /* Top-right PREVIEW pill or bottom-right Back to live button */
   if((y>=64&&y<96&&x>=GM_FM_L_X+280)||(y>=212&&y<250&&x>=GM_FM_L_X+250)){
    gm_tuner_preview_idx=-1;
    gm_ui_sound(GM_SFX_TICK);
    return;
   }
   /* Bottom-left "Tune to XX.X FM" button */
   if(y>=212&&y<250&&x>=GM_FM_L_X+10&&x<GM_FM_L_X+248){
    gm_tuner_auto_start(gm_fm_stations[gm_tuner_preview_idx].freq_10khz);
    return;
   }
  }
  return;
 }

 /* Any manual tuner/navigation control cancels auto-tune */
 gm_tuner_auto_cancel();

 /* Row 3 (y=368..414): Presets | Sources */
 if(y>=368&&y<414){
  if(x<GM_FM_L_X+190){gm_page=12;gm_presets_open();}
  else if(x>=GM_FM_L_X+194){gm_page=1;}
  return;
 }

 /* Row 1 (y=262..308): FM1 | FM2 */
 if(y>=262&&y<308){
  operation=GM_BAND;
  if(x<GM_FM_L_X+190)argument=0x81;
  else if(x>=GM_FM_L_X+194)argument=0x82;
  else return;
 }
 /* Row 2 (y=314..362): Seek - | Tune - | Tune + | Seek + */
 else if(y>=314&&y<362){
  if(x<GM_FM_L_X+92){operation=GM_SEEK;argument=-1;}
  else if(x>=GM_FM_L_X+94&&x<GM_FM_L_X+188){operation=GM_TUNE;argument=-1;}
  else if(x>=GM_FM_L_X+190&&x<GM_FM_L_X+284){operation=GM_TUNE;argument=1;}
  else if(x>=GM_FM_L_X+286){operation=GM_SEEK;argument=1;}
  else return;
 }
 if(!operation)return;
 gm_tuner_preview_idx=-1;
 result=gm_runtime_radio_control(operation,argument);
 controller_status=result==GM_ACCEPTED?L("Radio request queued; awaiting readback."):
  result==GM_OK?L("Already on this band."):
  result==GM_BUSY?L("Radio is busy. Wait for readback."):
  L("Radio controls are unavailable.");
}
