/* Page 30: ChatGPT (Sources > ChatGPT). Voice only: tap the microphone, speak (up to
 * 8 s), tap again (or wait) to send. The cloud (POST /chat, cloud/API.md) transcribes
 * it, answers as text and may act: start an internet radio station, download songs
 * into \DiskB\Music, or run the music sync. Answers stay on this page in a chat view.
 *
 *  - Capture: ui/cloud-voice.c's microphone path (16 kHz mono) with gm_cv_chat_mode,
 *    boosted by the Microphone page's gain (Settings > Microphone).
 *  - History: \DiskB\GMarket\Chat\<conv>.txt, written by the cloud worker (ui/cloud.c);
 *    the sidebar lists the newest 24 conversations, tapping one reloads it.
 *  - Layout (800x480): sidebar x 24..214, conversation x 226..776, y 62..360;
 *    microphone bar y 366..418; the footer navigation starts at 424. */
#define GM_CHAT_ROWS 6
enum{GM_CHAT_IDLE,GM_CHAT_REC,GM_CHAT_WAIT};
static int gm_chat_state;static U32 gm_chat_at,gm_chat_n,gm_chat_scroll,gm_chat_list_first;
static U32 gm_chat_seen_res,gm_chat_seen_dl,gm_chat_seen_load;static char gm_chat_conv[17];
static const W*gm_chat_status_text;
#define gm_chat_msgs (gm_cm->chat_ui)   /* the conversation on screen (GM_CLOUD_MEM) */

static void gm_chat_new_conv(void){GM_CLOCK_TIME t;U32 v,tick=GetTickCount(),i;static const char hex[]="0123456789abcdef";
 GetLocalTime(&t);v=gm_clock_valid(&t)&&t.year>=2020?gm_cloud_epoch(&t):tick;
 for(i=0;i<8;i++)gm_chat_conv[i]=hex[(v>>(28-i*4))&15];for(i=0;i<4;i++)gm_chat_conv[8+i]=hex[(tick>>(12-i*4))&15];gm_chat_conv[12]=0;
 gm_chat_n=0;gm_chat_scroll=0;}
static void gm_chat_add(U32 who,const W*text){U32 i;GM_CHAT_MSG*m;
 if(!gm_cm||!text||!text[0])return;
 if(gm_chat_n>=GM_CHAT_MSGS){for(i=1;i<GM_CHAT_MSGS;i++)gm_chat_msgs[i-1]=gm_chat_msgs[i];gm_chat_n=GM_CHAT_MSGS-1;}
 m=&gm_chat_msgs[gm_chat_n++];m->who=who;for(i=0;i<GM_CHAT_TEXT-1&&text[i];i++)m->text[i]=text[i];m->text[i]=0;gm_chat_scroll=0;}
static void gm_chat_open(void){
 if(!gm_chat_conv[0])gm_chat_new_conv();
 gm_ask_chat_list=1;gm_chat_list_first=0;gm_chat_status_text=0;}
static void gm_chat_stop_rec(void){if(gm_chat_state==GM_CHAT_REC){gm_cv_close_wave();gm_cv_chat_mode=0;gm_chat_state=GM_CHAT_IDLE;}}
static void gm_chat_leave(void){gm_chat_stop_rec();}

/* A short ASCII line about the car for the assistant (cloud/API.md context=). */
static void gm_chat_context(char*o,U32 cap){U32 n=0,i;const W*t=0,*a=0;const char*lead="page ChatGPT";
 for(i=0;lead[i]&&n+1<cap;i++)o[n++]=lead[i];
 if(gm_music_active&&gm_music&&gm_music->title[0]){t=gm_music->title;a=gm_music->artist;}else if(gm_np_ok){t=gm_np.title;a=gm_np.artist;}
 if(t){const char*p="; now playing: ";for(i=0;p[i]&&n+1<cap;i++)o[n++]=p[i];for(i=0;t[i]&&n+1<cap&&i<60;i++)o[n++]=t[i]<128&&t[i]>=32?(char)t[i]:'?';
  if(a&&a[0]){p=" by ";for(i=0;p[i]&&n+1<cap;i++)o[n++]=p[i];for(i=0;a[i]&&n+1<cap&&i<40;i++)o[n++]=a[i]<128&&a[i]>=32?(char)a[i]:'?';}}
 if(!gm_usb_present()){const char*p="; no USB stick (downloads impossible)";for(i=0;p[i]&&n+1<cap;i++)o[n++]=p[i];}
 o[n]=0;}
