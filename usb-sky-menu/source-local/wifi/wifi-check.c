/* CE6 ARM diagnostic. Query layouts: Microsoft ms905032/ms901087/ms901409.
   IOCTLs verified in supplied ndisuio.dll; no credentials or association writes. */
typedef unsigned int U32; typedef unsigned short W; typedef void *H;
#define L(s) ((const W*)L##s)
#define BAD ((H)0xffffffffu)
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern int CreateDirectoryW(const W*,void*);
extern U32 GetFileAttributesW(const W*);
extern U32 GetLastError(void);
extern H GetModuleHandleW(const W*);
extern void *GetProcAddressW(H,const W*);
extern int DeviceIoControl(H,U32,void*,U32,void*,U32,U32*,void*);
extern void Sleep(U32);
extern int MessageBoxW(H,const W*,const W*,U32);
extern void ExitThread(U32);

/* Runtime logging defaults ON with the known CE USB mount, OFF without it.
 * A manual disable marker overrides USB presence. No writes during probing. */
extern U32 GetLastError(void);
static int gm_logging;
static U32(*gm_usb_attr)(const W*);
__attribute__((used,noinline)) static int gm_usb_present(void){U32 a;if(!gm_usb_attr)return 0;a=gm_usb_attr(L("\\DiskB"));return a!=0xffffffffu&&(a&16)!=0;}
static void gm_config(void){
 H c=GetModuleHandleW(L("coredll.dll"));U32 a;gm_logging=0;gm_usb_attr=0;
 if(!c)return;gm_usb_attr=(void*)GetProcAddressW(c,L("GetFileAttributesW"));
 if(!gm_usb_present())return;a=gm_usb_attr(L("\\DiskA3\\GMarket-v2\\Logging.disabled"));if(a==0xffffffffu){U32 e=GetLastError();gm_logging=e==2||e==3;}
}


typedef int(*RO)(H,const W*,U32,U32,H*);
typedef int(*RV)(H,U32,W*,U32*,U32*,U32*,unsigned char*,U32*);
typedef int(*RK)(H,U32,W*,U32*,U32*,W*,U32*,void*);
typedef int(*RC)(H);
static H file=BAD; static int failed; static RO ro;static RV rv;static RK rk;static RC rc;
static W path[260],run[260]; static U32 buf[8192];
void *memset(void*p,int c,U32 n){unsigned char*q=p;while(n--)*q++=(unsigned char)c;return p;}
void *memcpy(void*p,const void*s,U32 n){unsigned char*q=p;const unsigned char*r=s;while(n--)*q++=*r++;return p;}
static U32 len(const W*s){U32 n=0;while(s[n])n++;return n;}
static void copy(W*d,const W*s){while((*d++=*s++));}
static void cat(W*d,const W*s){copy(d+len(d),s);}
static W lower(W c){return c>='A'&&c<='Z'?c+32:c;}
static int eq(const W*a,const W*b){while(*a&&lower(*a)==lower(*b)){a++;b++;}return lower(*a)==lower(*b);}
static void raw(const void*p,U32 n){unsigned char aligned[1024] __attribute__((aligned(8)));U32 out=0,done=0,k,want;if(failed)return;while(done<n){if(!gm_usb_present()){failed=1;return;}want=n-done;if(want>sizeof aligned)want=sizeof aligned;for(k=0;k<want;k++)aligned[k]=((const unsigned char*)p)[done+k];if(!WriteFile(file,aligned,want,&out,0)||out!=want){failed=1;return;}done+=want;}}
static void text(const W*s){raw(s,len(s)*2);}
static void line(const W*s){text(s);text(L("\r\n"));}
static void num(U32 n){W s[11];U32 i=10;s[i]=0;do{s[--i]=(W)('0'+n%10);n/=10;}while(n);text(s+i);}
static void hex(U32 n){W s[9];U32 i;for(i=0;i<8;i++)s[i]=L("0123456789ABCDEF")[(n>>(28-i*4))&15];s[8]=0;text(s);}
static void error(const W*s,U32 e){text(s);text(L(" error="));num(e);line(L(""));}
static int safe(const W*s){const W*names[]={L("Dll"),L("ImagePath"),L("Name"),L("DisplayName"),L("FriendlyName"),L("Group"),L("Prefix"),L("Index"),L("Bind"),L("Route"),L("UpperBind"),L("BusNumber"),L("DeviceType"),L("NdisVersion"),L("Key"),0};U32 i;for(i=0;names[i];i++)if(eq(s,names[i]))return 1;return 0;}
static void reg(const W*p,int depth){H key;W name[256],child[512];unsigned char data[1024] __attribute__((aligned(4)));U32 i,n,d,t;int e;
 text(L("Registry "));line(p);e=ro((H)0x80000002u,p,0,0x20019,&key);if(e){error(L("RegOpenKeyEx"),e);return;}
 for(i=0;i<256;i++){n=255;d=sizeof(data);t=0;e=rv(key,i,name,&n,0,&t,data,&d);if(e==259)break;if(e){error(L("RegEnumValue"),e);continue;}if(n>255)continue;name[n]=0;if(!safe(name))continue;text(L("  "));text(name);text(L("="));
 if(t==4&&d==4){num(*(U32*)data);}else if((t==1||t==2||t==7)&&d<=sizeof(data)&&!(d&1)){U32 j;W*w=(W*)data;for(j=0;j<d/2;j++){W ch=w[j];if(!ch){if(t==7)text(L(" | "));else break;}else{if(ch<32)ch='?';raw(&ch,2);}}}else text(L("[non-text omitted]"));line(L(""));}
 if(depth)for(i=0;i<128;i++){n=255;e=rk(key,i,name,&n,0,0,0,0);if(e==259)break;if(e){error(L("RegEnumKeyEx"),e);break;}if(n>255||len(p)+n+2>=512)continue;name[n]=0;
 /* Only adapter immediate children and their known driver configuration keys.
    Profiles/security/provider-specific arbitrary subtrees are never dumped. */
 if(depth==1&&!eq(p,L("Drivers\\Active"))&&!eq(name,L("Parms"))&&!eq(name,L("Linkage")))continue;
 copy(child,p);cat(child,L("\\"));cat(child,name);reg(child,depth-1);}
 rc(key);
}
static int oid(H h,W*adapter,U32 id,U32*out){U32 got=0;memset(buf,0,sizeof(buf));buf[0]=id;buf[1]=(U32)adapter;
 if(!DeviceIoControl(h,0x120804,buf,12,buf,sizeof(buf),&got,0)){error(L("  OID query"),GetLastError());return 0;}
 if(got<8||got>sizeof(buf)){line(L("  Malformed OID output; ignored"));return 0;}*out=got-8;return 1;}
