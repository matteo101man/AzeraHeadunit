static CP_CE_SERVICE_WORKER resident;static U32 service_results[32]={0x52535a41,1},child_process[4];
extern int FlushFileBuffers(H);
extern int ReadFile(H,void*,U32,U32*,void*);
static int srv_file(const W*path,const void*data,U32 bytes){H f;U32 n=0;int r;f=CreateFileW(path,0x40000000u,0,0,2,0x80,0);if(f==(H)0xffffffffu)return 0;r=WriteFile(f,data,bytes,&n,0)&&n==bytes&&FlushFileBuffers(f);return CloseHandle(f)&&r;}
static U32 srv_value(H c,U32 field){return (U32)SendMessageW(c,0x8401,field,0);}
static int srv_wait(H c,U32 field,U32 expected,U32 timeout){U32 at=GetTickCount();while(GetTickCount()-at<timeout){if(srv_value(c,field)==expected)return 1;Sleep(25);}return 0;}
static int srv_child_end(void){U32 marker=1,code=259;int r=1;srv_file(L("\\DiskB\\service-backend-release.bin"),&marker,4);if(child_process[0]){if(WaitForSingleObject((H)child_process[0],15000)!=0||!GetExitCodeProcess((H)child_process[0],&code)||code)r=0;if(!CloseHandle((H)child_process[0]))r=0;child_process[0]=0;}if(child_process[1]){if(!CloseHandle((H)child_process[1]))r=0;child_process[1]=0;}return r;}
static int srv_end(void){U32 start=GetTickCount(),result=99;int r=srv_child_end();cp_ce_service_worker_stop(&resident);if(resident.thread){while(cp_ce_service_worker_join(&resident,&result)==CP_APP_BUSY&&GetTickCount()-start<18000)Sleep(20);if(resident.thread||result)r=0;}return r;}
static int srv_probe(H app,H controller){U32 at;H f;U32 child[16],n=0;
 pen_tap(app,(448u<<16)|400u);Sleep(150);pen_tap(app,(273u<<16)|585u);if(!srv_wait(controller,17,20,2000)||!srv_wait(controller,240,0,2000)||srv_value(controller,241))return 0;service_results[3]=1;
 if(cp_ce_service_worker_start(&resident,71,1,0))return 0;at=GetTickCount();while(!resident.started&&GetTickCount()-at<5000)Sleep(20);if(!resident.started)return 0;service_results[2]=1;
 if(!srv_wait(controller,241,1,5000))return 0;service_results[4]=1;
 pen_tap(app,(330u<<16)|210u);at=GetTickCount();while(!srv_value(controller,244)&&GetTickCount()-at<5000)Sleep(20);if(!srv_value(controller,244))return 0;service_results[5]=1;
 if(!CreateProcessW(L("\\DiskB\\CeServiceBackendProbe.exe"),0,0,0,0,0,0,0,0,child_process))return 0;service_results[6]=1;
 if(!srv_wait(controller,243,4,6000)||srv_value(controller,245)!=1)return 0;service_results[7]=1;Sleep(1200);
 if(!srv_child_end())return 0;service_results[8]=1;
 if(!srv_wait(controller,243,1,5000)||!srv_value(controller,241)||srv_value(controller,245)!=1)return 0;service_results[9]=1;
 pen_tap(app,(330u<<16)|210u);at=GetTickCount();while(!srv_value(controller,244)&&GetTickCount()-at<5000)Sleep(20);if(!srv_value(controller,244))return 0;pen_tap(app,(330u<<16)|585u);if(!srv_wait(controller,244,0,5000))return 0;service_results[10]=1;
 if(!srv_end())return 0;service_results[11]=1;if(!srv_wait(controller,241,0,5000))return 0;service_results[12]=1;
 f=CreateFileW(L("\\DiskB\\service-child-info.bin"),0x80000000u,1,0,3,0,0);if(f==(H)0xffffffffu)return 0;if(!ReadFile(f,child,sizeof child,&n,0)||n!=sizeof child||!CloseHandle(f)||child[0]!=0x43425a41||child[1]!=1)return 0;for(n=2;n<10;n++)if(child[n]!=1)return 0;service_results[13]=1;
 pen_tap(app,(448u<<16)|96u);return 1;
}
