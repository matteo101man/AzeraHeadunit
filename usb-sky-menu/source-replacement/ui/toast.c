/* Toasts: a short banner at the top of every page when the car reports a
 * change, whether it came from G Market or from the car's own knobs and
 * buttons (volume knob, mute, MODE/source, SEEK/TRACK, tuning knob, and A/C
 * once climate data is decoded: gm_toast_show()).
 * Source of truth is the worker's car snapshot (gm_ui_snapshot): D0 B1/59
 * volume + mute, E0 14 / radio 59 source, band and frequency. The first values
 * after the link comes up are only a baseline (no toast for the start-up state).
 * Drawn last in WM_PAINT; while one is up the page is repainted every 100 ms. */
#define GM_TOAST_MS 2500u
enum{GM_TOAST_TEXT,GM_TOAST_VOLUME};
static W gm_toast_text[80];static U32 gm_toast_until,gm_toast_kind,gm_toast_level,gm_toast_painted_at,gm_toast_was_up;
static int gm_toast_vol=-1,gm_toast_mute=-1,gm_toast_src=-1,gm_toast_freq=-1,gm_toast_band=-1;static U32 gm_toast_baseline_at;
static W*gm_toast_cat(W*o,const W*s){while(*s)*o++=*s++;*o=0;return o;}
static void gm_toast_show(U32 kind,const W*text,U32 level){U32 i;for(i=0;i<79&&text[i];i++)gm_toast_text[i]=text[i];gm_toast_text[i]=0;
 gm_toast_kind=kind;gm_toast_level=level;gm_toast_until=GetTickCount()+GM_TOAST_MS;gm_toast_painted_at=0;}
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
 if(!gm_media_mode||!m->datc_valid)return;f=(int)m->datc_fahrenheit;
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
static void gm_toast_poll(H h,U32 now){gm_toast_climate(now);{const GM_SNAPSHOT*s=&gm_ui_snapshot;W t[80],*o;
 int vol=(s->valid&GM_VALID_VOLUME)?s->volume:-1,mute=(s->valid&GM_VALID_MUTE)?s->mute:-1,src=(s->valid&GM_VALID_SOURCE)?s->source:-1;
 int band=(s->valid&GM_VALID_RADIO)?s->band:-1,freq=(s->valid&GM_VALID_RADIO)?s->frequency:-1,quiet;
 if(!gm_toast_baseline_at&&(vol>=0||src>=0||freq>=0))gm_toast_baseline_at=now|1u;
 quiet=!gm_toast_baseline_at||(U32)(now-gm_toast_baseline_at)<2000u;        /* start-up values are not changes */
 if(!quiet){
  if(mute>=0&&gm_toast_mute>=0&&mute!=gm_toast_mute)gm_toast_show(GM_TOAST_TEXT,mute?L("Muted"):L("Sound on"),0);
  else if(vol>=0&&gm_toast_vol>=0&&vol!=gm_toast_vol){o=gm_toast_cat(t,L("Volume "));controller_number(o,vol);gm_toast_show(GM_TOAST_VOLUME,t,(U32)vol);}
  if(src>=0&&gm_toast_src>=0&&src!=gm_toast_src){o=gm_toast_cat(t,gm_toast_source_name(src));
   if((src==GM_AM||src==GM_FM)&&freq>0){o=gm_toast_cat(o,L("  -  "));gm_toast_station(o,band,freq);}gm_toast_show(GM_TOAST_TEXT,t,0);}
  else if(freq>0&&gm_toast_freq>0&&(freq!=gm_toast_freq||band!=gm_toast_band)){gm_toast_station(t,band,freq);gm_toast_show(GM_TOAST_TEXT,t,0);}}   /* seek / tune */
 if(vol>=0)gm_toast_vol=vol;if(mute>=0)gm_toast_mute=mute;if(src>=0)gm_toast_src=src;if(freq>0){gm_toast_freq=freq;gm_toast_band=band;}
 if((int)(gm_toast_until-now)>0){gm_toast_was_up=1;if(!gm_toast_painted_at||(U32)(now-gm_toast_painted_at)>=100u)InvalidateRect(h,0,0);}
 else if(gm_toast_was_up){gm_toast_was_up=0;InvalidateRect(h,0,0);}}}   /* one more paint to clear it */
static int gm_toast_draw(H dc){   /* 1 = drawn over the page (the cached home frame is then not clean) */
 U32 now=GetTickCount();int x=170,y=10,w=460,hgt=gm_toast_kind==GM_TOAST_VOLUME?78:58;
 if((int)(gm_toast_until-now)<=0)return 0;gm_toast_painted_at=now|1u;
 shape(dc,1,x+3,y+4,w,hgt,22,rgb(29,61,99),rgb(29,61,99),1);                        /* shadow */
 shape(dc,1,x,y,w,hgt,22,rgb(241,251,255),rgb(72,117,171),3);
 label(dc,gm_toast_text,x+10,y+6,w-20,40,22,rgb(29,61,99),1);
 if(gm_toast_kind==GM_TOAST_VOLUME){int bw=w-60,fill=(int)(gm_toast_level>63?63:gm_toast_level)*bw/63;
  shape(dc,1,x+30,y+50,bw,14,7,rgb(214,232,248),rgb(72,117,171),1);if(fill>6)shape(dc,1,x+30,y+50,fill,14,7,rgb(255,214,92),rgb(255,214,92),1);}
 return 1;}
