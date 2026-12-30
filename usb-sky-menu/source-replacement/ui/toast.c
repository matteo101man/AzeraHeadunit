/* Toasts: a short banner at the top of every page when the car reports a
 * change, whether it came from G Market or from the car's own knobs and
 * buttons (volume knob, mute, MODE/source, SEEK/TRACK, tuning knob, and A/C
 * once climate data is decoded: gm_toast_show()).
 * Source of truth is the worker's car snapshot (gm_ui_snapshot): D0 B1/59
 * volume + mute, E0 14 / radio 59 source, band and frequency. The first values
 * after the link comes up are only a baseline (no toast for the start-up state).
 * Drawn last in WM_PAINT; while one is up the page is repainted every 100 ms. */
#define GM_TOAST_MS 2500u
enum{GM_TOAST_TEXT,GM_TOAST_VOLUME,GM_TOAST_ANSWER,GM_TOAST_DECADES,GM_TOAST_FM};   /* ANSWER: K.K. voice answer; DECADES/FM: 2-line station icon banner */
static int gm_decades_draw_logo_idx(H dc,U32 idx,int x,int y,int size);   /* ui/decades-radio.c */
static W gm_toast_text[240];static U32 gm_toast_until,gm_toast_kind,gm_toast_level,gm_toast_painted_at,gm_toast_was_up;
static int gm_toast_vol=-1,gm_toast_mute=-1,gm_toast_src=-1,gm_toast_freq=-1,gm_toast_band=-1;static U32 gm_toast_baseline_at;
/* The car's E0 14 source code (mode module) as a GM_* source, or -1. */
static int gm_car_source_kind(GM_U32 s){
 if(s==0x71)return GM_AM;if(s>=0x70&&s<=0x83)return GM_FM;if(s==0xa1||s==0xa2)return GM_CD;
 if(s>=0xc0&&s<=0xc3)return GM_AUX;if(s==0xad)return GM_USB;if(s==0xc9)return GM_BT;return -1;}
static int gm_car_muted(void){const GM_SNAPSHOT*s=&gm_ui_snapshot;
 return ((s->valid&GM_VALID_MUTE)&&s->mute)||((s->valid&GM_VALID_VOLUME)&&s->volume==0);}
static W*gm_toast_cat(W*o,const W*s){while(*s)*o++=*s++;*o=0;return o;}
static void gm_toast_show(U32 kind,const W*text,U32 level){U32 i,max=kind==GM_TOAST_ANSWER?239:(kind==GM_TOAST_DECADES||kind==GM_TOAST_FM)?159:79,ms=GM_TOAST_MS;
 for(i=0;i<max&&text[i];i++)gm_toast_text[i]=text[i];gm_toast_text[i]=0;
 if(kind==GM_TOAST_ANSWER){ms=4000u+i*50u;if(ms>12000u)ms=12000u;}   /* time to read it: 4 s + 50 ms per character, at most 12 s */
 else if(kind==GM_TOAST_DECADES){ms=4200u;}
 else if(kind==GM_TOAST_FM){ms=3500u;}
 gm_toast_kind=kind;gm_toast_level=level;gm_toast_until=GetTickCount()+ms;gm_toast_painted_at=0;}
static const W*gm_toast_source_name(int s){return s==GM_AM?L("AM radio"):s==GM_FM?L("FM radio"):s==GM_XM?L("SiriusXM"):s==GM_USB?L("USB music"):s==GM_CD?L("CD"):
 s==GM_IPOD?L("iPod"):s==GM_AUX?L("AUX"):s==GM_BT?L("Bluetooth audio"):L("Source");}
static W*gm_toast_station(W*o,int band,int f){
 if(band==0x71){o=controller_number(o,f);return gm_toast_cat(o,L(" AM"));}
 o=controller_number(o,f/100);*o++='.';*o++=(W)('0'+(f%100)/10);*o=0;return gm_toast_cat(o,L(" FM"));}
/* Climate: the car's own popup request (DATC 0x92 ChangeReqDisp) or any change of
 * the settings the driver controls (set temperatures, fan, A/C, AUTO, off, vents). */
static U32 gm_toast_datc_osd,gm_toast_datc_key,gm_toast_datc_seen;
static W*gm_toast_temp(W*o,U32 t,int f){
 if(t==0xffffu)return gm_toast_cat(o,L("--"));
 if(f?t<630:t<175)return gm_toast_cat(o,L("LO"));if(f?t>890:t>315)return gm_toast_cat(o,L("HI"));   /* LibDATC IsMin/IsMax */
 if(f){o=controller_number(o,(int)(t/10));}else{o=controller_number(o,(int)(t/10));*o++='.';*o++=(W)('0'+t%10);*o=0;}
 *o++=0xb0;*o++=f?'F':'C';*o=0;return o;}