/* the Microphone page's boost (q8), as runtime/microphone.c applies it */
static void gm_chat_boost(short*pcm,U32 n){U32 i,g=gm_microphone_gain;if(g==256)return;
 for(i=0;i<n;i++){int v=(int)pcm[i]*(int)g/256;pcm[i]=(short)(v>32767?32767:v<-32768?-32768:v);}}
static void gm_chat_send(U32 now){
 gm_cv_close_wave();gm_cv_chat_mode=0;
 if(gm_cv_samples<GM_CV_MIN){gm_chat_state=GM_CHAT_IDLE;gm_chat_status_text=L("I didn't hear anything. Tap the mic and speak.");gm_ui_sound(GM_SFX_WARN);return;}
 gm_chat_boost(gm_cv_pcm,gm_cv_samples);
 gm_ask_chat_samples=gm_cv_samples;gn_copy(gm_ask_chat_conv,gm_chat_conv,17);gm_chat_context(gm_ask_chat_context,sizeof gm_ask_chat_context);gm_ask_chat=1;
 gm_chat_state=GM_CHAT_WAIT;gm_chat_at=now;gm_chat_status_text=0;gm_ui_sound(GM_SFX_SELECT);}
static void gm_chat_mic(U32 now){const W*why=0;
 if(gm_chat_state==GM_CHAT_REC){gm_chat_send(now);return;}
 if(gm_chat_state==GM_CHAT_WAIT){gm_chat_status_text=L("Still thinking about the last question...");return;}
 if(!gm_cm||!gm_cv_env_ready(&why)){gm_chat_status_text=why?why:L("ChatGPT needs Wi-Fi (Settings > Wi-Fi).");gm_ui_sound(GM_SFX_ERROR);return;}
 if(gm_cv_busy()||gm_cv_mic_busy()||!gm_cv_env_mic_free()){gm_chat_status_text=L("The microphone is busy (call, voice command or K.K.).");gm_ui_sound(GM_SFX_ERROR);return;}
 gm_cv_pcm=gm_cv_env_buffer();if(!gm_cv_pcm){gm_chat_status_text=L("Can't listen right now.");return;}
 gm_cv_env_kk_pause(now);gm_cv_samples=0;gm_cv_chat_mode=1;
 if(!gm_cv_open()){gm_cv_chat_mode=0;gm_chat_status_text=L("The microphone could not be opened.");gm_ui_sound(GM_SFX_ERROR);return;}
 gm_chat_state=GM_CHAT_REC;gm_chat_at=now;gm_chat_status_text=0;gm_ui_sound(GM_SFX_OPEN);}
