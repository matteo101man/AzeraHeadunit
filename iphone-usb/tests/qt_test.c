/* Host test of core/qt.h against real quicktime_video_hack packet captures. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../core/qt.h"
static uint8_t *load(const char *name,unsigned *n){
    char path[512];FILE *f;long size;uint8_t *b;
    snprintf(path,sizeof(path),"%s/%s",getenv("QVH_FIXTURES")?getenv("QVH_FIXTURES"):"iphone-usb/tests/fixtures/qvh",name);
    f=fopen(path,"rb");assert(f);fseek(f,0,SEEK_END);size=ftell(f);fseek(f,0,SEEK_SET);
    b=malloc((size_t)size+4);assert(b&&fread(b+4,1,(size_t)size,f)==(size_t)size);fclose(f);
    /* Some upstream captures omit the leading length word; restore the USB framing. */
    if(ip_le32(b+4)==(uint32_t)size){memmove(b,b+4,(size_t)size);*n=(unsigned)size;}
    else{qt_w32(b,(uint32_t)size+4);*n=(unsigned)size+4;}
    return b;
}
static uint8_t out[4096];static unsigned lens[QT_OUT_MAX];
static int handle(QTSession *s,const char *name,uint32_t now){unsigned n;uint8_t *m=load(name,&n);int k=qt_handle(s,m,n,now,out,lens);free(m);return k;}
static void same(const char *name,const uint8_t *p,unsigned n){unsigned e;uint8_t *x=load(name,&e);assert(e==n&&!memcmp(x,p,n));free(x);}
int main(void){
    QTSession s;unsigned n,i,at;uint8_t buf[512],*m;
    assert(qt_double(1920)==0x409e000000000000ull&&qt_double(1200)==0x4092c00000000000ull&&qt_double(1)==0x3ff0000000000000ull);
    assert(qt_double(800)==0x4089000000000000ull&&qt_double(480)==0x407e000000000000ull);
    n=qt_hpd1(buf,1920,1200);same("asyn-hpd1",buf,n);
    n=qt_hpa1(buf,0x00000001145392f0ull);same("asyn-hpa1",buf,n);
    n=qt_asyn(buf,0x0000000102c16ca0ull,QT_NEED);same("asyn-need",buf,n);
    ip_zero(&s,sizeof(s));s.display_w=1920;s.display_h=1200;
    /* PING is echoed. */
    qt_ping(buf);assert(qt_handle(&s,buf,16,0,out,lens)==1&&lens[0]==16&&!memcmp(out,buf,16));buf[0]=15;assert(qt_handle(&s,buf,16,0,out,lens)==-1);
    /* CWPA: HPD1, HPD1, RPLY(device clock + 1000), HPA1(device clock). */
    assert(handle(&s,"cwpa-request1",0)==4&&s.have_audio&&s.audio_clock==0x1135a74e0ull);
    assert(lens[0]==219&&lens[1]==219&&lens[2]==28&&lens[3]==337);same("asyn-hpd1",out,219);same("asyn-hpd1",out+219,219);
    assert(ip_le32(out+442)==QT_RPLY&&qt_le64(out+446)==0x113573de0ull&&qt_le64(out+458)==0x1135a74e0ull+1000);
    assert(qt_le64(out+474)==0x1135a74e0ull&&ip_le32(out+482)==QT_HPA1);
    /* AFMT reply is byte-identical to QVH's. */
    assert(handle(&s,"afmt-request",0)==1);same("afmt-reply",out,lens[0]);
    /* CVRP: NEED(device video clock), then RPLY; format from the real capture. */
    assert(handle(&s,"cvrp-request",0)==2&&s.have_need&&s.need_clock==0x113538da0ull);
    assert(lens[0]==20&&ip_le32(out+16)==QT_NEED&&qt_le64(out+8)==0x113538da0ull&&lens[1]==28&&qt_le64(out+28)==0x1135659d0ull);
    assert(s.width==1126&&s.height==2436&&s.codec==0x61766331u&&s.profile==0x64&&s.level==0x33);
    /* CLOK, then TIME measured from the CLOK arrival. */
    assert(handle(&s,"clok-request",1000)==1&&lens[0]==28&&qt_le64(out+8)==0x113584970ull&&qt_le64(out+20)==0x7fa66cd10250ull+0x10000);
    assert(handle(&s,"time-request1",1250)==1&&lens[0]==44&&qt_le64(out+8)==0x113223d50ull);
    assert(qt_le64(out+20)==250000000ull&&ip_le32(out+28)==1000000000u&&ip_le32(out+32)==1&&qt_le64(out+36)==0);
    assert(handle(&s,"og-request",0)==1);same("og-reply",out,lens[0]);
    assert(handle(&s,"skew-request",0)==1);same("skew-reply",out,lens[0]);
    assert(handle(&s,"stop-request",0)==1);same("stop-reply",out,lens[0]);assert(s.steps&QT_STEP_STOP);
    /* FEED answers with NEED; EAT and RELS are only counted. */
    s.width=0;assert(handle(&s,"asyn-feed",0)==1&&lens[0]==20&&ip_le32(out+16)==QT_NEED&&s.feeds==1&&s.width==1126&&s.height==2436);
    assert(handle(&s,"asyn-feed-nofdsc",0)==1&&s.feeds==2&&s.max_feed==91607&&s.feed_bytes==91607+57313);
    assert(handle(&s,"asyn-eat",0)==0&&s.eats==1);assert(handle(&s,"asyn-rels",0)==0&&s.rels==1);
    assert((s.steps&0x1ff)==(QT_STEP_PING|QT_STEP_CWPA|QT_STEP_AFMT|QT_STEP_CVRP|QT_STEP_CLOK|QT_STEP_TIME|QT_STEP_FEED|QT_STEP_STOP|QT_STEP_RELS));
    /* Malformed lengths are rejected; unknown SYNC still gets a reply. */
    m=load("og-request",&n);m[0]++;assert(qt_handle(&s,m,n,0,out,lens)==-1);m[0]--;m[16]='x';assert(qt_handle(&s,m,n,0,out,lens)==1&&s.unknown==1);free(m);
    /* Close: HPA0(audio clock) then HPD0(empty clock). */
    n=qt_close(&s,out,lens);assert(n==2);at=lens[0];
    {uint8_t *a=load("asyn-hpa0",&i);free(a);}
    assert(ip_le32(out+16)==QT_HPA0&&qt_le64(out+8)==s.audio_clock&&ip_le32(out+at+16)==QT_HPD0&&qt_le64(out+at+8)==1);
    /* Display-size variant only changes the two doubles. */
    n=qt_hpd1(buf,800,480);m=load("asyn-hpd1",&i);for(at=0;at<n;at++)if(buf[at]!=m[at])assert((at>=0xac&&at<0xb4)||(at>=0xd3&&at<0xdb));free(m);
    /* Screen-capture interface descriptor parsing. */
    {uint8_t c[]={9,2,55,0,2,5,0,128,250, 9,4,0,0,2,255,254,2,0, 7,5,0x85,2,0,2,0, 7,5,4,2,0,2,0, 9,4,1,0,2,255,0x2a,255,0, 7,5,0x86,2,0,2,0, 7,5,5,2,0,2,0};IPInterface f,mx;
     assert(sizeof(c)==55&&ip_qt_config(c,55,&f)&&f.found&&f.number==1&&f.in[2]==0x86&&f.out[2]==5);
     assert(ip_config(c,55,256,&mx)&&mx.found&&mx.number==0);
     c[38]=0x2b;assert(ip_qt_config(c,55,&f)&&!f.found);c[38]=0x2a;
     c[43]=5;assert(!ip_qt_config(c,55,&f));c[43]=0x86;
     c[51]=3;assert(!ip_qt_config(c,55,&f));c[51]=2;
     assert(!ip_qt_config(c,54,&f));
     {uint8_t d[]={9,2,32,0,1,1,0,128,250, 9,4,0,0,2,255,254,2,0, 7,5,0x85,2,0,2,0, 7,5,4,2,0,2,0};assert(ip_qt_config(d,32,&f)&&!f.found);}}
    puts("qt_test: all cases passed");return 0;
}