static void gm_toast_climate(U32 now){const GM_UCOMH_MEDIA*m=&gm_um;W t[80],*o;U32 key;int f;(void)now;
 if(!gm_car_mode()||!m->datc_valid)return;f=(int)m->datc_fahrenheit;
 key=(f?m->datc_dr_f:m->datc_dr_c)*31u^(f?m->datc_ps_f:m->datc_ps_c)*131u^m->datc_blower<<20^m->datc_ac<<24^m->datc_auto<<25^m->datc_off<<26^m->datc_mode<<28;
 if(!gm_toast_datc_seen){gm_toast_datc_seen=1;gm_toast_datc_key=key;gm_toast_datc_osd=m->datc_osd;return;}   /* baseline */
 if(key==gm_toast_datc_key&&m->datc_osd==gm_toast_datc_osd)return;
 gm_toast_datc_key=key;gm_toast_datc_osd=m->datc_osd;
 if(m->datc_off==0)return;                                    /* HGaMedia hides its popup for OffDisp 0 */
 if(m->datc_off==2){gm_toast_show(GM_TOAST_TEXT,L("Climate off"),0);return;}   /* the factory "OFF" layout */
 o=gm_toast_temp(t,f?m->datc_dr_f:m->datc_dr_c,f);o=gm_toast_cat(o,L("   "));
 if(m->datc_auto)o=gm_toast_cat(o,L("AUTO  "));else{o=gm_toast_cat(o,L("Fan "));o=controller_number(o,(int)m->datc_blower);o=gm_toast_cat(o,L("  "));}
 o=gm_toast_cat(o,m->datc_ac?L("A/C on   "):L("A/C off   "));gm_toast_temp(o,f?m->datc_ps_f:m->datc_ps_c,f);
 gm_toast_show(GM_TOAST_TEXT,t,0);}
static void gm_toast_poll(H h,U32 now){gm_toast_climate(now);{const GM_SNAPSHOT*s=&gm_ui_snapshot;W t[160],*o;
 int vol=(s->valid&GM_VALID_VOLUME)?s->volume:-1,mute=(s->valid&GM_VALID_MUTE)?s->mute:-1,src=(s->valid&GM_VALID_SOURCE)?s->source:-1;
 int band=(s->valid&GM_VALID_RADIO)?s->band:-1,freq=(s->valid&GM_VALID_RADIO)?s->frequency:-1,quiet;
 if(src<0){GM_U32 cs=0,ca=0,cw=0;if(gm_runtime_source(&cs,&ca,&cw))src=gm_car_source_kind(cs);}   /* Media mode */
 if(!gm_toast_baseline_at&&(vol>=0||src>=0||freq>=0))gm_toast_baseline_at=now|1u;
 quiet=!gm_toast_baseline_at||(U32)(now-gm_toast_baseline_at)<2000u;        /* start-up values are not changes */
 if(!quiet){
  if(mute>=0&&gm_toast_mute>=0&&mute!=gm_toast_mute)gm_toast_show(GM_TOAST_TEXT,mute?L("Muted"):L("Sound on"),0);
  else if(vol>=0&&gm_toast_vol>=0&&vol!=gm_toast_vol){o=gm_toast_cat(t,L("Volume "));controller_number(o,vol);gm_toast_show(GM_TOAST_VOLUME,t,(U32)vol);}
  if(src>=0&&gm_toast_src>=0&&src!=gm_toast_src){
   int fm_idx=(src==GM_FM&&freq>0)?gm_fm_find_for_band((U32)band,(U32)freq):-1;
   if(fm_idx>=0){gm_fm_toast_text(fm_idx,(U32)band,(U32)freq,t,160);gm_toast_show(GM_TOAST_FM,t,(U32)(fm_idx+1));}
   else{o=gm_toast_cat(t,gm_toast_source_name(src));
    if((src==GM_AM||src==GM_FM)&&freq>0){o=gm_toast_cat(o,L("  -  "));gm_toast_station(o,band,freq);}gm_toast_show(GM_TOAST_TEXT,t,0);}}
  else if(freq>0&&gm_toast_freq>0&&(freq!=gm_toast_freq||band!=gm_toast_band)){
   int fm_idx=gm_fm_find_for_band((U32)band,(U32)freq);
   if(fm_idx>=0){gm_fm_toast_text(fm_idx,(U32)band,(U32)freq,t,160);gm_toast_show(GM_TOAST_FM,t,(U32)(fm_idx+1));}
   else{gm_toast_station(t,band,freq);gm_toast_show(GM_TOAST_TEXT,t,0);}}}   /* seek / tune */
 if(vol>=0)gm_toast_vol=vol;if(mute>=0)gm_toast_mute=mute;if(src>=0)gm_toast_src=src;if(freq>0){gm_toast_freq=freq;gm_toast_band=band;}
 if((int)(gm_toast_until-now)>0){gm_toast_was_up=1;if(!gm_toast_painted_at||(!gm_page&&(U32)(now-gm_toast_painted_at)>=200u))InvalidateRect(h,0,0);}
 else if(gm_toast_was_up){gm_toast_was_up=0;InvalidateRect(h,0,0);}}}   /* one more paint to clear it */
