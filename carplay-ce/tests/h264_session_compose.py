"""Compose the actual CE decoder/renderer with paired network/input owners."""
from projection_cross_compose import native as cross_native,peer
def native(text,production,helper):
 text=cross_native(text,production,helper)
 anchor='if(!identity_window)return 0;';assert text.count(anchor)==1;text=text.replace(anchor,anchor+'video_bind(identity_window);SetForegroundWindow(identity_window);SetWindowPos(identity_window,(CPNH)0xffffffffu,0,0,800,480,0);')
 text=text.replace('CP_TOUCH_VIEWPORT v={100,40,600,360,800,480}','CP_TOUCH_VIEWPORT v={0,0,800,480,800,480}')
 text=text.replace('0,0,0,8,8,0,0,identity_instance,0)','0x90000000u,0,0,800,480,0,0,identity_instance,0)')
 text=text.replace('static void touch_stop(void){','static void touch_stop(void){video_finish();',1)
 anchor='if(!write(path,p,n))return 0;info[20]+=n;';assert text.count(anchor)==1;text=text.replace(anchor,'if(!write(path,p,n)||!video_frame(p,n))return 0;info[20]+=n;')
 anchor='!write(NW("\\\\DiskB\\\\config.bin"),p,n))return 0;info[9]++;';assert text.count(anchor)==1;text=text.replace(anchor,'!write(NW("\\\\DiskB\\\\config.bin"),p,n)||!video_configure(p,n))return 0;info[9]++;')
 return text