static void ssid(unsigned char*s,U32 n){U32 i;for(i=0;i<n;i++){W c=s[i];if(c<32||c>126)c='?';raw(&c,2);}}
static void networks(U32 bytes){unsigned char*p=(unsigned char*)buf+8;U32 count,pos=4,i,size,n;
 if(bytes<4){line(L("  Malformed cached network list"));return;}count=*(U32*)p;text(L("  Cached network count="));num(count);line(L(" (after scan attempt; may still be stale/incomplete)"));
 for(i=0;i<count&&i<128;i++){if(pos>bytes||bytes-pos<104){line(L("  Truncated cached network list"));break;}size=*(U32*)(p+pos);n=*(U32*)(p+pos+12);if(size<104||(size&3)||size>bytes-pos||n>32){line(L("  Invalid cached network record"));break;}text(L("    SSID="));ssid(p+pos+16,n);text(L(" RSSI="));{int r=*(int*)(p+pos+52);if(r<0){text(L("-"));num(0u-(U32)r);}else num((U32)r);}line(L(" dBm"));pos+=size;}
}
static void scan(H h,W*adapter){U32 packet[3]={0x0d01011a,0,0},returned=0;packet[1]=(U32)adapter;
 /* Supplied CE DLL SET worker C04E3DF8 requires 12-byte input, Data+8.
    Zero dummy data satisfies its minimum; the scan OID has no semantic data. */
 if(DeviceIoControl(h,0x120814,packet,12,0,0,&returned,0)){line(L("  Scan request accepted; waiting 7000 ms. Completion/freshness is not guaranteed."));Sleep(7000);}
 else error(L("  Scan request rejected; cached networks may still be available"),GetLastError());
}
static void ndis(void){H h;U32 i,got,n,off,size,wlan=0,bindings=0;W adapter[260];int wireless;
 line(L("NDISUIO active bindings (query only):"));h=CreateFileW(L("UIO1:"),0x80000000u,3,0,3,0,0);
 if(h==BAD){error(L("UIO1 unavailable; WLAN hardware remains unconfirmed"),GetLastError());return;}
 for(i=0;i<64;i++){memset(buf,0,sizeof(buf));buf[0]=i;got=0;if(!DeviceIoControl(h,0x12080c,buf,20,buf,sizeof(buf),&got,0)){U32 e=GetLastError();if(e==259)line(L("Binding enumeration complete."));else error(L("Binding enumeration incomplete"),e);break;}
 off=buf[1];size=buf[2];if(got<20||got>sizeof(buf)||off<20||(off&1)||(size&1)||!size||size>518||off>got||size>got-off){line(L("Malformed binding response; ignored"));break;}
 n=size/2;memcpy(adapter,(unsigned char*)buf+off,size);adapter[n]=0;bindings++;text(L("Adapter "));line(adapter);wireless=0;
 if(oid(h,adapter,0x10202,&got)&&got>=4){text(L("  Physical medium="));num(buf[2]);line(L(""));if(buf[2]==1)wireless=1;}
 if(!wireless&&oid(h,adapter,0x0d010203,&got)&&got>=8&&buf[2]>=1&&buf[2]<=16&&got>=4+4*buf[2])wireless=1;
 if(!wireless){line(L("  No confirmed legacy WLAN OID support; classification inconclusive."));continue;}wlan++;line(L("  WLAN identified by wireless physical medium / 802.11 OIDs."));
 if(oid(h,adapter,0x0d010102,&got)&&got>=36&&buf[2]<=32){text(L("  Current SSID="));ssid((unsigned char*)buf+12,buf[2]);line(L(" (empty does not prove failure)"));}
 if(oid(h,adapter,0x0d010206,&got)&&got>=4){text(L("  RSSI="));{int r=(int)buf[2];if(r<0){text(L("-"));num(0u-(U32)r);}else num((U32)r);}line(L(" dBm"));}
 scan(h,adapter);
 if(oid(h,adapter,0x0d010217,&got))networks(got);else line(L("  Cached networks unavailable; this does not mean no nearby networks."));
 }
 if(i==64)line(L("Binding enumeration capped at 64; incomplete."));text(L("Bindings observed="));num(bindings);text(L("; confirmed WLAN adapters="));num(wlan);line(L(""));
 if(!wlan)line(L("No active WLAN adapter confirmed. Registry-only hints do not prove a fitted radio."));CloseHandle(h);
}
void CollectorEntry(void){U32 attr,i,e=0;int created=0;H mod;W suffix[9];unsigned char bom[2] __attribute__((aligned(8)))={255,254};
 gm_config();if(!gm_logging){MessageBoxW(0,L("Connect USB before starting diagnostics. Logging defaults ON with USB unless manually disabled."),L("Wi-Fi diagnostics"),0);ExitThread(0);return;}
 attr=GetFileAttributesW(L("\\DiskA3\\GMarket-v2\\Logs"));if(attr==0xffffffffu||!(attr&16)){MessageBoxW(0,L("Internal Logs folder is unavailable. Run Repair. No report saved."),L("Wi-Fi Check"),16);ExitThread(1);return;}
 if(!CreateDirectoryW(L("\\DiskA3\\GMarket-v2\\Logs\\Azera-wifi-results"),0)&&GetLastError()!=183){MessageBoxW(0,L("Cannot create Internal report folder. Check USB write access."),L("Wi-Fi Check"),16);ExitThread(1);return;}
 for(i=1;i<10000;i++){U32 j;for(j=0;j<8;j++)suffix[j]=L("0123456789ABCDEF")[(i>>(28-j*4))&15];suffix[8]=0;copy(run,L("\\DiskA3\\GMarket-v2\\Logs\\Azera-wifi-results\\Run"));cat(run,suffix);if(CreateDirectoryW(run,0)){created=1;break;}e=GetLastError();if(e!=183)break;}
 if(!created){MessageBoxW(0,L("Cannot create a fresh USB run folder. No report overwritten."),L("Wi-Fi Check"),16);ExitThread(1);return;}
 copy(path,run);cat(path,L("\\report.txt"));file=CreateFileW(path,0x40000000,1,0,1,0x80,0);if(file==BAD){MessageBoxW(0,L("Cannot create fresh Internal report.txt. Check USB write access."),L("Wi-Fi Check"),16);ExitThread(1);return;}
 raw(bom,2);line(L("Azera Wi-Fi diagnostics v5"));line(L("Read-only registry/binding queries; one scan request per confirmed WLAN adapter. No password/key data collected."));line(L("Registry output uses an allowlist and limited depth (256 values / 128 children per key); other data omitted."));line(L("No association, disconnection, registry edit or driver installation performed."));
 mod=GetModuleHandleW(L("coredll.dll"));ro=(RO)GetProcAddressW(mod,L("RegOpenKeyExW"));rv=(RV)GetProcAddressW(mod,L("RegEnumValueW"));rk=(RK)GetProcAddressW(mod,L("RegEnumKeyExW"));rc=(RC)GetProcAddressW(mod,L("RegCloseKey"));
 if(ro&&rv&&rk&&rc){reg(L("Comm"),2);reg(L("Drivers\\Active"),1);}else line(L("Registry APIs unavailable; registry evidence incomplete."));
 ndis();line(L("End of report."));if(!FlushFileBuffers(file))failed=1;if(!CloseHandle(file))failed=1;
 if(failed)MessageBoxW(0,L("Internal report write/flush failed. Report may be incomplete; retry with writable internal storage."),L("Wi-Fi Check"),16);else MessageBoxW(0,path,L("Wi-Fi report saved"),0);ExitThread(failed?1:0);
}
