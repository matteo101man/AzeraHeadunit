/* Native action/status symbols: fixed hitboxes, short icon bounce, no font dependency. */
enum{GM_ICON_MINUS,GM_ICON_PLUS,GM_ICON_ACCEPT,GM_ICON_CANCEL,GM_ICON_PREVIOUS,GM_ICON_NEXT,GM_ICON_UP,GM_ICON_REFRESH,GM_ICON_SPEAKER,GM_ICON_MUTE,GM_ICON_POWER,GM_ICON_WIFI,GM_ICON_CLOCK,GM_ICON_DISPLAY,GM_ICON_INFO,GM_ICON_CONTACTS,GM_ICON_DISC,GM_ICON_PLUG,GM_ICON_ERROR,GM_ICON_UNAVAILABLE,GM_ICON_DISCONNECTED,GM_ICON_LOADING,GM_ICON_PLAY,GM_ICON_PAUSE,GM_ICON_STOP,GM_ICON_SAVE,GM_ICON_LIST,GM_ICON_SUN,GM_ICON_MOON,GM_ICON_SEEK_PREVIOUS,GM_ICON_SEEK_NEXT,GM_ICON_ANDROID,GM_ICON_IPHONE};
typedef struct{W detail[240];int left,top,size;} GM_STATUS_BADGE;
static GM_STATUS_BADGE gm_status_badges[8];static W gm_status_detail[240];static int gm_status_modal,gm_status_present;
static void gm_icon_line(H dc,int x,int y,int dx,int dy,int thick,U32 color){POINT p[4];int n=dx<0?-dx:dx,m=dy<0?-dy:dy,px,py;
 n=n>m?n:m;if(!n)return;px=-dy*thick/n;py=dx*thick/n;
 p[0]=(POINT){x+px,y+py};p[1]=(POINT){x+dx+px,y+dy+py};p[2]=(POINT){x+dx-px,y+dy-py};p[3]=(POINT){x-px,y-py};icon_poly(dc,p,4,color);
}
/* Use the same blue outline and warm light faces as the illustrated navigation. */
static void gm_symbol(H dc,int kind,int x,int y,int size,int enabled){int c=x+size/2,d=y+size/2,r=size*3/8,k;U32 ink=enabled?rgb(72,117,171):rgb(133,154,165),fill=enabled?rgb(255,249,224):rgb(233,240,242);POINT p[5];
 if(kind==GM_ICON_ANDROID){shape(dc,1,c-r,d-r/2,2*r,r+r/2,7,rgb(167,214,162),ink,2);gm_icon_line(dc,c-r/2,d-r/2,-r/3,-r/2,1,ink);gm_icon_line(dc,c+r/2,d-r/2,r/3,-r/2,1,ink);shape(dc,2,c-r/2-1,d,3,3,0,ink,ink,1);shape(dc,2,c+r/2-1,d,3,3,0,ink,ink,1);gm_icon_line(dc,c-r/2,d+r,0,r/3,2,ink);gm_icon_line(dc,c+r/2,d+r,0,r/3,2,ink);}
 else if(kind==GM_ICON_IPHONE){shape(dc,1,c-r*2/3,d-r,4*r/3,2*r,5,fill,ink,2);gm_icon_line(dc,c-r/3,d-r+4,2*r/3,0,1,ink);shape(dc,2,c-2,d+r-6,4,4,0,fill,ink,1);}
 else if(kind==GM_ICON_MINUS||kind==GM_ICON_PLUS){gm_icon_line(dc,c-r,d,2*r,0,2,ink);if(kind==GM_ICON_PLUS)gm_icon_line(dc,c,d-r,0,2*r,2,ink);}
 else if(kind==GM_ICON_ACCEPT){gm_icon_line(dc,c-r,d,2*r/3,r,2,ink);gm_icon_line(dc,c-r/3,d+r,4*r/3,-2*r,2,ink);}
 else if(kind==GM_ICON_CANCEL){gm_icon_line(dc,c-r,d-r,2*r,2*r,2,ink);gm_icon_line(dc,c-r,d+r,2*r,-2*r,2,ink);}
 else if(kind==GM_ICON_PREVIOUS||kind==GM_ICON_NEXT){int direction=kind==GM_ICON_NEXT?1:-1;gm_icon_line(dc,c-direction*r/2,d-r,direction*r,r,2,ink);gm_icon_line(dc,c+direction*r/2,d,-direction*r,r,2,ink);}
 else if(kind==GM_ICON_UP){gm_icon_line(dc,c,d+r,0,-2*r,2,ink);gm_icon_line(dc,c,d-r,-r,r,2,ink);gm_icon_line(dc,c,d-r,r,r,2,ink);}
 else if(kind==GM_ICON_REFRESH){for(k=0;k<22;k++){int a=(k+3)&31,b=(k+4)&31;gm_icon_line(dc,c+wave[(a+8)&31]*r/32,d+wave[a]*r/32,(wave[(b+8)&31]-wave[(a+8)&31])*r/32,(wave[b]-wave[a])*r/32,1,ink);}p[0]=(POINT){c+r,d-r};p[1]=(POINT){c+r,d+r/3};p[2]=(POINT){c-r/3,d-r};icon_poly(dc,p,3,ink);}
 else if(kind==GM_ICON_SPEAKER||kind==GM_ICON_MUTE){p[0]=(POINT){c-r,d-r/3};p[1]=(POINT){c-r/3,d-r/3};p[2]=(POINT){c+r/3,d-r};p[3]=(POINT){c+r/3,d+r};p[4]=(POINT){c-r,d+r/3};icon_poly(dc,p,5,ink);p[0]=(POINT){c-r+2,d-r/3+2};p[1]=(POINT){c-r/3+1,d-r/3+2};p[2]=(POINT){c+r/3-2,d-r+4};p[3]=(POINT){c+r/3-2,d+r-4};p[4]=(POINT){c-r+2,d+r/3-2};icon_poly(dc,p,5,enabled?rgb(151,204,226):rgb(196,213,221));gm_icon_line(dc,c-r+3,d-r/3+3,r/2,0,1,fill);if(kind==GM_ICON_MUTE)gm_icon_line(dc,c-r,d-r,2*r,2*r,2,rgb(193,92,106));else gm_icon_line(dc,c+r,d-r/2,0,r,2,ink);}
 else if(kind==GM_ICON_POWER){shape(dc,2,c-r,d-r,2*r,2*r,0,fill,ink,3);shape(dc,0,c-5,d-r-3,10,r+4,0,fill,fill,1);gm_icon_line(dc,c,d-r-2,0,r+3,2,ink);}
 else if(kind==GM_ICON_WIFI){for(k=0;k<3;k++){int rr=r*(k+1)/3;gm_icon_line(dc,c-rr,d-rr/2,rr,-rr/2,1,ink);gm_icon_line(dc,c,d-rr,rr,rr/2,1,ink);}shape(dc,2,c-3,d+4,6,6,0,ink,ink,1);}
 else if(kind==GM_ICON_CLOCK||kind==GM_ICON_DISC||kind==GM_ICON_INFO){shape(dc,2,c-r,d-r,2*r,2*r,0,enabled?rgb(151,204,226):rgb(196,213,221),ink,2);shape(dc,2,c-r+4,d-r+3,2*r-8,2*r-8,0,fill,fill,1);
  if(kind==GM_ICON_CLOCK){gm_icon_line(dc,c,d,0,-r*2/3,1,ink);gm_icon_line(dc,c,d,r/2,r/3,1,ink);}
  else if(kind==GM_ICON_DISC)shape(dc,2,c-3,d-3,6,6,0,fill,ink,2);
  else{shape(dc,2,c-2,d-r/2,4,4,0,ink,ink,1);gm_icon_line(dc,c,d,0,r/2,2,ink);}}
 else if(kind==GM_ICON_DISPLAY){shape(dc,1,c-r,d-r,2*r,3*r/2,5,enabled?rgb(151,204,226):rgb(196,213,221),ink,2);shape(dc,1,c-r+4,d-r+4,2*r-8,3*r/2-8,3,fill,fill,1);gm_icon_line(dc,c-r+7,d-r+7,r/2,0,1,rgb(255,255,247));gm_icon_line(dc,c,d+r/2,0,r/2,2,ink);shape(dc,1,c-r/2,d+r-2,r,5,3,fill,ink,1);}
 else if(kind==GM_ICON_CONTACTS){for(k=-1;k<=1;k+=2){shape(dc,2,c+k*r/2-r/3,d-r,2*r/3,2*r/3,0,fill,ink,2);shape(dc,1,c+k*r/2-r/2,d, r,r,7,fill,ink,2);}}
 else if(kind==GM_ICON_PLUG||kind==GM_ICON_DISCONNECTED){int gap=kind==GM_ICON_DISCONNECTED?5:0;gm_icon_line(dc,c-r,d, r-gap,0,3,ink);gm_icon_line(dc,c+gap,d,r-gap,0,3,ink);gm_icon_line(dc,c-r/2-gap,d-r/2,0,r,1,ink);gm_icon_line(dc,c+r/2+gap,d-r/2,0,r,1,ink);}
 else if(kind==GM_ICON_ERROR){p[0]=(POINT){c,d-r};p[1]=(POINT){c+r,d+r};p[2]=(POINT){c-r,d+r};icon_poly(dc,p,3,rgb(237,178,75));gm_icon_line(dc,c,d-r/3,0,r*2/3,2,ink);shape(dc,2,c-2,d+r*2/3,4,4,0,ink,ink,1);}
 else if(kind==GM_ICON_UNAVAILABLE){shape(dc,2,c-r,d-r,2*r,2*r,0,fill,ink,2);gm_icon_line(dc,c-r*2/3,d+r*2/3,r*4/3,-r*4/3,2,ink);}
 else if(kind==GM_ICON_LOADING){for(k=-1;k<=1;k++){int radius=2+((GetTickCount()/160+(U32)(k+1))%3==0?2:0);shape(dc,2,c+k*r-radius,d-radius,2*radius,2*radius,0,ink,ink,1);}}
 else if(kind==GM_ICON_PLAY){p[0]=(POINT){c-r,d-r};p[1]=(POINT){c+r,d};p[2]=(POINT){c-r,d+r};icon_poly(dc,p,3,ink);}
 else if(kind==GM_ICON_PAUSE){gm_icon_line(dc,c-r/2,d-r,0,2*r,2,ink);gm_icon_line(dc,c+r/2,d-r,0,2*r,2,ink);}
 else if(kind==GM_ICON_STOP)shape(dc,1,c-r,d-r,2*r,2*r,4,ink,ink,1);
 else if(kind==GM_ICON_SAVE){shape(dc,1,c-r,d-r,2*r,2*r,4,fill,ink,2);shape(dc,0,c-r/2,d-r,r,r/2,0,ink,ink,1);shape(dc,0,c-r/2,d,r,r,0,fill,ink,2);}
 else if(kind==GM_ICON_LIST){for(k=-1;k<=1;k++)gm_icon_line(dc,c-r,d+k*r,2*r,0,1,ink);}
 else if(kind==GM_ICON_SUN){shape(dc,2,c-r/2,d-r/2,r,r,0,fill,ink,2);for(k=0;k<8;k++){int a=k*4;gm_icon_line(dc,c+wave[(a+8)&31]*r*3/4/32,d+wave[a]*r*3/4/32,wave[(a+8)&31]*r/3/32,wave[a]*r/3/32,1,ink);}}
 else if(kind==GM_ICON_MOON){shape(dc,2,c-r,d-r,2*r,2*r,0,ink,ink,1);shape(dc,2,c-r/3,d-r-2,5*r/3,5*r/3,0,fill,fill,1);}
 else if(kind==GM_ICON_SEEK_PREVIOUS||kind==GM_ICON_SEEK_NEXT){int direction=kind==GM_ICON_SEEK_NEXT?1:-1;for(k=0;k<2;k++){int xx=c+(k?1:-1)*r/2;gm_icon_line(dc,xx-direction*r/2,d-r,direction*r,r,2,ink);gm_icon_line(dc,xx+direction*r/2,d,-direction*r,r,2,ink);}}
}
/* Match visible artwork bounds, rather than its transparent canvas dimensions.
   Both glyphs and illustrated artwork occupy about 75-80% of their canvas.
   Keep the optical center on the button face above its three-pixel shadow. */