/* UI timer, from gm_cloud_poll. 1 = repaint. */
static int gm_chat_poll(U32 now){int repaint=0;
 if(gm_chat_state==GM_CHAT_REC){gm_cv_collect();if(gm_cv_samples>=GM_CV_MAX||(U32)(now-gm_chat_at)>=GM_CV_MAX_MS){gm_chat_send(now);repaint=1;}}
 if(!gm_cm)return repaint;
 if(gm_chat_res_seq!=gm_chat_seen_res){gm_chat_seen_res=gm_chat_res_seq;
  if(gm_chat_state==GM_CHAT_WAIT)gm_chat_state=GM_CHAT_IDLE;
  if(gm_chat_res_status>0){gm_chat_add(1,gm_chat_res_heard);gm_chat_add(2,gm_chat_res_text);
   if(gm_chat_res_url[0]){W url[200],note[80],*o;U32 i;for(i=0;i<199&&gm_chat_res_url[i];i++)url[i]=(W)(unsigned char)gm_chat_res_url[i];url[i]=0;
    gm_usb_leave();gm_music_play(url);if(gm_page==25)gm_page=30;   /* keep the chat on screen; Now playing has it too */
    o=controller_copy(note,L("Playing: "));controller_copy(o,gm_chat_res_play[0]?gm_chat_res_play:L("radio station"));gm_chat_add(3,note);}
   if(gm_chat_res_sync){gm_ask_sync=1;gm_chat_add(3,L("Syncing your music library to the USB stick..."));}
   if(gm_chat_res_downloads)gm_chat_add(3,gm_chat_res_downloads>1?L("Downloading the songs to the USB stick's Music folder..."):L("Downloading the song to the USB stick's Music folder..."));
   gm_ask_chat_list=1;gm_ui_sound(GM_SFX_DONE);}
  else{gm_chat_add(3,gm_chat_res_text[0]?gm_chat_res_text:L("No answer arrived."));gm_ui_sound(GM_SFX_ERROR);}
  repaint=1;}
 if(gm_chat_state==GM_CHAT_WAIT&&(U32)(now-gm_chat_at)>125000u){gm_chat_state=GM_CHAT_IDLE;gm_chat_add(3,L("No answer arrived in time."));repaint=1;}
 if(gm_chat_dl_seq!=gm_chat_seen_dl){W note[120],*o;gm_chat_seen_dl=gm_chat_dl_seq;
  o=controller_copy(note,gm_chat_dl_status>0?L("Saved to Music: "):gm_chat_dl_status==-2?L("Put the USB stick in to save: "):L("Download failed: "));controller_copy(o,gm_chat_dl_name);
  gm_chat_add(3,note);if(gm_chat_dl_status>0&&gm_page!=30)gm_toast_show(GM_TOAST_TEXT,note,0);repaint=1;}
 if(gm_chat_load_seq!=gm_chat_seen_load){gm_chat_seen_load=gm_chat_load_seq;   /* gm_cloud_poll already copied the messages into gm_chat_msgs */
  if(!gm_chat_cmp(gm_chat_load_conv,gm_chat_conv)){gm_chat_n=gm_chat_load_n;gm_chat_scroll=0;}repaint=1;}
 return repaint;}

/* ---- drawing ---- */
typedef struct{int left,top,right,bottom;} GM_CHAT_RECT;
static int gm_chat_text(H dc,const W*t,int x,int y,int w,int h,int size,int weight,U32 color,U32 flags){GM_CHAT_RECT r;H f=font_for(t,-1,size,weight),old;
 if(!f)return 0;old=SelectObject(dc,f);SetBkMode(dc,1);SetTextColor(dc,color);r.left=x;r.top=y;r.right=x+w;r.bottom=y+h;
 DrawTextW(dc,t,-1,&r,flags);SelectObject(dc,old);return r.bottom-r.top;}