static int gm_toast_draw(H dc){   /* 1 = drawn over the page (the cached home frame is then not clean) */
 U32 now=GetTickCount();int x=170,y=10,w=460,hgt=gm_toast_kind==GM_TOAST_VOLUME?78:58;
 if((int)(gm_toast_until-now)<=0)return 0;gm_toast_painted_at=now|1u;
 if(gm_toast_kind==GM_TOAST_ANSWER){H f=font_for(gm_toast_text,-1,20,700),old;RECT r;x=90;w=620;hgt=112;   /* up to 4 wrapped lines */
  shape(dc,1,x+3,y+4,w,hgt,22,rgb(29,61,99),rgb(29,61,99),1);shape(dc,1,x,y,w,hgt,22,rgb(255,253,230),rgb(72,117,171),3);
  if(f){old=SelectObject(dc,f);SetBkMode(dc,1);SetTextColor(dc,rgb(29,61,99));r.left=x+18;r.top=y+10;r.right=x+w-18;r.bottom=y+hgt-8;
   DrawTextW(dc,gm_toast_text,-1,&r,0x11|0x2000);SelectObject(dc,old);}   /* DT_CENTER|DT_WORDBREAK|DT_END_ELLIPSIS */
  return 1;}
 if(gm_toast_kind==GM_TOAST_DECADES||gm_toast_kind==GM_TOAST_FM){W l1[96],l2[96];U32 i=0,j=0;int has_logo=0,tx,tw;x=96;w=608;hgt=78;
  while(gm_toast_text[i]&&gm_toast_text[i]!='\n'&&i<95){l1[i]=gm_toast_text[i];i++;}l1[i]=0;
  if(gm_toast_text[i]=='\n'){i++;while(gm_toast_text[i]&&j<95){l2[j++]=gm_toast_text[i++];}}l2[j]=0;
  shape(dc,1,x+3,y+4,w,hgt,22,rgb(29,61,99),rgb(29,61,99),1);
  shape(dc,1,x,y,w,hgt,22,rgb(255,253,230),rgb(72,117,171),3);
  if(gm_toast_level>0){
   if(gm_toast_kind==GM_TOAST_FM)has_logo=gm_fm_draw_icon(dc,(int)(gm_toast_level-1u),x+16,y+13,52);
   else has_logo=gm_decades_draw_logo_idx(dc,gm_toast_level-1u,x+16,y+13,52);
  }
  tx=has_logo?x+76:x+14;tw=has_logo?w-90:w-28;
  label(dc,l1,tx,y+8,tw,34,20,rgb(29,61,99),1);
  if(l2[0])label(dc,l2,tx,y+43,tw,28,16,rgb(72,117,171),1);
  return 1;}
 shape(dc,1,x+3,y+4,w,hgt,22,rgb(29,61,99),rgb(29,61,99),1);                        /* shadow */
 shape(dc,1,x,y,w,hgt,22,rgb(241,251,255),rgb(72,117,171),3);
 label(dc,gm_toast_text,x+10,y+6,w-20,40,22,rgb(29,61,99),1);
 if(gm_toast_kind==GM_TOAST_VOLUME){int bw=w-60,fill=(int)(gm_toast_level>63?63:gm_toast_level)*bw/63;
  shape(dc,1,x+30,y+50,bw,14,7,rgb(214,232,248),rgb(72,117,171),1);if(fill>6)shape(dc,1,x+30,y+50,fill,14,7,rgb(255,214,92),rgb(255,214,92),1);}
 return 1;}