static void gm_action_icon(H dc,int kind,int x,int y,int w,int h,int enabled){int artwork=kind==GM_ICON_SPEAKER?GM_AERO_SOUND:kind==GM_ICON_CLOCK?GM_AERO_CLOCK:kind==GM_ICON_DISPLAY?GM_AERO_DISPLAY:kind==GM_ICON_INFO?GM_AERO_INFO:kind==GM_ICON_WIFI?GM_AERO_WIFI:-1;
 if(enabled&&artwork>=0&&h>=38&&w>=38){int s=h>=64&&w>=62?56:h>=48&&w>=46?40:32;gm_aero_icon(dc,artwork,x+(w-s)/2,y+(h-3-s)/2+gm_aero_bounce(x,y,w,h),s);return;}
 int size=h>=64?64:h>=52?48:40;if(size>h-6)size=h-6;if(size>w-6)size=w-6;if(size<12)return;
 gm_symbol(dc,kind,x+(w-size)/2,y+(h-3-size)/2+(enabled?gm_aero_bounce(x,y,w,h):0),size,enabled);}
static int gm_action_caption(H dc,const W*name,int x,int y,int w,int h,int enabled){int id=-1;
 if(same(name,L("Phones"))||same(name,L("Calls"))||same(name,L("Call"))||same(name,L("Dialer"))||same(name,L("Mobile"))||same(name,L("Add phone"))){gm_aero_icon(dc,GM_AERO_PHONE,x+(w-32)/2,y+(h-32)/2,32);if(same(name,L("Add phone")))gm_symbol(dc,GM_ICON_PLUS,x+w/2+16,y+(h-24)/2,24,enabled);return 1;}
 if(same(name,L("-"))||same(name,L("- 16"))||same(name,L("- 1"))||same(name,L("Lower"))||same(name,L("Minimum")))id=GM_ICON_MINUS;
 else if(same(name,L("+"))||same(name,L("+ 16"))||same(name,L("+ 1"))||same(name,L("Higher"))||same(name,L("Maximum")))id=GM_ICON_PLUS;
 else if(same(name,L("Apply"))||same(name,L("Apply volume"))||same(name,L("Apply / enable"))||same(name,L("Answer")))id=GM_ICON_ACCEPT; /* Answer: distinct from Call */
 else if(same(name,L("Cancel / reload"))||same(name,L("Cancel"))||same(name,L("Cancel edits"))||same(name,L("Clear")))id=GM_ICON_CANCEL;
 else if(same(name,L("Previous")))id=GM_ICON_PREVIOUS;else if(same(name,L("Next")))id=GM_ICON_NEXT;
 else if(same(name,L("Up / list"))||same(name,L("Back to settings")))id=GM_ICON_UP;
 else if(same(name,L("Back"))||same(name,L("Back to sources"))||same(name,L("Backspace")))id=GM_ICON_PREVIOUS;
 else if(same(name,L("Refresh"))||same(name,L("Refresh status"))||same(name,L("Refresh information")))id=GM_ICON_REFRESH;
 else if(same(name,L("Mute")))id=GM_ICON_MUTE;else if(same(name,L("Unmute")))id=GM_ICON_SPEAKER;
 else if(same(name,L("Scan")))id=GM_ICON_WIFI;else if(same(name,L("Wi-Fi off"))||same(name,L("Disable")))id=GM_ICON_POWER;
 else if(same(name,L("Connect"))||same(name,L("Use Bluetooth")))id=GM_ICON_PLUG;
 else if(same(name,L("Tune down")))id=GM_ICON_PREVIOUS;else if(same(name,L("Tune up")))id=GM_ICON_NEXT;
 else if(same(name,L("Seek down")))id=GM_ICON_SEEK_PREVIOUS;else if(same(name,L("Seek up")))id=GM_ICON_SEEK_NEXT;
 else if(same(name,L("Presets")))id=GM_ICON_LIST;else if(same(name,L("Sources")))id=GM_ICON_DISC;
 else if(same(name,L("Play")))id=GM_ICON_PLAY;else if(same(name,L("Pause")))id=GM_ICON_PAUSE;else if(same(name,L("Stop")))id=GM_ICON_STOP;
 else if(same(name,L("Music")))id=GM_ICON_DISC;else if(same(name,L("Details")))id=GM_ICON_INFO;
 else if(same(name,L("Save verified level"))||same(name,L("Save")))id=GM_ICON_SAVE;
 else if(same(name,L("Cancel pairing"))||same(name,L("Delete"))||same(name,L("Hang up")))id=GM_ICON_CANCEL;
 else if(same(name,L("Contacts")))id=GM_ICON_CONTACTS;
 else if(same(name,L("Audio transfer")))id=GM_ICON_PLUG;
 else if(same(name,L("Home")))id=GM_ICON_UP;else if(same(name,L("Work")))id=GM_ICON_LIST;
 else if(same(name,L("Save BT report")))id=GM_ICON_SAVE;
 else if(same(name,L("Day"))||same(name,L("Day selected")))id=GM_ICON_SUN;
 else if(same(name,L("Night"))||same(name,L("Night selected")))id=GM_ICON_MOON;
 else if(same(name,L("Auto"))||same(name,L("Auto selected")))id=GM_ICON_CLOCK;
 else if(same(name,L("Use saved level")))id=GM_ICON_UP;
 else if(same(name,L("Reload saved preference")))id=GM_ICON_REFRESH;
 else if(same(name,L("Back to display brightness")))id=GM_ICON_PREVIOUS;
 else if(same(name,L("Space")))id=GM_ICON_MINUS;
 if(id<0)return 0;gm_action_icon(dc,id,x,y,w,h,enabled);return 1;
}
static void gm_status_badge(H dc,int kind,const W*detail,int x,int y,int size){int pulse=(int)(GetTickCount()/160)%8;
 if(gm_status_present<8){GM_STATUS_BADGE*b=&gm_status_badges[gm_status_present++];U32 i=0;b->left=x;b->top=y;b->size=size;while(i<239&&detail[i]){b->detail[i]=detail[i];i++;}b->detail[i]=0;}
 shape(dc,2,x+size/2-3-pulse/3,y+size-6,6+pulse*2/3,4,0,rgb(157,207,226),rgb(157,207,226),1);
 gm_symbol(dc,kind,x,y-(pulse<4?pulse:7-pulse),size,1);
}
static int gm_status_tap(int x,int y){int i;if(gm_status_modal){gm_status_modal=0;return 1;}
 for(i=0;i<gm_status_present;i++){GM_STATUS_BADGE*b=&gm_status_badges[i];if(x>=b->left&&x<b->left+b->size&&y>=b->top&&y<b->top+b->size){U32 k;for(k=0;k<240;k++){gm_status_detail[k]=b->detail[k];if(!b->detail[k])break;}gm_status_modal=1;return 1;}}return 0;
}
static void gm_status_modal_draw(H dc){W line[61];U32 i=0,row,k;if(!gm_status_modal)return;shape(dc,1,70,140,660,210,24,rgb(227,255,251),rgb(72,117,171),2);
 for(row=0;row<4&&gm_status_detail[i];row++){for(k=0;k<60&&gm_status_detail[i];k++)line[k]=gm_status_detail[i++];line[k]=0;label(dc,line,90,157+(int)row*27,620,27,19,rgb(29,61,99),0);}gm_action_icon(dc,GM_ICON_CANCEL,300,280,200,56,1);}
