/* Private emulator initialization fixture; never a replacement display driver. */
typedef unsigned int U;
typedef unsigned short H;
typedef unsigned char B;
typedef unsigned short W;
typedef void *P;
extern P VirtualAlloc(P,U,U,U);
extern int VirtualCopy(P,P,U,U);
extern int VirtualFree(P,U,U);
extern P LoadLibraryW(const W*);
extern P GetProcAddressW(P,const W*);
extern int FlushInstructionCache(P,P,U);
extern P CreateThread(P,U,U(*)(P),P,U,U*);
extern int CloseHandle(P);
extern void Sleep(U);
extern int IsAPIReady(U);
extern U GetFileAttributesW(const W*);
extern P CreateFileW(const W*,U,U,P,U,U,P);
extern int ReadFile(P,P,U,U*,P);
extern int CreateProcessW(const W*,W*,P,P,int,U,P,const W*,P,P);
extern void NKDbgPrintfW(const W*,...);
extern U GetLastError(void);
extern U GetCallerVMProcessId(void);
static volatile U window_base=0xCEF0BA5E;
static U started;
static U rd(const B*p){return (U)p[0]|(U)p[1]<<8|(U)p[2]<<16|(U)p[3]<<24;}
static H rh(const B*p){return (H)(p[0]|p[1]<<8);}
static void cp(B*d,const B*s,U n){while(n--)*d++=*s++;}
static int eq(const char*a,const char*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static int span(U off,U n,U size){return off<=size&&n<=size-off;}
static B* map_fail(U stage){NKDbgPrintfW((const W*)L"[brightness-bootstrap] body map failure stage=%u gle=%u\r\n",stage,GetLastError());return 0;}
/* Prebuilt ARM stub 10001D64..10001D6C proves flags 0x600|4. */
static P mmio(U pa,U size){
 P v=VirtualAlloc(0,size,0x2000,1);U error=GetLastError(),ok;
 NKDbgPrintfW((const W*)L"[brightness-bootstrap] MMIO reserve pa=%08x size=%u va=%08x gle=%u vm=%08x allocfn=%08x copyfn=%08x\r\n",pa,size,v,error,GetCallerVMProcessId(),VirtualAlloc,VirtualCopy);
 if(!v)return 0;
 ok=VirtualCopy(v,(P)(pa>>8),size,0x604);error=GetLastError();
 NKDbgPrintfW((const W*)L"[brightness-bootstrap] MMIO copy dest=%08x source=%08x size=%u flags=00000604 result=%u gle=%u\r\n",v,pa>>8,size,ok,error);
 if(!ok){VirtualFree(v,0,0x8000);return 0;}return v;
}
/* Same ARM HIGHLOW/ABSOLUTE mapper and CE wide import lookup as cerf_guest_stub. */
static B* body_map(const B*raw,U rawsize){
 U nt,ns,opts,sz,hdr,basepref,entry,sec,i,delta,rr,rs,done,id,is; B*b;
 if(rawsize<64||rh(raw)!=0x5A4D)return map_fail(1);nt=rd(raw+60);
 if(!span(nt,248,rawsize)||rd(raw+nt)!=0x4550||rh(raw+nt+24)!=0x10B)return map_fail(2);
 ns=rh(raw+nt+6);opts=rh(raw+nt+20);sec=nt+24+opts;
 sz=rd(raw+nt+80);hdr=rd(raw+nt+84);basepref=rd(raw+nt+52);entry=rd(raw+nt+40);
 if(sz>0x400000||!sz||hdr>sz||!span(0,hdr,rawsize)||!span(sec,ns*40,rawsize))return map_fail(3);
 b=(B*)VirtualAlloc(0,sz,0x3000,0x40);NKDbgPrintfW((const W*)L"[brightness-bootstrap] image allocation=%08x size=%u gle=%u\r\n",b,sz,GetLastError());if(!b)return map_fail(4);cp(b,raw,hdr);
 for(i=0;i<ns;i++){const B*s=raw+sec+i*40;U vs=rd(s+8),va=rd(s+12),n=rd(s+16),off=rd(s+20);if(n>vs)n=vs;if(!span(va,vs,sz)||!span(off,n,rawsize))return map_fail(10);if(n)cp(b+va,raw+off,n);}
 delta=(U)b-basepref;rr=rd(raw+nt+160);rs=rd(raw+nt+164);done=0;
 if(delta&&!rs)return map_fail(11);if(!span(rr,rs,sz))return map_fail(12);
 while(done<rs){U page,block,j;if(rs-done<8)return map_fail(13);page=rd(b+rr+done);block=rd(b+rr+done+4);if(block<8||block>rs-done||(block&1))return map_fail(14);for(j=8;j<block;j+=2){H x=rh(b+rr+done+j);U off=page+(x&4095),type=x>>12;if(type==3){if(!span(off,4,sz))return map_fail(15);*(U*)(b+off)+=delta;}else if(type)return map_fail(16);}done+=block;}
 id=rd(raw+nt+128);is=rd(raw+nt+132);if(!span(id,is,sz))return map_fail(17);
 if(is){U at=id;while(span(at,20,sz)&&rd(b+at+12)){W dll[64];U j,oft,ft;P h;const B*n=b+rd(b+at+12);for(j=0;j<63&&n[j];j++)dll[j]=n[j];dll[j]=0;/* This fixture runs in NK; mirror the CE kernel-loader coredll remap. */ h=LoadLibraryW(eq((const char*)n,"coredll.dll")?(const W*)L"k.coredll.dll":dll);if(!h)return map_fail(18);oft=rd(b+at);ft=rd(b+at+16);if(!oft)oft=ft;
 while(span(oft,4,sz)&&span(ft,4,sz)&&rd(b+oft)){U v=rd(b+oft);P fn;if(v&0x80000000)fn=GetProcAddressW(h,(const W*)(v&65535));else{W name[128];U k;if(!span(v,3,sz))return map_fail(19);for(k=0;k<127&&span(v+2+k,1,sz)&&b[v+2+k];k++)name[k]=b[v+2+k];name[k]=0;fn=GetProcAddressW(h,name);}if(!fn)return map_fail(20);*(U*)(b+ft)=(U)fn;oft+=4;ft+=4;}at+=20;}}
 NKDbgPrintfW((const W*)L"[brightness-bootstrap] imports resolved, calling body attach entry=%08x\r\n",b+entry);
 /* CE pseudo current-process handle, as used by the prebuilt guest stub. */
 FlushInstructionCache((P)0x42,b,sz);
 if(entry&&(!span(entry,4,sz)||!((int(*)(P,U,P))(b+entry))(b,1,0)))return map_fail(21);
 NKDbgPrintfW((const W*)L"[brightness-bootstrap] body mapped=%08x bytes=%u\r\n",b,sz);return b;
}
static P find_export(B*b,const char*name){U nt=rd(b+60),ed=rd(b+nt+120),i;B*e=b+ed;U*n=(U*)(b+rd(e+32)),*f=(U*)(b+rd(e+28));H*o=(H*)(b+rd(e+36));if(!ed)return 0;for(i=0;i<rd(e+24);i++)if(eq((char*)b+n[i],name))return b+f[o[i]];return 0;}
static int marker(void){
 const char expected[]="AZERA-BRIGHTNESS-PRIVATE-V1";char data[32];U n=0,i;P f=CreateFileW((const W*)L"\\DiskB\\AZERA-BRIGHTNESS-PRIVATE.OK",0x80000000,1,0,3,0,0);
 if(f==(P)0xFFFFFFFF)return 0;if(!ReadFile(f,data,sizeof(data),&n,0)){CloseHandle(f);return 0;}CloseHandle(f);if(n!=sizeof(expected)-1)return 0;for(i=0;i<n;i++)if(data[i]!=expected[i])return 0;return 1;
}
static U worker(P unused){
 U i,size,pi[4]={0,0,0,0};const U*header;const B*raw;B*b;U(*init)(U);(void)unused;
 NKDbgPrintfW((const W*)L"[brightness-bootstrap] worker entered window=%08x ready81=%u ready17=%u\r\n",window_base,IsAPIReady(81),IsAPIReady(17));
 for(i=0;i<600&&!IsAPIReady(81);i++)Sleep(100);if(!IsAPIReady(81)){NKDbgPrintfW((const W*)L"[brightness-bootstrap] GWES timeout ready81=%u ready17=%u\r\n",IsAPIReady(81),IsAPIReady(17));return 1;}
 NKDbgPrintfW((const W*)L"[brightness-bootstrap] GWES ready, mapping header\r\n");
 header=(const U*)mmio(window_base+0x10000,4096);NKDbgPrintfW((const W*)L"[brightness-bootstrap] header mapping=%08x gle=%u\r\n",header,GetLastError());if(!header)return 2;size=header[0];NKDbgPrintfW((const W*)L"[brightness-bootstrap] raw body size=%u\r\n",size);if(!size||size>0xD0000){NKDbgPrintfW((const W*)L"[brightness-bootstrap] invalid body size\r\n");return 3;}
 raw=(const B*)mmio(window_base+0x11000,(size+4095)&~4095);NKDbgPrintfW((const W*)L"[brightness-bootstrap] raw mapping=%08x gle=%u\r\n",raw,GetLastError());if(!raw)return 4;b=body_map(raw,size);if(!b){NKDbgPrintfW((const W*)L"[brightness-bootstrap] manual body mapping failed gle=%u\r\n",GetLastError());return 5;}
 init=(U(*)(U))find_export(b,"CDD_Init");NKDbgPrintfW((const W*)L"[brightness-bootstrap] invoking CDD_Init=%08x\r\n",init);if(!init)return 6;
 NKDbgPrintfW((const W*)L"[brightness-bootstrap] CDD_Init=%08x result=%08x\r\n",init,init(0));
 NKDbgPrintfW((const W*)L"[brightness-bootstrap] waiting for DiskB private marker and probe\r\n");
 for(i=0;i<600;i++){if(marker()&&GetFileAttributesW((const W*)L"\\DiskB\\AzeraUsbStartupProbe.exe")!=0xFFFFFFFF)break;Sleep(100);}
 if(i==600){NKDbgPrintfW((const W*)L"[brightness-bootstrap] private marker/probe timeout\r\n");return 7;}
 i=CreateProcessW((const W*)L"\\DiskB\\AzeraUsbStartupProbe.exe",0,0,0,0,0,0,0,0,pi);
 NKDbgPrintfW((const W*)L"[brightness-bootstrap] direct probe launch=%u gle=%u\r\n",i,GetLastError());if(i){CloseHandle((P)pi[0]);CloseHandle((P)pi[1]);}return !i;
}
/* Only the original eight-byte entry wrapper is patched. Original GPE methods
   and C08F3714 remain intact; the original return and dispatch table are used. */
U CollectorEntry(U version,U bytes,U*table,P callbacks){
 U result=((U(*)(U,U,P,P))0xC08F3714)(version,bytes,table,callbacks);U i,count=0,snapshot[31],valid=0,unchanged=1;P thread;
 NKDbgPrintfW((const W*)L"[brightness-bootstrap] original enable=C08F3714 result=%08x table=%08x bytes=%u\r\n",result,table,bytes);
 /* Original C08F37DC..37E8 memcpy copies a dense pointer array, not DRVENABLEDATA. */
 if(result&&table&&(bytes==0x74||bytes==0x78||bytes==0x7C)){valid=1;count=bytes/4;for(i=0;i<count;i++){snapshot[i]=table[i];NKDbgPrintfW((const W*)L"[brightness-bootstrap] original dispatch index=%u function=%08x\r\n",i,table[i]);}}
 NKDbgPrintfW((const W*)L"[brightness-bootstrap] starting worker result=%u started=%u entry=%08x\r\n",result,started,worker);
 if(result&&!started){started=1;thread=CreateThread(0,0,worker,0,0,0);NKDbgPrintfW((const W*)L"[brightness-bootstrap] CreateThread handle=%08x gle=%u\r\n",thread,GetLastError());if(thread)CloseHandle(thread);}
 if(valid){for(i=0;i<count;i++)if(snapshot[i]!=table[i])unchanged=0;NKDbgPrintfW((const W*)L"[brightness-bootstrap] original table before/after preserved=%u entries=%u return=%08x\r\n",unchanged,count,result);}
 return result;
}
