/* Native input fixture: inspect raw IPC, not an encrypted/HID phone backend. */
#include "projection-input.c"
extern U32 SuspendThread(H);extern U32 ResumeThread(H);
static H touch_ui_thread,touch_mutex,touch_mapping;static CP_PROJECTION_INPUT_SHARED*touch_view;
static U32 touch_info[32]={0x54495a41,1},touch_events[64*6],touch_cancel_seen,touch_count;
static void touch_ui_beat(void){U32 now=GetTickCount(),i;CP_PROJECTION_INPUT_EVENT e;if(!touch_view||WaitForSingleObject(touch_mutex,0)!=0)return;
 touch_view->heartbeat=now;
 if(touch_view->client&&now-touch_view->client_heartbeat>=1000){if(!cp_projection_input_cancel(touch_view,900,71,1,touch_view->client,1,now))touch_info[16]++;}
 if(touch_view->cancel_serial!=touch_cancel_seen){touch_cancel_seen=touch_view->cancel_serial;touch_info[12]++;}
 while(touch_view->read<touch_view->write&&touch_count<64){i=touch_view->read%16;e=touch_view->events[i];touch_events[touch_count*6]=e.sequence;touch_events[touch_count*6+1]=e.client;touch_events[touch_count*6+2]=e.kind;touch_events[touch_count*6+3]=e.x;touch_events[touch_count*6+4]=e.y;touch_events[touch_count*6+5]=e.at;touch_count++;touch_view->events[i]=(CP_PROJECTION_INPUT_EVENT){0};touch_view->read++;touch_view->last_sequence=e.sequence;touch_view->last_result=0;}
 ReleaseMutex(touch_mutex);
}
static int touch_input_begin(void){touch_mutex=CreateMutexW(0,0,CP_PROJECTION_INPUT_LOCK);if(!touch_mutex)return 0;touch_mapping=CreateFileMappingW((H)0xffffffffu,0,4,0,480,CP_PROJECTION_INPUT_MAP);if(!touch_mapping)return 0;touch_view=MapViewOfFile(touch_mapping,2,0,0,480);if(!touch_view||WaitForSingleObject(touch_mutex,0)!=0)return 0;
 touch_view->magic=CP_PROJECTION_INPUT_MAGIC;touch_view->version=1;touch_view->bytes=480;touch_view->session=900;touch_view->epoch=71;touch_view->revision=1;touch_view->heartbeat=GetTickCount();touch_view->ready=1;touch_view->width=800;touch_view->height=480;touch_view->left=100;touch_view->top=60;touch_view->view_width=600;touch_view->view_height=360;ReleaseMutex(touch_mutex);touch_info[2]=1;return 1;
}
static int touch_wait_count(U32 count){U32 at=GetTickCount();while(GetTickCount()-at<5000){ui_beat();if(touch_count==count)return 1;Sleep(5);}return 0;}
static int touch_wait_cancel(U32 previous){U32 at=GetTickCount();while(GetTickCount()-at<5000){ui_beat();if(touch_info[12]>previous)return 1;Sleep(5);}return 0;}
static int touch_message(U32 m,U32 w,U32 x,U32 y){return SendMessageW(ui_window,m,w,x|(y<<16))==0;}
static int touch_down(U32 x,U32 y,U32 count){return ui_wait(258,1,5000)&&touch_message(0x201,1,x,y)&&touch_wait_count(count)&&ui_get(262)==1;}
static int touch_ui_cases(U32 frame){U32 at,cancel,old[6],i;
 if(frame==1){if(!touch_down(150,100,1))return 0;touch_info[3]=ui_get(261);
  if(!touch_message(0x200,1,450,250)||!touch_wait_count(2)||!touch_message(0x200,1,790,470)||!touch_wait_count(3)||!touch_message(0x202,0,400,448)||!touch_wait_count(4)||ui_get(262)||ui_get(17)!=20)return 0;touch_info[4]=1;}
 if(frame==2){if(!touch_down(200,120,5))return 0;cancel=touch_info[12];SendMessageW(ui_window,8,0,0);if(!touch_wait_cancel(cancel)||ui_get(262))return 0;touch_info[5]=1;}
 if(frame==3){if(!touch_down(250,160,6))return 0;cancel=touch_info[12];SendMessageW(ui_window,0x1f,0,0);if(!touch_wait_cancel(cancel)||ui_get(262))return 0;touch_info[6]=1;}
 if(frame==4){if(!touch_down(300,180,7))return 0;touch_info[7]=ui_get(261);if(!touch_info[7]||touch_info[7]==touch_info[3])return 0;cancel=touch_info[12];SendMessageW(ui_window,0x215,0,0);if(!touch_wait_cancel(cancel)||ui_get(262))return 0;touch_info[8]=1;}
 if(frame==5){if(!ui_wait(258,1,5000)||WaitForSingleObject(touch_mutex,1000)!=0)return 0;touch_view->view_width=598;old[0]=touch_view->client;old[1]=touch_view->client_heartbeat;old[2]=touch_view->next_sequence;old[3]=touch_view->cancel_serial;old[4]=touch_view->read;old[5]=touch_view->write;ReleaseMutex(touch_mutex);
  if(!ui_wait(258,0,1000)||!touch_message(0x201,1,200,120)||ui_get(262)||WaitForSingleObject(touch_mutex,1000)!=0)return 0;
  i=touch_view->client==old[0]&&touch_view->client_heartbeat==old[1]&&touch_view->next_sequence==old[2]&&touch_view->cancel_serial==old[3]&&touch_view->read==old[4]&&touch_view->write==old[5];touch_view->view_width=600;ReleaseMutex(touch_mutex);if(!i)return 0;touch_info[9]=1;
  at=GetTickCount();while(GetTickCount()-at<1500){ui_beat();Sleep(5);}if(!ui_wait(258,1,5000))return 0;touch_info[10]=1;
 }
 if(frame==6){if(!touch_down(350,200,8))return 0;touch_info[11]=1;
  cancel=ui_get(264);if(SuspendThread(touch_ui_thread)!=0)return 0;at=GetTickCount();
  while(GetTickCount()-at<1500){ui_beat();if(WaitForSingleObject(touch_mutex,0)==0){i=touch_view->client==0;ReleaseMutex(touch_mutex);if(i){touch_info[21]=1;break;}}Sleep(5);}
  touch_info[22]=GetTickCount()-at;touch_info[24]=GetTickCount()-cancel;touch_info[23]=ResumeThread(touch_ui_thread)==1;
  if(!touch_info[21]||!touch_info[23]||!ui_wait(262,0,5000)||!touch_down(360,210,9))return 0;touch_info[25]=1;
 }
 return 1;
}
static void touch_input_finish(void){U32 i;touch_ui_beat();touch_info[13]=touch_count;touch_info[14]=touch_view&&!touch_view->client&&touch_view->read==touch_view->write;touch_info[15]=touch_view?touch_view->cancel_serial:0;
 if(touch_view&&WaitForSingleObject(touch_mutex,1000)==0){for(i=0;i<480;i++)((volatile uint8_t*)touch_view)[i]=0;ReleaseMutex(touch_mutex);touch_info[17]=1;}
 if(touch_view)touch_info[18]=UnmapViewOfFile(touch_view)!=0;if(touch_mapping)touch_info[19]=CloseHandle(touch_mapping)!=0;if(touch_mutex)touch_info[20]=CloseHandle(touch_mutex)!=0;
 save(NW("\\DiskB\\touch-app-events.bin"),touch_events,touch_count*24);save(NW("\\DiskB\\touch-app-info.bin"),touch_info,sizeof touch_info);
}