static int gm_status_contains(const W*text,const W*word){U32 i,j;for(i=0;i<240&&text[i];i++){for(j=0;word[j]&&i+j<240&&text[i+j];j++){W c=text[i+j];if(c>='A'&&c<='Z')c+=32;if(c!=word[j])break;}if(!word[j])return 1;}return 0;}
/* Call only for status messages, never file names, SSIDs or numeric data. */
static void gm_status_label(H dc,const W*text,int x,int y,int w,int h,int font_size,U32 color,int bold){int kind=-1,size=h<40?h:40;
 if(gm_status_contains(text,L("disconnect")))kind=GM_ICON_DISCONNECTED;
 else if(gm_status_contains(text,L("error"))||gm_status_contains(text,L("fail"))||gm_status_contains(text,L("unknown")))kind=GM_ICON_ERROR;
 else if(gm_status_contains(text,L("unavailable"))||gm_status_contains(text,L("unsupported"))||gm_status_contains(text,L("not initialized"))||gm_status_contains(text,L("missing"))||gm_status_contains(text,L("not active")))kind=GM_ICON_UNAVAILABLE;
 else if(gm_status_contains(text,L("waiting"))||gm_status_contains(text,L("progress"))||gm_status_contains(text,L("connecting"))||gm_status_contains(text,L("reading"))||gm_status_contains(text,L("scanning"))||gm_status_contains(text,L("pending")))kind=GM_ICON_LOADING;
 if(kind>=0)gm_status_badge(dc,kind,text,x+(w-size)/2,y+(h-size)/2,size);else label(dc,text,x,y,w,h,font_size,color,bold);
}
