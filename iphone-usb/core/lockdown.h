#ifndef AZERA_LOCKDOWN_H
#define AZERA_LOCKDOWN_H
#include "wire.h"
#define IP_LOCKDOWN_MAX 2048
#define IP_UUID_N 36
#define IP_ID_MAX 39
/* Trust/TLS outcomes stored in IPMirror reserved[0]. */
enum {
    IP_TRUST_NONE=0,      /* no identity file */
    IP_TRUST_NO_MUX=1,    /* no usbmux endpoints */
    IP_TRUST_QUERY=2,     /* mux or QueryType failed */
    IP_TRUST_START=3,     /* StartSession missing/unparsed */
    IP_TRUST_INVALID=4,   /* InvalidHostID: phone does not know this PC */
    IP_TRUST_ERROR=5,     /* other lockdown Error */
    IP_TRUST_PLAIN=6,     /* session, EnableSessionSSL false */
    IP_TRUST_NEED_TLS=7,  /* recognized; phone wants TLS; no key on CE */
    IP_TRUST_TLS_FAIL=8,  /* recognized; TLS handshake failed */
    IP_TRUST_TLS_OK=9,    /* borrowed identity, TLS session open */
    /* 2.0.1 car-side pairing (pairing.h) */
    IP_TRUST_KEYGEN=10,      /* making the car's identity (first pairing only) */
    IP_TRUST_PAIR_WAIT=11,   /* "Trust This Computer?" is showing on the phone */
    IP_TRUST_PAIR_LOCKED=12, /* phone locked: unlock it to see the Trust prompt */
    IP_TRUST_PAIR_DENIED=13, /* user tapped Don't Trust */
    IP_TRUST_PAIR_FAIL=14,   /* pairing failed (extra = step) */
    IP_TRUST_PAIRED=15       /* paired and saved; StartSession follows */
};
/* Requests/replies on the plain lockdown connection: a Pair request with three
 * certificates is about 5 KB and its reply carries the EscrowBag. */