static int gm_chat_measure(H dc,const W*t,int w,int size){return gm_chat_text(dc,t,0,0,w,2000,size,400,0,0x10|0x400);}   /* DT_WORDBREAK|DT_CALCRECT */
static void gm_chat_draw(H dc){int i,y,bottom=356,shown=0;U32 k;
 /* sidebar */
 gm_puffy_button(dc,24,62,190,40,1,0);gm_symbol(dc,GM_ICON_PLUS,34,70,24,1);label(dc,L("New chat"),62,62,150,40,17,rgb(29,61,99),1);
 label(dc,L("Recent"),24,104,190,20,13,rgb(72,117,171),0);
 for(k=0;k<GM_CHAT_ROWS&&gm_chat_list_first+k<gm_chat_list_n;k++){const GM_CHAT_ITEM*it=&gm_chat_items[gm_chat_list_first+k];int ry=126+(int)k*36,sel=!gm_chat_cmp(it->conv,gm_chat_conv);
  shape(dc,1,24,ry,190,32,12,sel?rgb(249,232,189):rgb(241,251,255),rgb(72,117,171),1);gm_chat_text(dc,it->title,32,ry,176,32,13,sel?700:400,rgb(29,61,99),0x24|0x8000);}   /* VCENTER|SINGLELINE|END_ELLIPSIS */
 if(!gm_chat_list_n)gm_chat_text(dc,gm_usb_present()?L("Your chats are saved on the USB stick."):L("Put the USB stick in to keep your chats."),28,130,182,60,13,400,rgb(110,130,150),0x10);
 if(gm_chat_list_n>GM_CHAT_ROWS){int up=gm_chat_list_first>0,dn=gm_chat_list_first+GM_CHAT_ROWS<gm_chat_list_n;
  gm_puffy_button(dc,24,346,92,30,up,0);gm_symbol(dc,GM_ICON_UP,58,350,22,up);gm_puffy_button(dc,122,346,92,30,dn,0);gm_symbol(dc,GM_ICON_NEXT,156,350,22,dn);}
 {int st=gm_cloud_view.sync_state==GM_SYNC_RUNNING;gm_puffy_button(dc,24,382,190,34,!st,0);label(dc,st?L("Syncing music..."):L("Sync music"),24,382,190,34,15,rgb(29,61,99),1);}
 /* conversation */
 shape(dc,1,226,62,550,300,18,rgb(241,251,255),rgb(72,117,171),1);
 if(!gm_chat_n){gm_chat_text(dc,L("What can I help with?"),226,150,550,40,26,700,rgb(29,61,99),0x25);
  gm_chat_text(dc,L("Tap the microphone and ask anything: play a radio station, find and download free music, weather..."),266,196,470,60,15,400,rgb(72,117,171),0x11);}
 for(i=(int)gm_chat_n-1-(int)gm_chat_scroll;i>=0&&bottom>74;i--){const GM_CHAT_MSG*m=&gm_chat_msgs[i];int w=m->who==3?500:400,h=gm_chat_measure(dc,m->text,w,15),bx,bw;
  if(h<18)h=18;y=bottom-h-12;if(y<70&&shown)break;if(y<70)y=70;
  bw=w+20;{GM_CHAT_RECT r;H f=font_for(m->text,-1,15,400),old;if(f){old=SelectObject(dc,f);r.left=0;r.top=0;r.right=w;r.bottom=2000;DrawTextW(dc,m->text,-1,&r,0x10|0x400);SelectObject(dc,old);if(r.right-r.left+20<bw)bw=r.right-r.left+20;}}
  if(m->who==1){bx=764-bw;shape(dc,1,bx,y,bw,h+10,14,rgb(209,232,255),rgb(209,232,255),1);gm_chat_text(dc,m->text,bx+10,y+5,bw-20,h,15,400,rgb(29,61,99),0x10);}
  else if(m->who==2){bx=238;shape(dc,1,bx,y,bw,h+10,14,rgb(255,255,255),rgb(186,206,224),1);gm_chat_text(dc,m->text,bx+10,y+5,bw-20,h,15,400,rgb(29,61,99),0x10);}
  else gm_chat_text(dc,m->text,251,y+5,500,h,13,400,rgb(110,130,150),0x11);
  bottom=y-4;shown++;}
 /* microphone bar */
 {U32 now=GetTickCount();int cx=501,cy=391,rec=gm_chat_state==GM_CHAT_REC,wait=gm_chat_state==GM_CHAT_WAIT;const W*s;
  if(rec){int pulse=12+(int)((now/60u)%10u);shape(dc,2,cx-26-pulse,cy-26-pulse,52+pulse*2,52+pulse*2,0,rgb(249,232,189),rgb(249,232,189),1);}
  shape(dc,2,cx-28,cy-28,56,56,0,rec?rgb(214,104,40):wait?rgb(200,214,226):rgb(91,186,169),rgb(72,117,171),2);
  gm_aero_icon(dc,GM_AERO_MIC,cx-20,cy-20,40);
  s=gm_chat_status_text?gm_chat_status_text:rec?L("Listening... tap to send"):wait?L("Thinking..."):!gm_cloud_online()?L("ChatGPT needs Wi-Fi"):L("Tap the mic to talk");
  gm_chat_text(dc,s,226,366,236,50,14,700,rgb(29,61,99),0x10|0x4|0x1);   /* centred, wraps */
  if(rec){W t[16],*o=controller_number(t,(int)((GM_CV_MAX_MS-(now-gm_chat_at<GM_CV_MAX_MS?now-gm_chat_at:GM_CV_MAX_MS))/1000u));controller_copy(o,L(" s"));label(dc,t,540,372,60,38,15,rgb(214,104,40),1);}
  {int older=gm_chat_scroll+1<gm_chat_n,newer=gm_chat_scroll>0;
   gm_puffy_button(dc,618,370,76,40,older,0);label(dc,L("Older"),618,370,76,40,14,older?rgb(29,61,99):rgb(140,160,175),1);
   gm_puffy_button(dc,700,370,76,40,newer,0);label(dc,L("Newer"),700,370,76,40,14,newer?rgb(29,61,99):rgb(140,160,175),1);}}}
