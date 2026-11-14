/* Private controller for the actual standalone UI. Pair is sent only by pen. */
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern H FindWindowW(const W*,const W*);extern int SendMessageW(H,U32,U32,U32);
extern int SetForegroundWindow(H);extern H GetForegroundWindow(void);extern int GetExitCodeProcess(H,U32*);
static H ui_app,ui_controller;static U32 ui_process[4],ui_results[32]={0x55505a41,1};
static U32 ui_value(U32 field){return (U32)SendMessageW(ui_controller,0x8401,field,0);}
static int ui_wait(U32 field,U32 expected,U32 timeout){U32 start=GetTickCount();while(GetTickCount()-start<timeout){if(ui_value(field)==expected)return 1;Sleep(25);}return 0;}
static int ui_tap(U32 x,U32 y){U32 start=GetTickCount();while(GetForegroundWindow()!=ui_app&&GetTickCount()-start<2000){SetForegroundWindow(ui_app);Sleep(40);}if(GetForegroundWindow()!=ui_app)return 0;SendMessageW(ui_app,0x201,1,(y<<16)|x);SendMessageW(ui_app,0x202,0,(y<<16)|x);return 1;}
static int ui_start(void){U32 start;if(!CreateProcessW(L("\\DiskB\\GMarket.exe"),0,0,0,0,0,0,0,0,ui_process))return 0;ui_results[2]=1;
 start=GetTickCount();while(GetTickCount()-start<15000){ui_app=FindWindowW(L("AzeraMenuAppWindow"),0);ui_controller=FindWindowW(L("GMarketController-v1"),0);if(ui_app&&ui_controller)break;Sleep(50);}if(!ui_app||!ui_controller)return 0;ui_results[3]=1;
 if(!ui_tap(400,448)||!ui_wait(17,2,3000)||!ui_tap(585,273)||!ui_wait(17,20,3000))return 0;ui_results[4]=1;
 if(!ui_wait(240,0,3000)||ui_value(241))return 0;ui_results[5]=1;return 1;
}
static int ui_pair(void){U32 start;if(!ui_bad_command())return 0;ui_results[7]=1;
 if(!ui_wait(241,1,5000)||!ui_tap(400,330)||!ui_wait(240,0,5000)||ui_value(249)!=72)return 0;ui_results[6]=1;
 if(!ui_tap(210,330))return 0;start=GetTickCount();while(GetTickCount()-start<8000){U32 state=ui_value(243);if(!ui_value(240)&&!ui_value(242)&&!ui_value(246)&&(ui_value(244)||state==2||state==3||state==4)){ui_results[8]=1;return 1;}Sleep(25);}return 0;
}
static int ui_verified(U32 epoch){W path[80];U32 data[3]={0x56555a41,1,epoch};if(!ui_wait(249,71+epoch,12000)||!ui_wait(243,4,12000)||ui_value(245)!=1||!ui_value(241))return 0;
 /* Let the state-changing timer paint its new status targets before contact. */
 ui_results[8+epoch]=1;Sleep(500);if(!ui_tap(365,180))return 0;Sleep(1200);if(!ui_tap(10,10)||!ui_tap(435,180))return 0;Sleep(1200);if(!ui_tap(10,10))return 0;Sleep(1500);name(path,L("\\DiskB\\ui-phone-release-"),epoch);return write(path,data,sizeof data);
}
static int ui_disconnected(U32 epoch){if(!ui_wait(241,0,5000))return 0;ui_results[11+epoch]=1;return 1;}
static int ui_stop(void){U32 code=259;int ok=1;if(ui_app){SendMessageW(ui_app,0x10,0,0);ui_app=0;}
 if(ui_process[0]){if(WaitForSingleObject((H)ui_process[0],6000)!=0||!GetExitCodeProcess((H)ui_process[0],&code)||code)ok=0;if(!CloseHandle((H)ui_process[0]))ok=0;else ui_process[0]=0;}
 if(ui_process[1]){if(!CloseHandle((H)ui_process[1]))ok=0;else ui_process[1]=0;}ui_results[15]=ok;write(L("\\DiskB\\ui-receiver-info.bin"),ui_results,sizeof ui_results);return ok;
}
