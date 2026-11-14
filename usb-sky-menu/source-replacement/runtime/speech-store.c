#include "speech-store.h"
#define GM_STORE_MAGIC 0x31535347u
#define GM_STORE_END 0x31444e45u
static GM_U32 gm_store_crc(GM_U32 c,const void*p,GM_U32 n){const GM_U8*b=p;GM_U32 i;while(n--){c^=*b++;for(i=0;i<8;i++)c=(c>>1)^(0xedb88320u&(0u-(c&1)));}return c;}
static GM_U32 gm_store_key(const char*k){GM_U32 i;if(!k||k[0]!='/')return 0;for(i=0;i<GM_STORE_KEY;i++){if(!k[i])return i;if(k[i]<32||k[i]>=127)return 0;}return 0;}
static void gm_store_copy(void*out,const void*in,GM_U32 n){GM_U8*a=out;const GM_U8*b=in;while(n--)*a++=*b++;}
void gm_speech_store_init(GM_SPEECH_STORE*s){GM_U8*p=(void*)s;GM_U32 n=sizeof *s;if(s)while(n--)*p++=0;}
GM_U32 gm_speech_store_begin(GM_SPEECH_STORE*s,const GM_SPEECH_STORE_API*a){if(!s||!a)return GM_INVALID;if(s->ready||s->handle||s->unknown)return GM_BUSY;if(!a->scan||!a->reserve||!a->open||!a->read||!a->write||!a->flush||!a->close||!a->publish||!a->allocate)return GM_UNAVAILABLE;s->api=*a;s->ready=1;return GM_OK;}
static GM_U32 gm_store_fail(GM_SPEECH_STORE*s,GM_U32 e){if(!s->error)s->error=e?e:13;if(e==GM_UNKNOWN)s->unknown=1;return e==GM_UNKNOWN?GM_UNKNOWN:GM_REJECTED;}
static GM_U32 gm_store_close(GM_SPEECH_STORE*s){GM_U32 e;if(!s->handle)return GM_OK;e=s->api.close(s->api.ctx,s->handle);if(e){s->unknown=1;return gm_store_fail(s,GM_UNKNOWN);}s->handle=0;return GM_OK;}
static GM_U32 gm_store_open(GM_SPEECH_STORE*s,const char*path,GM_U32 write){GM_U32 e=s->api.open(s->api.ctx,path,write,&s->handle);if(e){if(s->handle)return gm_store_fail(s,GM_UNKNOWN);return gm_store_fail(s,e);}if(!s->handle||s->handle==0xffffffffu)return gm_store_fail(s,GM_UNKNOWN);return GM_OK;}
static void gm_store_hex(char*p,GM_U32 n){GM_U32 i;for(i=0;i<8;i++)p[i]="0123456789ABCDEF"[(n>>(28-i*4))&15];}
static void gm_store_prefix(const char*k,GM_U32 n,char*p){GM_U32 i,h=2166136261u;for(i=0;i<n;i++)h=(h^(GM_U8)k[i])*16777619u;gm_store_hex(p,h);gm_store_hex(p+8,~gm_store_crc(0xffffffffu,k,n));p[16]='-';p[17]=0;}
static void gm_store_name(char*p,const char*base,GM_U32 gen,const char*suf){GM_U32 i,j;for(i=0;i<17;i++)p[i]=base[i];gm_store_hex(p+17,gen);i=25;for(j=0;suf[j];j++)p[i++]=suf[j];p[i]=0;}
static GM_U32 gm_store_io(GM_SPEECH_STORE*s,void*p,GM_U32 n,GM_U32 write){GM_U32 got=0,e=write?s->api.write(s->api.ctx,s->handle,p,n,&got):s->api.read(s->api.ctx,s->handle,p,n,&got);if(e||got!=n)return gm_store_fail(s,e?e:13);return GM_OK;}
static GM_U32 gm_store_emit(GM_SPEECH_STORE*s,const void*p,GM_U32 n){GM_U32 part,e;const GM_U8*b=p;while(n){part=n>sizeof s->scratch?sizeof s->scratch:n;gm_store_copy(s->scratch,b,part);e=gm_store_io(s,s->scratch,part,1);if(e)return e;b+=part;n-=part;}return GM_OK;}
/* Verify key and checksum, optionally compare exact submitted bytes or return data. */
static GM_U32 gm_store_read_record(GM_SPEECH_STORE*s,const char*path,const char*k,GM_U32 kn,const void*expected,GM_U32 expectn,void**out,GM_U32*outn){
 GM_U32 h[6],end[2],pos=0,n,i,e,crc=0xffffffffu,got=0;GM_U8*p=0;
 e=gm_store_open(s,path,0);if(e)return e;
 e=gm_store_io(s,h,sizeof h,0);if(e)goto done;
 if(h[0]!=GM_STORE_MAGIC||h[1]!=1||h[2]!=kn||!h[3]||h[3]>GM_STORE_LIMIT||h[5]!=~gm_store_crc(0xffffffffu,k,kn)||(expected&&h[3]!=expectn)){e=gm_store_fail(s,13);goto done;}
 e=gm_store_io(s,s->scratch,kn,0);if(e)goto done;
 for(i=0;i<kn;i++)if(s->scratch[i]!=(GM_U8)k[i]){e=gm_store_fail(s,13);goto done;}
 if(out){p=s->api.allocate(h[3]);if(!p){e=gm_store_fail(s,8);goto done;}*out=p;*outn=h[3];}
 while(pos<h[3]){n=h[3]-pos;if(n>sizeof s->scratch)n=sizeof s->scratch;e=gm_store_io(s,s->scratch,n,0);if(e)goto done;crc=gm_store_crc(crc,s->scratch,n);
  if(expected)for(i=0;i<n;i++)if(s->scratch[i]!=((const GM_U8*)expected)[pos+i]){e=gm_store_fail(s,13);goto done;}
  if(p)gm_store_copy(p+pos,s->scratch,n);pos+=n;
 }
 e=gm_store_io(s,end,sizeof end,0);if(e)goto done;
 if(h[4]!=~crc||end[0]!=GM_STORE_END||end[1]!=~crc){e=gm_store_fail(s,13);goto done;}
 e=s->api.read(s->api.ctx,s->handle,s->scratch,1,&got);if(e||got)e=gm_store_fail(s,e?e:13);
done:if(gm_store_close(s)!=GM_OK)e=GM_UNKNOWN;return e;
}
GM_U32 gm_speech_store_save(GM_SPEECH_STORE*s,const char*k,const void*p,GM_U32 bytes){GM_U32 kn,last=0,any=0,e,h[6],end[2];char base[18];
 if(!s||!p||!bytes||bytes>GM_STORE_LIMIT||!(kn=gm_store_key(k)))return GM_INVALID;
 if(!s->ready)return GM_UNAVAILABLE;if(s->unknown)return GM_UNKNOWN;if(s->busy||s->handle)return GM_BUSY;
 s->busy=1;s->error=0;gm_store_prefix(k,kn,base);e=s->api.scan(s->api.ctx,base,&last,&any);if(e){e=gm_store_fail(s,e);goto done;}
 /* Validate the latest committed key before adding another revision. */
 if(last){gm_store_name(s->final,base,last,".bin");e=gm_store_read_record(s,s->final,k,kn,0,0,0,0);if(e)goto done;}
 if(any==0xffffffffu||last>any){e=gm_store_fail(s,223);goto done;}s->generation=any+1;
 e=s->api.reserve(s->api.ctx,bytes+kn+32);if(e){e=gm_store_fail(s,e);goto done;}
 gm_store_name(s->stage,base,s->generation,".stage");gm_store_name(s->final,base,s->generation,".bin");
 h[0]=GM_STORE_MAGIC;h[1]=1;h[2]=kn;h[3]=bytes;h[4]=~gm_store_crc(0xffffffffu,p,bytes);h[5]=~gm_store_crc(0xffffffffu,k,kn);end[0]=GM_STORE_END;end[1]=h[4];
 e=gm_store_open(s,s->stage,1);if(e)goto done;
 e=gm_store_emit(s,h,sizeof h);if(!e)e=gm_store_emit(s,k,kn);if(!e)e=gm_store_emit(s,p,bytes);if(!e)e=gm_store_emit(s,end,sizeof end);
 if(!e){GM_U32 f=s->api.flush(s->api.ctx,s->handle);if(f)e=gm_store_fail(s,f);}
 if(gm_store_close(s)!=GM_OK)e=GM_UNKNOWN;if(e)goto done;
 e=gm_store_read_record(s,s->stage,k,kn,p,bytes,0,0);if(e)goto done;
 e=s->api.publish(s->api.ctx,s->stage,s->final);if(e){e=gm_store_fail(s,GM_UNKNOWN);goto done;}
 e=gm_store_read_record(s,s->final,k,kn,p,bytes,0,0);if(e)e=gm_store_fail(s,GM_UNKNOWN);
done:s->busy=0;return e;
}
GM_U32 gm_speech_store_load(GM_SPEECH_STORE*s,const char*k,void**out,GM_U32*n){GM_U32 kn,last=0,any=0,e;char base[18];
 if(!s||!out||!n||*out||!(kn=gm_store_key(k)))return GM_INVALID;if(!s->ready)return GM_UNAVAILABLE;if(s->unknown)return GM_UNKNOWN;if(s->busy||s->handle)return GM_BUSY;
 s->busy=1;s->error=0;gm_store_prefix(k,kn,base);e=s->api.scan(s->api.ctx,base,&last,&any);if(e)e=gm_store_fail(s,e);
 else if(!last){*n=0;e=GM_UNAVAILABLE;}else{gm_store_name(s->final,base,last,".bin");e=gm_store_read_record(s,s->final,k,kn,0,0,out,n);}
 s->busy=0;return e;
}
