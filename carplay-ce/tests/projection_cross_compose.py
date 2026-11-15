"""Separate UI process plus lease-release report on the real encrypted event stream."""
from touch_native_compose import native as touch_native
from event_service_native_compose import peer as event_peer
def native(text,production,helper):
 text=touch_native(text,production,helper)
 anchor='if(!service_started)return 1;';assert text.count(anchor)==1;text=text.replace(anchor,anchor+'if(event_service.active&&!touch_tick())return 0;')
 text=text.replace('event_service.committed==3&&event_service.inflight==1','event_service.committed==4&&event_service.inflight==2')
 return text
def peer(text):
 text=event_peer(text)
 anchor="assert event_plain()==(share/'service-command-3.expected').read_bytes()";assert text.count(anchor)==1
 return text.replace(anchor,anchor+"\n  assert event_plain()==(share/'service-command-4.expected').read_bytes()")
