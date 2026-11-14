#include "speech-services.h"
static void gm_services_zero(void*p,GM_U32 n){GM_U8*b=p;while(n--)*b++=0;}
void gm_speech_services_init(GM_SPEECH_SERVICES*s){if(s)gm_services_zero(s,sizeof *s);}
static GM_U32 gm_services_error(GM_SPEECH_SERVICES*s,GM_U32 e,GM_U32 unknown){if(s){s->error=e?e:13;if(!s->cause_error)s->cause_error=s->error;if(unknown)s->unknown=1;}return 1;}
static int gm_services_key(const char*p,char*out){GM_U32 i=0,start=0;
 if(!p||(*p!='/'&&*p!='\\'))return 0;
 while(i<GM_SERVICE_KEY-1&&p[i]){
  char c=p[i];if(c<32||c>=127||c==':'||c=='*'||c=='?'||c=='"'||c=='<'||c=='>'||c=='|')return 0;
  if(c=='/'||c=='\\'){
   if((i-start==1&&p[start]=='.')||(i-start==2&&p[start]=='.'&&p[start+1]=='.'))return 0;
   start=i+1;
  }out[i++]=c;
 }
 if(p[i]||i==start||(i-start==1&&p[start]=='.')||(i-start==2&&p[start]=='.'&&p[start+1]=='.'))return 0;
 out[i]=0;return 1;
}
static int gm_services_same(const char*a,const char*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
GM_U32 gm_speech_services_begin(GM_SPEECH_SERVICES*s,GM_SPEECH_ASSETS*a,const GM_SPEECH_SERVICE_API*api){GM_U32 i;
 if(!s||!a||!api)return GM_INVALID;if(s->ready||s->pending||s->write_data||s->read_data||s->unknown)return GM_BUSY;
 if(a->phase!=GM_ASSETS_READY||!api->allocate||!api->release||!api->profile||!api->cache_load||!api->cache_store)return GM_UNAVAILABLE;
 s->api=*api;s->assets=a;s->error=s->cause_error=0;
 for(i=0;i<2;i++){s->profile[i]=a->items[i+4].data;s->profile_bytes[i]=a->items[i+4].bytes;s->profile_owned[i]=0;}
 s->ready=1;return GM_OK;
}
static GM_U32 gm_service_save(GM_SPEECH_SERVICES*s,GM_U32 slot,GM_U32 reset,const void*p,GM_U32 n){GM_U32 i,base,e;GM_U8*b;
 if(!s||!s->ready||s->unknown)return 1;if(!n)return 0;
 if(!p||n>GM_SERVICE_LIMIT||s->pending)return gm_services_error(s,13,0);
 base=reset?0:s->profile_bytes[slot];if(base>GM_SERVICE_LIMIT-n||(base&&!s->profile[slot]))return gm_services_error(s,223,0);
 b=s->api.allocate(base+n);if(!b)return gm_services_error(s,8,0);
 for(i=0;i<base;i++)b[i]=((const GM_U8*)s->profile[slot])[i];for(i=0;i<n;i++)b[base+i]=((const GM_U8*)p)[i];
 s->pending=b;s->pending_bytes=base+n;s->pending_slot=slot;
 e=s->api.profile(slot,b,base+n);
 if(e!=GM_OK)return gm_services_error(s,e,e==GM_UNKNOWN);
 if(s->profile_owned[slot]){e=s->api.release((void*)s->profile[slot]);if(e!=GM_OK)return gm_services_error(s,e,1);}
 s->profile[slot]=b;s->profile_bytes[slot]=base+n;s->profile_owned[slot]=1;s->pending=0;s->pending_bytes=0;s->error=0;return 0;
}
GM_U32 gm_service_dsm(void*ctx,GM_U32 event,GM_U32 reset,const void*p,GM_U32 n){(void)event;return gm_service_save(ctx,1,reset,p,n);}
GM_U32 gm_service_profile(void*ctx,GM_U32 event,GM_U32 reset,const void*p,GM_U32 n){(void)event;return gm_service_save(ctx,0,reset,p,n);}
GM_U32 gm_service_cache_get(void*ctx,const char*key,void**out){GM_SPEECH_SERVICES*s=ctx;char local[GM_SERVICE_KEY];void*p=0;GM_U32 n=0,e;
 if(!s||!out||!s->ready||s->unknown)return 1;
 if(!gm_services_key(key,local))return gm_services_error(s,13,0);
 if(s->read_data||s->read_borrowed)return gm_services_error(s,170,0);
 e=s->api.cache_load(local,&p,&n);
 if(e==GM_UNAVAILABLE&&!p&&!n){*out=0;return 0;}
 if(e!=GM_OK||!p||!n||n>GM_SERVICE_LIMIT){s->read_data=p;s->read_bytes=n;return gm_services_error(s,e?e:13,e==GM_UNKNOWN);}
 s->read_data=p;s->read_bytes=n;s->read_borrowed=1;
 {GM_U32 i;for(i=0;local[i];i++)s->read_key[i]=local[i];s->read_key[i]=0;}
 *out=p;return 0;
}
GM_U32 gm_service_cache_put(void*ctx,const char*key,GM_U32 total,GM_U32 first,GM_U32 n,const void*p){GM_SPEECH_SERVICES*s=ctx;char local[GM_SERVICE_KEY];GM_U32 i,e;
 if(!s||!s->ready||s->unknown)return 1;
 if(!gm_services_key(key,local)||!p||!n||!total||total>GM_SERVICE_LIMIT||n>total)return gm_services_error(s,13,0);
 if(first){
  if(s->write_data)return gm_services_error(s,170,0);
  s->write_data=s->api.allocate(total);if(!s->write_data)return gm_services_error(s,8,0);
  for(i=0;local[i];i++)s->write_key[i]=local[i];s->write_key[i]=0;s->write_total=total;s->write_received=0;
 }
 if(!s->write_data||total!=s->write_total||!gm_services_same(local,s->write_key)||n>s->write_total-s->write_received)return gm_services_error(s,13,0);
 for(i=0;i<n;i++)((GM_U8*)s->write_data)[s->write_received+i]=((const GM_U8*)p)[i];s->write_received+=n;
 if(s->write_received!=s->write_total)return 0;
 e=s->api.cache_store(s->write_key,s->write_data,s->write_total);if(e!=GM_OK)return gm_services_error(s,e,e==GM_UNKNOWN);
 e=s->api.release(s->write_data);if(e!=GM_OK)return gm_services_error(s,e,1);
 s->write_data=0;s->write_total=s->write_received=0;s->error=0;return 0;
}
GM_U32 gm_service_cache_release(void*ctx){GM_SPEECH_SERVICES*s=ctx;GM_U32 e;
 if(!s||!s->ready||s->unknown)return 1;if(!s->read_data)return 0;
 e=s->api.release(s->read_data);if(e!=GM_OK)return gm_services_error(s,e,1);
 s->read_data=0;s->read_bytes=s->read_borrowed=0;return 0;
}
GM_U32 gm_speech_services_table(GM_SPEECH_SERVICES*s,GM_U32*p){if(!s||!p)return GM_INVALID;if(!s->ready||s->unknown)return GM_UNAVAILABLE;
 p[0]=28;p[1]=(GM_U32)s;p[2]=(GM_U32)gm_service_dsm;p[3]=(GM_U32)gm_service_profile;p[4]=(GM_U32)gm_service_cache_get;p[5]=(GM_U32)gm_service_cache_put;p[6]=(GM_U32)gm_service_cache_release;return GM_OK;
}
GM_U32 gm_speech_services_clear(GM_SPEECH_SERVICES*s){GM_U32 i,e;
 if(!s)return GM_INVALID;if(s->unknown)return GM_UNKNOWN;
 if(s->read_borrowed||(s->assets&&s->assets->pinned))return GM_BUSY;
 if(s->pending){e=s->api.release(s->pending);if(e!=GM_OK)return gm_services_error(s,e,1),GM_UNKNOWN;s->pending=0;}
 if(s->write_data){e=s->api.release(s->write_data);if(e!=GM_OK)return gm_services_error(s,e,1),GM_UNKNOWN;s->write_data=0;}
 if(s->read_data){e=s->api.release(s->read_data);if(e!=GM_OK)return gm_services_error(s,e,1),GM_UNKNOWN;s->read_data=0;}
 for(i=0;i<2;i++)if(s->profile_owned[i]){e=s->api.release((void*)s->profile[i]);if(e!=GM_OK)return gm_services_error(s,e,1),GM_UNKNOWN;s->profile_owned[i]=0;}
 s->ready=0;s->assets=0;s->pending_bytes=s->write_total=s->write_received=s->read_bytes=0;
 for(i=0;i<2;i++){s->profile[i]=0;s->profile_bytes[i]=0;}s->error=0;return GM_OK;
}