static void gm_chat_tap(int x,int y){U32 now=GetTickCount();
 if(x>=24&&x<214&&y>=62&&y<102){gm_chat_stop_rec();gm_chat_new_conv();gm_chat_status_text=0;gm_ui_sound(GM_SFX_SELECT);return;}
 if(x>=24&&x<214&&y>=126&&y<126+GM_CHAT_ROWS*36&&(y-126)%36<32){U32 i=gm_chat_list_first+(U32)((y-126)/36);
  if(i<gm_chat_list_n&&gm_chat_state!=GM_CHAT_WAIT){gm_chat_stop_rec();gn_copy(gm_chat_conv,gm_chat_items[i].conv,17);gn_copy(gm_ask_load_conv,gm_chat_conv,17);gm_ask_chat_load=1;gm_chat_n=0;gm_ui_sound(GM_SFX_SELECT);}return;}
 if(y>=346&&y<376&&gm_chat_list_n>GM_CHAT_ROWS){if(x>=24&&x<116&&gm_chat_list_first){gm_chat_list_first-=GM_CHAT_ROWS;gm_ui_sound(GM_SFX_TICK);}
  else if(x>=122&&x<214&&gm_chat_list_first+GM_CHAT_ROWS<gm_chat_list_n){gm_chat_list_first+=GM_CHAT_ROWS;gm_ui_sound(GM_SFX_TICK);}return;}
 if(x>=24&&x<214&&y>=382&&y<416){if(gm_cloud_view.sync_state==GM_SYNC_RUNNING)return;gm_ask_sync=1;gm_ui_sound(GM_SFX_SELECT);
  gm_chat_status_text=gm_cloud_online()?L("Syncing your music library..."):L("Music sync starts when Wi-Fi is online.");return;}
 if(x>=463&&x<539&&y>=353&&y<424){gm_chat_mic(now);return;}
 if(y>=370&&y<410){if(x>=618&&x<694&&gm_chat_scroll+1<gm_chat_n){gm_chat_scroll++;gm_ui_sound(GM_SFX_TICK);}else if(x>=700&&x<776&&gm_chat_scroll){gm_chat_scroll--;gm_ui_sound(GM_SFX_TICK);}}}
