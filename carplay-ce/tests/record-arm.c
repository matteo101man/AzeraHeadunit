/* @SESSION_FIXTURE@ */
static CP_CHANNEL_MEDIA fault_media;uint32_t record_fault;
static uint32_t fault_record(void*u,uint32_t e,const uint8_t*p,uint32_t n,uint32_t now,const uint8_t**out,uint32_t*bytes,uint32_t*cookie){(void)u;(void)e;(void)p;(void)n;(void)now;*out=0;*bytes=0;*cookie=record_fault==1?0:1;if(record_fault==2)*bytes=1;return 200;}
uint32_t Run(uint32_t op){switch(op){
 case 60:return cp_session_setup_recorded(&session);
 case 61:session.next_token=0xffffffffu;return 0;
 case 62:session.timing.committed=0;return 0;
 case 63:session.event.committed=0;return 0;
 case 64:channel.encrypted=0;return 0;
 case 65:lease=2;return 0;
 case 66:fault_media=*channel.media;fault_media.record=fault_record;channel.media=&fault_media;return 0;
 case 67:channel.input_closed=1;return 0;
 }return SessionRun(op);}
