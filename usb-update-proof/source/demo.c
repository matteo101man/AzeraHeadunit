typedef unsigned short W;
typedef void *H;
extern int MessageBoxW(H,const W*,const W*,unsigned int);
extern void ExitThread(unsigned int);
volatile unsigned int proof_version=1;
__attribute__((used)) void CollectorEntry(void){
 MessageBoxW(0,(const W*)L"Azera Homebrew Proof v1\r\n\r\nThis application was installed from USB.\r\nIf you opened it from DiskA3 after a restart, the install persisted.\r\n\r\nThe installer can remove this application.",(const W*)L"Azera Homebrew Proof",0);
 ExitThread(proof_version==1?0:1);
}
