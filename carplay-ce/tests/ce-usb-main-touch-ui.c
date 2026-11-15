/* Drive the actual GMarket WndProc and await independent phone acknowledgements. */
static U32 main_pen_record[32];
static int main_pen_wait(U32 e,U32 ordinal){W path[100];U32 at=GetTickCount();main_ui_name(path,L("\\DiskB\\usb-touch-phone-ack-"),e,ordinal);while(GetTickCount()-at<12000){if(GetFileAttributesW(path)!=0xffffffffu){main_pen_record[4]++;return 1;}Sleep(10);}return 0;}
static int main_pen_message(U32 m,U32 w,U32 x,U32 y){return SendMessageW(ui_app,m,w,x|(y<<16))==0;}
static int main_pen_stage(U32 e,U32 frame){U32 i;if(frame==1){for(i=0;i<32;i++)main_pen_record[i]=0;main_pen_record[0]=0x55545a41;main_pen_record[1]=1;main_pen_record[2]=e;if(!ui_wait(258,1,6000))return 0;main_pen_record[3]=1;main_pen_record[5]=ui_value(261);
  if(!main_pen_message(0x201,1,150,100)||!main_pen_wait(e,1)||!main_pen_message(0x200,1,450,250)||!main_pen_wait(e,2))return 0;}
 if(frame==2){if(!main_pen_message(0x200,1,790,470)||!main_pen_wait(e,3))return 0;}
 if(frame==3){if(!main_pen_message(0x202,0,400,448)||!main_pen_wait(e,4)||ui_value(262)||ui_value(17)!=20)return 0;main_pen_record[6]=1;}
 if(frame==4){if(!main_pen_message(0x201,1,300,180)||!main_pen_wait(e,5))return 0;}
 if(frame==5){SendMessageW(ui_app,8,0,0);if(!main_pen_wait(e,6)||ui_value(262))return 0;main_pen_record[7]=1;}
 if(frame==6&&e==3){if(!main_pen_message(0x201,1,350,200)||!main_pen_wait(e,7)||!ui_value(262))return 0;main_pen_record[8]=1;}
 return 1;
}
static int main_pen_detached(U32 e){W path[100];if(!ui_wait(258,0,5000)||!ui_wait(263,1,5000)||ui_value(262))return 0;main_pen_record[9]=1;main_ui_name(path,L("\\DiskB\\usb-touch-ui-state-"),e,0);return write(path,main_pen_record,sizeof main_pen_record);}
