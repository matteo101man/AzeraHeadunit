/* Host test: E0/95 reverse decoding (runtime/ucomh-media.c) feeding the rear
 * camera policy (ui/rear-camera-policy.h). Build: zig cc -target x86_64-windows-gnu. */
#include <stdio.h>
#include "../runtime/ucomh-media.c"
#include "../ui/rear-camera-policy.h"
void gm_boot_detach(GM_BOOT*b){(void)b;}            /* boot/status gates are not under test here */
void gm_init_detach(GM_STATUS_INIT*s){(void)s;}
static int bad,n;
static void ok(const char*name,int c){n++;if(!c){printf("FAIL %s\n",name);bad++;}}
static void car_info(GM_UCOMH_MEDIA*m,unsigned char b0){unsigned char p[5]={0xe0,3,0x95,b0,0};gm_um_receive(m,p,5,0);}
int main(void){GM_UCOMH_MEDIA m;GM_CAM_POLICY c={0};int a,i;
 gm_um_reset(&m);gm_um_attach(&m,1,2,0);
 car_info(&m,0x00);ok("E0/95 without reverse decodes 0",m.reverse_valid&&m.reverse==0);
 car_info(&m,0x04);ok("bit 2 means reverse",m.reverse==1);
 car_info(&m,0xfb);ok("other bits do not mean reverse",m.reverse==0);
 car_info(&m,0xff);ok("all bits set includes reverse",m.reverse==1);
 { unsigned char shortp[4]={0xe0,2,0x95,4};unsigned r0=m.reverse_changes;car_info(&m,0x04);gm_um_receive(&m,shortp,4,0);ok("short E0/95 ignored",m.reverse_changes==r0);}
 for(i=0;i<256;i++){car_info(&m,(unsigned char)i);ok("every first byte decodes bit 2",m.reverse==(unsigned)((i>>2)&1));}
 a=gm_cam_step(&c,0,1,1,0);ok("nothing before Media is ready",a==0&&!c.showing);
 a=gm_cam_step(&c,1,0,0,10);ok("DLL loaded as soon as Media is ready",a==GM_CAM_DO_LOAD);
 a=gm_cam_step(&c,1,1,0,20);ok("no camera in drive",a==0);
 a=gm_cam_step(&c,1,1,1,30);ok("reverse shows the camera once",a==GM_CAM_DO_SHOW&&c.showing);
 a=gm_cam_step(&c,1,1,1,40);ok("repeated reverse reports do not re-show",a==0);
 a=gm_cam_step(&c,1,1,0,50);ok("leaving reverse hides it",a==GM_CAM_DO_HIDE&&!c.showing);
 gm_cam_step(&c,1,1,1,60);a=gm_cam_step(&c,0,1,1,70);ok("lost Media link hides the camera",a==GM_CAM_DO_HIDE&&!c.showing);
 { GM_CAM_POLICY f={0};a=gm_cam_step(&f,1,1,1,100);ok("first poll can load and show together",a==(GM_CAM_DO_LOAD|GM_CAM_DO_SHOW));
   gm_cam_failed(&f,100);ok("failed load never leaves it showing",!f.showing);
   a=gm_cam_step(&f,1,1,1,5000);ok("no retry before 30 s",a==0);
   a=gm_cam_step(&f,1,1,1,30100);ok("retry after 30 s",a&GM_CAM_DO_LOAD);}
 printf("%d checks, %d failures\n",n,bad);return bad?1:0;}
