/* Original-ROM screen decryption fixture. No phone/TCP/decoder impersonation. */
#include "screen-stream.c"
typedef uint32_t U32;typedef uint16_t W;typedef void*H;
#define L(s) ((const W*)L##s)
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);extern int ReadFile(H,void*,U32,U32*,void*);extern int WriteFile(H,const void*,U32,U32*,void*);extern int FlushFileBuffers(H);extern int CloseHandle(H);extern U32 GetTickCount(void);extern void ExitThread(U32);
static CP_SCREEN_STREAM stream;static uint8_t body[1048576],plain[1048576],chunk[4093],shared[32],key[32],expected[32];static U32 info[32]={0x56535a41,1};
static int save(const W*path,const void*p,U32 bytes){U32 n=0;H f=CreateFileW(path,0x40000000u,0,0,2,0x80,0);int ok;if(f==(H)0xffffffffu)return 0;ok=WriteFile(f,p,bytes,&n,0)&&n==bytes&&FlushFileBuffers(f);if(!CloseHandle(f))ok=0;return ok;}
static int output(void){const uint8_t*p;U32 n,t,used=99;W path[]=L"\\DiskB\\frame-0.bin";if(cp_screen_output(&stream,71,&p,&n,&t,GetTickCount()))return 0;
 if(cp_screen_consume(&stream,71,t+1,GetTickCount())!=CP_SCREEN_STALE)return 0;info[18]=1;if(cp_screen_feed(&stream,71,chunk,0,&used,GetTickCount())!=CP_SCREEN_WAIT||used)return 0;info[19]=1;
 if(stream.kind==CP_SCREEN_CONFIG){if(stream.codec!=CP_SCREEN_H264||stream.authenticated||!save(L("\\DiskB\\config.bin"),p,n))return 0;info[6]=1;info[16]=n;}
 else{if(!stream.authenticated||info[7]>=6)return 0;info[7]++;path[13]=(W)('0'+info[7]);if(!save(path,p,n))return 0;if(n>info[14])info[14]=n;info[8]++;}
 if(!info[20])info[20]=t;info[21]=t;return cp_screen_consume(&stream,71,t,GetTickCount())==0;
}
void CollectorEntry(void){H f=0;U32 i,n=0,at,used,r;int ok=1;static const W done[]=L"\xfeffnative screen stream complete";
 for(i=0;i<32;i++)shared[i]=(uint8_t)i;if(cp_screen_key(key,shared,(const uint8_t*)"71",2))goto finish;
 f=CreateFileW(L("\\DiskB\\key.expected"),0x80000000u,1,0,3,0,0);if(f==(H)0xffffffffu){f=0;goto finish;}ok=ReadFile(f,expected,32,&n,0)&&n==32;if(!CloseHandle(f))ok=0;f=0;if(!ok)goto finish;for(i=0;i<32;i++)if(expected[i]!=key[i])goto finish;info[2]=1;
 if(cp_screen_begin(&stream,71,key,body,plain,sizeof body))goto finish;info[3]=1;info[12]=sizeof body;info[13]=sizeof stream;
 f=CreateFileW(L("\\DiskB\\screen-wire.bin"),0x80000000u,1,0,3,0,0);if(f==(H)0xffffffffu){f=0;goto finish;}info[4]=1;
 for(;;){if(!ReadFile(f,chunk,sizeof chunk,&n,0))goto finish;if(!n)break;info[15]+=n;info[17]++;at=0;while(at<n){r=cp_screen_feed(&stream,71,chunk+at,n-at,&used,GetTickCount());if(r!=0&&r!=1)goto finish;at+=used;if(stream.ready){if(!output())goto finish;}else if(!used)goto finish;}}
 info[5]=1;if(cp_screen_eof(&stream,71,GetTickCount())!=CP_SCREEN_CLOSED)goto finish;info[9]=1;
finish:
 cp_screen_stop(&stream);for(i=0;i<sizeof body;i++)if(body[i]||plain[i])break;info[10]=i==sizeof body;cp_crypto_wipe(shared,sizeof shared);cp_crypto_wipe(key,sizeof key);cp_crypto_wipe(expected,sizeof expected);cp_crypto_wipe(chunk,sizeof chunk);
 info[11]=!f||CloseHandle(f);save(L("\\DiskB\\screen-info.bin"),info,sizeof info);save(L("\\DiskB\\screen-result.txt"),done,sizeof done);ExitThread(0);
}
