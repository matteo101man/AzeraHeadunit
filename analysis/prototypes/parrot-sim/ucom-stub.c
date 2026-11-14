/* Emulator fixture only: scripted UComH stand-in for the unchanged HGaPcomH.
 * Logs every WM_COPYDATA from PCom and, after the one-byte C9 registration
 * (HGaPcomH 121D8, dwData = PCom window), replays \DiskA\__btbridge\ucom-script.txt:
 *   WAIT <ms>        delay
 *   SEND <hex bytes> WM_COPYDATA to PCom, dwData 0 (UComH 17808 init path) */
extern AB_H CreateThread(void*,AB_U32,AB_U32(*)(void*),void*,AB_U32,AB_U32*);
extern int RegisterClassW(const void*);
extern AB_H CreateWindowExW(AB_U32,const AB_W*,const AB_W*,AB_U32,int,int,int,int,AB_H,AB_H,AB_H,void*);
extern int DefWindowProcW(AB_H,AB_U32,AB_U32,AB_U32);
extern int GetMessageW(void*,AB_H,AB_U32,AB_U32);
extern int TranslateMessage(const void*);
extern int DispatchMessageW(const void*);
extern int SendMessageW(AB_H,AB_U32,AB_U32,AB_U32);
extern void Sleep(AB_U32);
extern int CloseHandle(AB_H);
extern void OutputDebugStringW(const AB_W*);
extern AB_H CreateFileW(const AB_W*,AB_U32,AB_U32,void*,AB_U32,AB_U32,AB_H);
extern int ReadFile(AB_H,void*,AB_U32,AB_U32*,void*);
extern AB_H CreateEventW(void*,int,int,const AB_W*);
extern AB_U32 WaitForSingleObject(AB_H,AB_U32);
extern int EventModify(AB_H,AB_U32);
typedef struct {AB_U32 dw,count;const void*data;} UC_COPY;
static AB_H uc_pcom,uc_registered;
static void UcLogBytes(const AB_W*prefix,AB_U32 dw,const unsigned char*p,AB_U32 n){
 static const char hex[]="0123456789ABCDEF";AB_W out[400];AB_U32 k=0,i;
 while(*prefix&&k<40)out[k++]=*prefix++;
 for(i=0;i<8;i++)out[k++]=(AB_W)hex[(dw>>(28-4*i))&15];out[k++]=' ';
 for(i=0;i<n&&k<390;i++){out[k++]=(AB_W)hex[p[i]>>4];out[k++]=(AB_W)hex[p[i]&15];}
 out[k++]='\r';out[k++]='\n';out[k]=0;OutputDebugStringW(out);
}
static int UcProc(AB_H h,AB_U32 m,AB_U32 w,AB_U32 l){
 if(m==0x4a){const UC_COPY*c=(const UC_COPY*)l;
  if(!c)return 0;
  UcLogBytes((const AB_W*)L"UCOMSIM: rx dw=",c->dw,(const unsigned char*)c->data,c->count);
  if(c->count==1&&((const unsigned char*)c->data)[0]==0xC9&&c->dw&&!uc_pcom){uc_pcom=(AB_H)c->dw;EventModify(uc_registered,3);}
  return 1;}
 return DefWindowProcW(h,m,w,l);
}
static int UcHex(char c){return c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:c>='a'&&c<='f'?c-'a'+10:-1;}
static AB_U32 UcScript(void*unused){char text[4096];AB_U32 n=0,i=0;AB_H f;(void)unused;
 if(WaitForSingleObject(uc_registered,0xffffffffu)!=0)return 1;
 OutputDebugStringW((const AB_W*)L"UCOMSIM: PCom registered; running script\r\n");
 f=CreateFileW((const AB_W*)L"\\DiskA\\__btbridge\\ucom-script.txt",0x80000000u,1,0,3,0,0);
 if(f==(AB_H)-1||!f){OutputDebugStringW((const AB_W*)L"UCOMSIM: no script\r\n");return 0;}
 ReadFile(f,text,sizeof text-1,&n,0);CloseHandle(f);text[n]=0;
 while(i<n){unsigned char packet[256];AB_U32 len=0,value=0;
  if(text[i]=='W'&&text[i+1]=='A'){i+=4;while(text[i]==' ')i++;while(text[i]>='0'&&text[i]<='9')value=value*10+(AB_U32)(text[i++]-'0');Sleep(value);}
  else if(text[i]=='S'&&text[i+1]=='E'){UC_COPY c;i+=4;
   while(text[i]&&text[i]!='\r'&&text[i]!='\n'){int a,b;while(text[i]==' ')i++;a=UcHex(text[i]);b=a<0?-1:UcHex(text[i+1]);if(a<0||b<0)break;if(len<256)packet[len++]=(unsigned char)(a*16+b);i+=2;}
   c.dw=0;c.count=len;c.data=packet;UcLogBytes((const AB_W*)L"UCOMSIM: tx dw=",0,packet,len);
   if(len)SendMessageW(uc_pcom,0x4a,0,(AB_U32)&c);}
  while(i<n&&text[i]!='\n')i++;i++;
 }
 OutputDebugStringW((const AB_W*)L"UCOMSIM: script done\r\n");return 0;
}
static AB_U32 AbStub(void*unused){
 struct{AB_U32 style;void*proc;int cls,win;AB_H inst,icon,cursor,brush;const AB_W*menu,*name;}c={0};
 struct{AB_H window;AB_U32 msg,wp,lp,time;int x,y;}m;
 (void)unused;c.proc=(void*)UcProc;c.name=(const AB_W*)L"UComH";
 if(!RegisterClassW(&c)||!CreateWindowExW(0,c.name,c.name,0,0,0,0,0,0,0,0,0))return 1;
 while(GetMessageW(&m,0,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}return 0;
}
static void AbStubStart(void){AB_H thread;AB_U32 n;
 uc_registered=CreateEventW(0,1,0,0);
 thread=CreateThread(0,0,AbStub,0,0,0);if(thread)CloseHandle(thread);
 thread=CreateThread(0,0,UcScript,0,0,0);if(thread)CloseHandle(thread);
 for(n=0;n<40&&!FindWindowW((const AB_W*)L"UComH",0);n++)Sleep(50);
 OutputDebugStringW((const AB_W*)L"ABPROBE: synthetic UCom window; unchanged supervisor startup\r\n");
}
static AB_U32 AbOwnerCount(void){return 1;}
