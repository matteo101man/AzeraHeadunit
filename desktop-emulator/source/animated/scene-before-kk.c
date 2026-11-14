/* Animated 800x480 homebrew scene. Real CE GDI and WM_TIMER, no device APIs.
 * AM/FM/SAT/MEDIA/SETUP only select their own highlight. No menu actions.
 * Shared by the native USB executable and optional Hyundai menu plugin. */
extern H CreateSolidBrush(U32);
extern H CreatePen(int,int,U32);
extern H SelectObject(H,H);
extern int DeleteObject(H);
extern int Rectangle(H,int,int,int,int);
extern int FillRect(H,const void*,H);
extern int RoundRect(H,int,int,int,int,int,int);
extern int Ellipse(H,int,int,int,int);
extern int Polygon(H,const void*,int);
extern H CreateFontIndirectW(const void*);
extern U32 SetTextColor(H,U32);
extern H CreateCompatibleDC(H);
extern H CreateCompatibleBitmap(H,int,int);
extern int BitBlt(H,int,int,int,int,H,int,int,U32);
extern int DeleteDC(H);
extern U32 SetTimer(H,U32,U32,void*);
extern int KillTimer(H,U32);
extern int InvalidateRect(H,const void*,int);
typedef struct{int height,width,escapement,orientation,weight;unsigned char italic,underline,strikeout,charset,outprecision,clipprecision,quality,pitch;W face[32];} FONT;
typedef struct{int x,y;} POINT;
static U32 frame;static int selected=1;static H surface,bitmap,oldbitmap;static U32 timer;
static const int wave[32]={0,6,12,18,23,27,30,31,32,31,30,27,23,18,12,6,0,-6,-12,-18,-23,-27,-30,-31,-32,-31,-30,-27,-23,-18,-12,-6};
static int wobble(U32 phase,int amplitude){return wave[phase&31]*amplitude/32;}
static U32 rgb(int r,int g,int b){return (U32)(r|(g<<8)|(b<<16));}
static void shape(H dc,int kind,int x,int y,int w,int h,int radius,U32 color,U32 outline,int width){
 if(kind==0){RECT r={x,y,x+w,y+h};H b=CreateSolidBrush(color);if(b){FillRect(dc,&r,b);DeleteObject(b);}return;}
 H brush=CreateSolidBrush(color),pen=CreatePen(0,width,outline),ob,op;
 if(!brush||!pen){if(brush)DeleteObject(brush);if(pen)DeleteObject(pen);return;}
 ob=SelectObject(dc,brush);op=SelectObject(dc,pen);
 if(kind==0)Rectangle(dc,x,y,x+w,y+h);else if(kind==1)RoundRect(dc,x,y,x+w,y+h,radius,radius);else Ellipse(dc,x,y,x+w,y+h);
 SelectObject(dc,op);SelectObject(dc,ob);DeleteObject(pen);DeleteObject(brush);
}
static H font(int height,int weight){FONT f={0};U32 i;const W *name=L("Comic Sans MS");f.height=-height;f.weight=weight;f.quality=4;for(i=0;name[i]&&i<31;i++)f.face[i]=name[i];return CreateFontIndirectW(&f);}
static void label(H dc,const W *text,int x,int y,int w,int h,int size,U32 color,int bold){H f=font(size,bold?700:400),old;RECT r={x,y,x+w,y+h};if(!f)return;old=SelectObject(dc,f);SetBkMode(dc,1);SetTextColor(dc,color);DrawTextW(dc,text,-1,&r,0x25);SelectObject(dc,old);DeleteObject(f);}
static void cloud(H dc,int x,int y,int size,U32 color){
 shape(dc,2,x,y+size/3,size*3,size,0,color,color,1);
 shape(dc,2,x+size/3,y,size*3/2,size*3/2,0,color,color,1);
 shape(dc,2,x+size*4/3,y+size/5,size*3/2,size*4/3,0,color,color,1);
}
static void sparkle(H dc,int x,int y,int radius,U32 color){POINT p[8]={{x,y-radius},{x+2,y-2},{x+radius,y},{x+2,y+2},{x,y+radius},{x-2,y+2},{x-radius,y},{x-2,y-2}};H b=CreateSolidBrush(color),pen=CreatePen(0,1,color),ob,op;if(!b||!pen){if(b)DeleteObject(b);if(pen)DeleteObject(pen);return;}ob=SelectObject(dc,b);op=SelectObject(dc,pen);Polygon(dc,p,8);SelectObject(dc,op);SelectObject(dc,ob);DeleteObject(b);DeleteObject(pen);}
static void scene(H dc){
 int i,y,shift=(int)(frame/8%200);U32 sky;const W *names[5]={L("AM"),L("FM"),L("SAT"),L("MEDIA"),L("SETUP")};
 /* Solid GDI bands form a gradient that works on CE without alpha blending. */
 for(y=0;y<480;y+=8){sky=rgb(114+y*108/480,199+y*32/480,230+y*8/480);shape(dc,0,0,y,800,8,0,sky,sky,1);}
 cloud(dc,525-shift,345,115,rgb(239,248,246));cloud(dc,-140+shift,377,100,rgb(247,253,252));
 cloud(dc,265-shift/2,410,95,rgb(255,254,248));cloud(dc,686-shift/3,70,45,rgb(184,227,240));
 sparkle(dc,291,98,7+wobble(frame/2,2),rgb(235,253,255));sparkle(dc,698,320,6+wobble(frame/2+8,2),rgb(255,255,250));
 for(i=0;i<5;i++){
  int x=36,yy=40+i*82,active=(selected==i),lift=active?wobble(frame/2,2):0;
  yy+=lift;
  if(active){shape(dc,1,x-9,yy-8,180,80,76,rgb(179,251,250),rgb(179,251,250),1);shape(dc,1,x-4,yy-4,170,72,68,rgb(227,255,251),rgb(227,255,251),1);}
  shape(dc,1,x+1,yy+6,160,64,64,rgb(110,160,197),rgb(110,160,197),1);
  shape(dc,1,x,yy,160,64,64,active?rgb(193,246,246):rgb(182,213,240),active?rgb(237,255,252):rgb(72,117,171),2);
  shape(dc,1,x+5,yy+5,150,28,30,active?rgb(219,255,253):rgb(216,236,250),active?rgb(219,255,253):rgb(216,236,250),1);
  label(dc,names[i],x,yy-1,160,64,i<3?30:27,rgb(29,61,99),0);
 }
 /* Individual letters breathe and bounce, all computed by this ARM code. */
 for(i=0;i<5;i++){
  W letter[2];int x=252+i*91,yy=169+wobble(frame/2+i*3,6),size=105+wobble(frame/2+i*4,4),j;
  static const int dx[8]={-3,0,3,-3,3,-3,0,3},dy[8]={-3,-3,-3,0,0,3,3,3};
  letter[0]=L("RADIO")[i];letter[1]=0;
  label(dc,letter,x+3,yy+8,100,145,size,rgb(99,164,192),1);
  for(j=0;j<8;j++)label(dc,letter,x+dx[j],yy+dy[j],100,145,size,rgb(23,111,183),1);
  label(dc,letter,x,yy,100,145,size,rgb(255,254,239),1);
 }
 shape(dc,1,610,438,180,34,26,rgb(216,243,249),rgb(72,117,171),1);
#ifdef AZERA_STANDALONE
 label(dc,L("Close"),610,438,180,34,20,rgb(29,61,99),0);
#else
 label(dc,L("Return to Hyundai"),610,438,180,34,18,rgb(29,61,99),0);
#endif
}
static void release_surface(void){if(surface){SelectObject(surface,oldbitmap);if(bitmap)DeleteObject(bitmap);DeleteDC(surface);}surface=0;bitmap=0;oldbitmap=0;}
static int appproc(H h,U32 m,U32 w,U32 l){
 if(m==0x14)return 1;
 if(m==0x113&&w==7){frame++;if(frame==1||frame==12||frame==24)logline(L("Azera native sky animation timer frame."));InvalidateRect(h,0,0);return 0;}
 if(m==0x202){int x=(int)(l&65535),y=(int)(l>>16),i;if(x>=610&&x<790&&y>=438&&y<472){DestroyWindow(h);return 0;}if(x>=36&&x<196){for(i=0;i<5;i++)if(y>=40+i*82&&y<104+i*82){selected=i;InvalidateRect(h,0,0);break;}}return 0;}
 if(m==0x100){if(w==38)selected=(selected+4)%5;else if(w==40)selected=(selected+1)%5;else if(w==27){DestroyWindow(h);return 0;}InvalidateRect(h,0,0);return 0;}
 if(m==0xf){unsigned char ps[64] __attribute__((aligned(8)))={0};H dc=BeginPaint(h,ps);if(dc){if(!surface){surface=CreateCompatibleDC(dc);if(surface){bitmap=CreateCompatibleBitmap(dc,800,480);if(bitmap)oldbitmap=SelectObject(surface,bitmap);else release_surface();}}
  scene(surface?surface:dc);if(surface)BitBlt(dc,0,0,800,480,surface,0,0,0x00cc0020);EndPaint(h,ps);if(frame<3)logline(L("Azera native sky paint complete."));}return 0;}
 if(m==0x10){DestroyWindow(h);return 0;}
 if(m==2){if(timer)KillTimer(h,timer);timer=0;release_surface();app=0;return 0;}
 return DefWindowProcW(h,m,w,l);
}
static void openapp(void){if(app&&IsWindow(app)){SetWindowPos(app,(H)0,0,0,0,0,0x43);return;}
 frame=0;selected=1;app=CreateWindowExW(0,L("AzeraMenuAppWindow"),L("Azera sky menu prototype"),0x50000000,0,0,800,480,parent,0,instance,0);if(!app)return;
 timer=SetTimer(app,7,83,0);logline(L("Animated sky menu opened. Controls change highlight only."));if(!timer)logline(L("ERROR creating animation timer; static UI remains."));InvalidateRect(app,0,0);
}
