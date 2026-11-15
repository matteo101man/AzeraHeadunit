/* Actual GMarket GDI capture from the parent probe, never UI state injection. */
#include "yuv-rgb565.c"
#include "ce-video-surface.c"
static U32 main_ui_record[32];static CP_CE_VIDEO_SURFACE main_capture,main_page;
static void main_ui_name(W*out,const W*prefix,U32 e,U32 frame){while(*prefix)*out++=*prefix++;*out++=(W)('0'+e);if(frame){*out++='-';*out++=(W)('0'+frame);}*out++='.';*out++='b';*out++='i';*out++='n';*out=0;}
static int main_ui_video(U32 e){U32 i,at,seq;W path[100];H dc;for(i=0;i<32;i++)main_ui_record[i]=0;main_ui_record[0]=0x554d5a41;main_ui_record[1]=1;main_ui_record[2]=e;
 if(cp_ce_video_open(&main_capture,ui_app,600,360)||cp_ce_video_open(&main_page,ui_app,800,480))return 0;
 for(i=1;i<=6;i++){seq=(e-1)*6+i;at=GetTickCount();while(GetTickCount()-at<20000){if(ui_value(252)==seq&&ui_value(251)==1)break;Sleep(10);}if(ui_value(252)!=seq||ui_value(251)!=1)return 0;
  dc=GetDC(ui_app);if(!dc)return 0;if(!BitBlt(main_capture.memory,0,0,600,360,dc,100,60,0x00cc0020)||!BitBlt(main_page.memory,0,0,800,480,dc,0,0,0x00cc0020)){ReleaseDC(ui_app,dc);return 0;}if(!ReleaseDC(ui_app,dc))return 0;
  main_ui_name(path,L("\\DiskB\\usb-main-ui-"),e,i);if(!write(path,main_capture.pixels,432000))return 0;main_ui_record[4]++;if(i==1)main_ui_record[5]=seq;main_ui_record[6]=seq;main_ui_record[7]=ui_value(254);main_ui_record[8]=ui_value(251);main_ui_record[9]=ui_value(255);
  if(i==6){main_ui_name(path,L("\\DiskB\\usb-main-page-"),e,0);if(!write(path,main_page.pixels,768000))return 0;main_ui_record[11]=1;}
  main_ui_name(path,L("\\DiskB\\usb-main-ack-"),e,i);if(!write(path,&seq,4))return 0;
 }
 main_ui_record[3]=1;if(e<3){if(!ui_wait(251,0,6000))return 0;main_ui_record[10]=1;}
 for(i=0;i<100;i++){if(!cp_ce_video_close(&main_capture))break;Sleep(2);}for(i=0;i<100;i++){if(!cp_ce_video_close(&main_page))break;Sleep(2);}main_ui_record[12]=!main_capture.bitmap&&!main_capture.memory&&!main_capture.dc&&!main_capture.pixels&&!main_page.bitmap&&!main_page.memory&&!main_page.dc&&!main_page.pixels;
 return main_ui_record[12];
}
static int main_ui_detached(U32 e){W path[100];if(!ui_wait(251,0,5000))return 0;main_ui_record[13]=1;if(!ui_wait(256,1,5000))return 0;main_ui_record[14]=1;main_ui_name(path,L("\\DiskB\\usb-main-ui-state-"),e,0);return write(path,main_ui_record,sizeof main_ui_record);}