#define IP_LOCKDOWN_BIG 8192
typedef struct {
    unsigned ok,ssl;          /* ssl: 0 absent, 1 false, 2 true */
    char request[24],type[40],error[40],session[40];
} IPLockdownReply;
static unsigned ip_query_type(uint8_t *p){
    static const char xml[]="<?xml version=\"1.0\" encoding=\"UTF-8\"?><plist version=\"1.0\"><dict><key>Label</key><string>AzeraUsbLab</string><key>Request</key><string>QueryType</string></dict></plist>";
    unsigned n=sizeof(xml)-1;ip_w32(p,n);ip_copy(p+4,xml,n);return n+4;
}
static int ip_id_ok(const char *s){
    unsigned i=0,c;if(!s||!s[0])return 0;
    while(s[i]){c=(unsigned char)s[i];if(!((c>='0'&&c<='9')||(c>='A'&&c<='Z')||(c>='a'&&c<='z')||c=='-'))return 0;if(++i>IP_ID_MAX)return 0;}
    return i>=8;
}
static int ip_uuid(const char *s){return ip_id_ok(s);}
static unsigned ip_start_session(uint8_t *p,const char *host,const char *buid){
    static const char a[]="<?xml version=\"1.0\" encoding=\"UTF-8\"?><plist version=\"1.0\"><dict><key>Label</key><string>AzeraUsbLab</string><key>Request</key><string>StartSession</string><key>HostID</key><string>";
    static const char b[]="</string><key>SystemBUID</key><string>";
    static const char c[]="</string></dict></plist>";
    unsigned n=0,i;if(!ip_id_ok(host)||!ip_id_ok(buid))return 0;
    for(i=0;a[i];i++)p[4+n++]=(uint8_t)a[i];
    for(i=0;host[i];i++)p[4+n++]=(uint8_t)host[i];
    for(i=0;b[i];i++)p[4+n++]=(uint8_t)b[i];
    for(i=0;buid[i];i++)p[4+n++]=(uint8_t)buid[i];
    for(i=0;c[i];i++)p[4+n++]=(uint8_t)c[i];
    ip_w32(p,n);return n+4;
}
static int ip_host_line(const uint8_t *p,unsigned n,const char *key,char *out){
    unsigned i=0,k=0,v=0;while(key[k])k++;
    while(i+k<n){
        unsigned start=i,j=0;
        while(i<n&&p[i]!='='&&p[i]!='\r'&&p[i]!='\n')i++;
        if(i<n&&p[i]=='='&&(unsigned)(i-start)==k){
            for(j=0;j<k&&p[start+j]==(uint8_t)key[j];j++){}
            if(j==k){
                i++;while(i<n&&(p[i]==' '||p[i]=='\t'))i++;
                while(i<n&&p[i]!='\r'&&p[i]!='\n'&&v<IP_ID_MAX)out[v++]=(char)p[i++];
                out[v]=0;return ip_id_ok(out);
            }
        }
        while(i<n&&p[i]!='\n')i++;if(i<n)i++;
    }
    return 0;
}
static int ip_host_file(const uint8_t *p,unsigned n,char *host,char *buid){
    host[0]=buid[0]=0;return ip_host_line(p,n,"HostID",host)&&ip_host_line(p,n,"SystemBUID",buid);
}
/* Deliberately narrow plist reader: string/bool dictionaries, XML or binary. */
typedef struct {const uint8_t *p;unsigned n,at;} IPXml;
static void ip_xml_space(IPXml *x){while(x->at<x->n&&(x->p[x->at]==' '||x->p[x->at]=='\r'||x->p[x->at]=='\n'||x->p[x->at]=='\t'))x->at++;}
static int ip_xml_take(IPXml *x,const char *s){unsigned i=0;ip_xml_space(x);while(s[i]){if(x->at+i>=x->n||x->p[x->at+i]!=(uint8_t)s[i])return 0;i++;}x->at+=i;return 1;}
static int ip_string_equal(const char *a,const char *b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static int ip_xml_value(IPXml *x,const char *open,const char *close,char *out,unsigned cap){
    unsigned n=0;if(!ip_xml_take(x,open))return 0;
    while(x->at<x->n&&x->p[x->at]!='<'){unsigned c=x->p[x->at++];if(c<32||c>126||c=='&'||n+1>=cap)return 0;out[n++]=(char)c;}
    out[n]=0;return ip_xml_take(x,close);
}
static int ip_xml_any(IPXml *x,char *out,unsigned cap,int *kind){
    ip_xml_space(x);*kind=0;if(out&&cap)out[0]=0;
    if(ip_xml_take(x,"<true/>")||ip_xml_take(x,"<true />")||ip_xml_take(x,"<true></true>")){*kind=2;return 1;}
    if(ip_xml_take(x,"<false/>")||ip_xml_take(x,"<false />")||ip_xml_take(x,"<false></false>")){*kind=3;return 1;}
    if(ip_xml_take(x,"<integer>")){
        while(x->at<x->n&&x->p[x->at]!='<')x->at++;
        *kind=4;return ip_xml_take(x,"</integer>");
    }
    *kind=1;return ip_xml_value(x,"<string>","</string>",out,cap);
}
static void ip_lockdown_key(IPLockdownReply *r,const char *key,const char *value,int kind){
    unsigned i;if(ip_string_equal(key,"Error")){for(i=0;i<39&&value[i];i++)r->error[i]=value[i];r->error[i]=0;}
    else if(ip_string_equal(key,"Request")){for(i=0;i<23&&value[i];i++)r->request[i]=value[i];r->request[i]=0;}
    else if(ip_string_equal(key,"Type")){for(i=0;i<39&&value[i];i++)r->type[i]=value[i];r->type[i]=0;}
    else if(ip_string_equal(key,"SessionID")){for(i=0;i<39&&value[i];i++)r->session[i]=value[i];r->session[i]=0;}
    else if(ip_string_equal(key,"EnableSessionSSL"))r->ssl=kind==2?2:kind==3?1:r->ssl;
}
static int ip_lockdown_xml(const uint8_t *p,unsigned n,IPLockdownReply *r){
    IPXml x={p,n,0};char key[48],value[128];int kind;unsigned start;
    ip_zero(r,sizeof(*r));ip_xml_space(&x);
    if(x.at+2<n&&p[x.at]=='<'&&p[x.at+1]=='?'){
        if(!ip_xml_take(&x,"<?xml "))return 0;start=x.at;
        while(x.at+1<n&&!(p[x.at]=='?'&&p[x.at+1]=='>')){if(x.at-start>256)return 0;x.at++;}if(x.at+1>=n)return 0;x.at+=2;
    }
    ip_xml_space(&x);
    if(x.at+2<n&&p[x.at]=='<'&&p[x.at+1]=='!'){
        if(!ip_xml_take(&x,"<!DOCTYPE plist "))return 0;start=x.at;
        while(x.at<n&&p[x.at]!='>'){if(p[x.at]=='['||x.at-start>256)return 0;x.at++;}if(x.at>=n)return 0;x.at++;
    }
    {unsigned nreq=0,ntype=0;
    if(!ip_xml_take(&x,"<plist version=\"1.0\">")||!ip_xml_take(&x,"<dict>"))return 0;
    for(;;){
        if(ip_xml_take(&x,"</dict>"))break;
        if(!ip_xml_value(&x,"<key>","</key>",key,sizeof(key))||!ip_xml_any(&x,value,sizeof(value),&kind))return 0;
        if(ip_string_equal(key,"Request")&&nreq++)return 0;
        if(ip_string_equal(key,"Type")&&ntype++)return 0;
        ip_lockdown_key(r,key,value,kind);
    }
    if(!ip_xml_take(&x,"</plist>"))return 0;ip_xml_space(&x);r->ok=x.at==n;return r->ok;}
}
static uint64_t ip_be_bytes(const uint8_t *p,unsigned n){uint64_t v=0;unsigned i;for(i=0;i<n;i++)v=(v<<8)|p[i];return v;}
static int ip_bplist_off(const uint8_t *p,unsigned n,unsigned table,unsigned off_size,unsigned i,unsigned count,unsigned *at){
    unsigned o;if(i>=count)return 0;o=table+i*off_size;if(o+off_size>n)return 0;*at=(unsigned)ip_be_bytes(p+o,off_size);return *at<n;
}
static int ip_bplist_len(const uint8_t *p,unsigned n,unsigned *at,unsigned low,unsigned *len){
    unsigned marker,high,size;if(low!=0xf){*len=low;return 1;}
    if(*at>=n)return 0;marker=p[(*at)++];high=marker>>4;low=marker&15;if(high!=1||low>3)return 0;
    size=1u<<low;if(*at+size>n)return 0;*len=(unsigned)ip_be_bytes(p+*at,size);*at+=size;return *len<n;
}
static int ip_bplist_str(const uint8_t *p,unsigned n,unsigned table,unsigned off_size,unsigned ref_size,unsigned count,unsigned obj,char *out,unsigned cap){
    unsigned at,marker,high,low,len,i;
    if(!ip_bplist_off(p,n,table,off_size,obj,count,&at))return 0;
    marker=p[at++];high=marker>>4;low=marker&15;if(high!=5||!ip_bplist_len(p,n,&at,low,&len)||len+1>cap||at+len>n)return 0;
    for(i=0;i<len;i++){unsigned c=p[at+i];if(c<32||c>126)return 0;out[i]=(char)c;}out[len]=0;return 1;
}
static int ip_lockdown_bplist(const uint8_t *p,unsigned n,IPLockdownReply *r){
    unsigned off_size,ref_size,count,top,table,at,marker,high,low,pairs,i,key_at,val_at,obj,kobj,vobj,kind;char key[48],value[128];
    const uint8_t *t;ip_zero(r,sizeof(*r));
    if(n<40||p[0]!='b'||p[1]!='p'||p[2]!='l'||p[3]!='i'||p[4]!='s'||p[5]!='t'||p[6]!='0'||p[7]!='0')return 0;
    t=p+n-32;off_size=t[6];ref_size=t[7];if(!off_size||off_size>4||!ref_size||ref_size>2)return 0;
    count=(unsigned)ip_be_bytes(t+8,8);top=(unsigned)ip_be_bytes(t+16,8);table=(unsigned)ip_be_bytes(t+24,8);
    if(!count||count>64||top>=count||table>=n)return 0;
    if(!ip_bplist_off(p,n,table,off_size,top,count,&at))return 0;
    marker=p[at++];high=marker>>4;low=marker&15;if(high!=0xd||!ip_bplist_len(p,n,&at,low,&pairs)||pairs>16)return 0;
    key_at=at;val_at=at+pairs*ref_size;if(val_at+pairs*ref_size>n)return 0;
    for(i=0;i<pairs;i++){
        kobj=(unsigned)ip_be_bytes(p+key_at+i*ref_size,ref_size);vobj=(unsigned)ip_be_bytes(p+val_at+i*ref_size,ref_size);
        if(!ip_bplist_str(p,n,table,off_size,ref_size,count,kobj,key,sizeof(key)))return 0;
        if(!ip_bplist_off(p,n,table,off_size,vobj,count,&obj))return 0;
        marker=p[obj];high=marker>>4;low=marker&15;kind=0;value[0]=0;
        if(marker==0x08)kind=3;else if(marker==0x09)kind=2;
        else if(high==5){if(!ip_bplist_str(p,n,table,off_size,ref_size,count,vobj,value,sizeof(value)))return 0;kind=1;}
        else return 0;
        ip_lockdown_key(r,key,value,kind);
    }
    r->ok=1;return 1;
}
/* ---- Phone clock (G Market 1.9.4): GetValue TimeIntervalSince1970 / TimeZoneOffsetFromUTC.
 * The reply's Value is a <real>/<integer> (XML) or a real/int object (bplist);
 * only the whole-second part is kept. 0 = no usable Value (Error, other type). */
static unsigned ip_get_value(uint8_t *p,const char *key){
    static const char a[]="<?xml version=\"1.0\" encoding=\"UTF-8\"?><plist version=\"1.0\"><dict><key>Label</key><string>AzeraUsbLab</string><key>Key</key><string>";
    static const char b[]="</string><key>Request</key><string>GetValue</string></dict></plist>";
    unsigned n=0,i;for(i=0;a[i];i++)p[4+n++]=(uint8_t)a[i];for(i=0;key[i]&&i<40;i++)p[4+n++]=(uint8_t)key[i];
    for(i=0;b[i];i++)p[4+n++]=(uint8_t)b[i];ip_w32(p,n);return n+4;
}
static int ip_text_number(const uint8_t *p,unsigned n,unsigned at,int64_t *v){
    int neg=0;int64_t x=0;unsigned digits=0;while(at<n&&p[at]==' ')at++;
    if(at<n&&(p[at]=='-'||p[at]=='+')){neg=p[at]=='-';at++;}
    while(at<n&&p[at]>='0'&&p[at]<='9'&&digits<15){x=x*10+(p[at]-'0');at++;digits++;}
    if(!digits||(at<n&&p[at]>='0'&&p[at]<='9'))return 0;*v=neg?-x:x;return 1;
}
static int ip_find(const uint8_t *p,unsigned n,const char *s,unsigned from,unsigned *at){
    unsigned i,k;for(i=from;i<n;i++){k=0;while(s[k]&&i+k<n&&p[i+k]==(uint8_t)s[k])k++;if(!s[k]){*at=i+k;return 1;}}return 0;
}
/* IEEE double/float bits -> whole part (|value| < 2^62). */
static int ip_float_whole(uint64_t bits,unsigned width,int64_t *v){
    int neg,e;uint64_t m;
    if(width==4){neg=(int)(bits>>31);e=(int)((bits>>23)&0xff)-127;m=(bits&0x7fffffu)|0x800000u;e-=23;}
    else{neg=(int)(bits>>63);e=(int)((bits>>52)&0x7ff)-1023;m=(bits&0xfffffffffffffull)|0x10000000000000ull;e-=52;}
    if(((bits>>(width==4?23:52))&(width==4?0xffu:0x7ffu))==0){*v=0;return 1;}   /* zero / subnormal */
    if(e>=10)return 0;if(e>=0)m<<=e;else if(e>-64)m>>=-e;else m=0;
    *v=neg?-(int64_t)m:(int64_t)m;return 1;
}
static int ip_lockdown_value(const uint8_t *p,unsigned n,int64_t *v){
    unsigned at,i;
    if(n>=8&&p[0]=='b'&&p[1]=='p'&&p[2]=='l'){
        unsigned off_size,ref_size,count,top,table,o,marker,pairs,key_at,val_at,kobj,vobj;char key[48];const uint8_t *t;
        if(n<40||p[6]!='0'||p[7]!='0')return 0;t=p+n-32;off_size=t[6];ref_size=t[7];if(!off_size||off_size>4||!ref_size||ref_size>2)return 0;
        count=(unsigned)ip_be_bytes(t+8,8);top=(unsigned)ip_be_bytes(t+16,8);table=(unsigned)ip_be_bytes(t+24,8);
        if(!count||count>64||top>=count||table>=n||!ip_bplist_off(p,n,table,off_size,top,count,&o))return 0;
        marker=p[o++];if((marker>>4)!=0xd||!ip_bplist_len(p,n,&o,marker&15,&pairs)||pairs>16)return 0;
        key_at=o;val_at=o+pairs*ref_size;if(val_at+pairs*ref_size>n)return 0;
        for(i=0;i<pairs;i++){
            kobj=(unsigned)ip_be_bytes(p+key_at+i*ref_size,ref_size);vobj=(unsigned)ip_be_bytes(p+val_at+i*ref_size,ref_size);
            if(!ip_bplist_str(p,n,table,off_size,ref_size,count,kobj,key,sizeof(key)))continue;
            if(ip_string_equal(key,"Error"))return 0;
            if(!ip_string_equal(key,"Value")||!ip_bplist_off(p,n,table,off_size,vobj,count,&o))continue;
            marker=p[o];
            if((marker>>4)==1&&(marker&15)<=3){unsigned w=1u<<(marker&15);uint64_t x;if(o+1+w>n)return 0;x=ip_be_bytes(p+o+1,w);
                if(w<8&&(x>>(w*8-1)))x|=~0ull<<(w*8);*v=(int64_t)x;return 1;}
            if(marker==0x22||marker==0x23){unsigned w=marker==0x22?4:8;if(o+1+w>n)return 0;return ip_float_whole(ip_be_bytes(p+o+1,w),w,v);}
            return 0;
        }
        return 0;
    }
    if(ip_find(p,n,"<key>Error</key>",0,&at))return 0;
    if(!ip_find(p,n,"<key>Value</key>",0,&at))return 0;
    while(at<n&&(p[at]==' '||p[at]=='\r'||p[at]=='\n'||p[at]=='\t'))at++;
    if(at+9<=n&&ip_find(p,at+9,"<integer>",at,&i)&&i==at+9)return ip_text_number(p,n,i,v);
    if(at+6<=n&&ip_find(p,at+6,"<real>",at,&i)&&i==at+6)return ip_text_number(p,n,i,v);
    return 0;
}
static int ip_lockdown_parse(const uint8_t *p,unsigned n,IPLockdownReply *r){
    if(n>=8&&p[0]=='b'&&p[1]=='p'&&p[2]=='l')return ip_lockdown_bplist(p,n,r);
    return ip_lockdown_xml(p,n,r);
}
static int ip_lockdown_type(const uint8_t *p,unsigned n){
    IPLockdownReply r;return ip_lockdown_parse(p,n,&r)&&ip_string_equal(r.request,"QueryType")&&ip_string_equal(r.type,"com.apple.mobile.lockdown")&&!r.error[0];
}
static unsigned ip_trust_from_session(const IPLockdownReply *r,int have_key){
    if(!r->ok)return IP_TRUST_START;
    if(r->error[0])return ip_string_equal(r->error,"InvalidHostID")?IP_TRUST_INVALID:IP_TRUST_ERROR;
    if(!ip_string_equal(r->request,"StartSession")&&r->request[0])return IP_TRUST_START;
    if(r->ssl==2)return IP_TRUST_NEED_TLS; /* driver sets TLS_OK / TLS_FAIL after the handshake */
    if(r->ssl==1||r->session[0])return IP_TRUST_PLAIN;
    return IP_TRUST_START;
}
#endif
