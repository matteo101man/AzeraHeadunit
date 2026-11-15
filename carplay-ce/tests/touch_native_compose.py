"""CE HWND touch injection around the same production event service."""
from event_service_native_compose import native as service_native,peer
def native(text,production,helper):
 # The runner supplies the extra production module and window helper separately.
 text=service_native(text,production,helper)
 text=text.replace('service_started=service_record[2]=1;','if(!touch_start(&event_service))return 0;service_started=service_record[2]=1;',1)
 old='cp_event_service_hid(&event_service,0x2a2a2a2a,hid,sizeof hid,GetTickCount(),&seq)';assert text.count(old)==1;text=text.replace(old,'touch_send(0,&seq)')
 text=text.replace('cp_event_service_night(&event_service,0,GetTickCount(),&seq)','touch_send(1,&seq)',1).replace('cp_event_service_night(&event_service,1,GetTickCount(),&seq)','touch_send(2,&seq)',1)
 text=text.replace('static void service_finish(void){','static void service_finish(void){touch_stop();',1)
 return text
