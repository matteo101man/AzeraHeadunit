#include <assert.h>
#include <stdio.h>
#include "../core/wire.h"
#include "../core/lockdown.h"
#include "../core/crypto.h"
#include "../core/pair.h"
#include "../core/rsa.h"
static unsigned incoming(IPMux *m,uint8_t *p,unsigned flags,unsigned seq,unsigned ack,const uint8_t *data,unsigned len){
    IPMux phone={0};unsigned n;phone.version=m->version;phone.tx_mux=m->have_rx?(uint16_t)(m->rx_mux+1):17;phone.rx_mux=0;
    phone.tx_tcp=seq;phone.rx_tcp=ack;n=ip_tcp(&phone,p,flags,data,len);
    unsigned h=m->version==2?16:8;ip_w16(p+h,IP_APP_PORT);ip_w16(p+h+2,1);return n;
}
int main(void){
    uint8_t config[]={9,2,32,0,1,1,0,128,50,9,4,0,0,2,255,254,2,0,7,5,2,2,0,2,0,7,5,129,2,0,2,0};
    IPInterface f;IPMux m={0},before;uint8_t p[512],app[256];const uint8_t *data;unsigned n,len,i;
    assert(ip_config(config,sizeof(config),256,&f)&&f.found&&f.in[2]==129&&f.out[2]==2);
    config[21]=3;assert(!ip_config(config,sizeof(config),256,&f));config[21]=2;
    config[14]=0;assert(ip_config(config,sizeof(config),256,&f)&&!f.found);config[14]=255;
    config[27]=2;assert(!ip_config(config,sizeof(config),256,&f));config[27]=129;
    assert(!ip_config(config,sizeof(config)-1,256,&f));config[18]=0;assert(!ip_config(config,sizeof(config),256,&f));config[18]=7;
    assert(ip_hello(p)==20&&ip_version(p,20)==2);p[11]=3;assert(!ip_version(p,20));p[11]=2;
    for(i=1;i<=2;i++){
        ip_zero(&m,sizeof(m));m.version=i;if(i==2)assert(ip_setup(&m,p)==17&&p[16]==7);
        n=incoming(&m,p,18,100,1,0,0);assert(ip_tcp_input(&m,p,n,1,&data,&len)==1&&m.connected&&m.tx_tcp==1&&m.rx_tcp==101);
        ip_ping(app,0x12345678);app[4]=2;ip_w16(app+6,5);ip_copy(app+12,"hello",5);
        m.tx_tcp+=12;n=incoming(&m,p,16,101,13,app,17);
        before=m;p[(i==2?16:8)+3]=2;assert(!ip_tcp_input(&m,p,n,0,&data,&len)&&m.rx_tcp==before.rx_tcp);p[(i==2?16:8)+3]=1;
        assert(ip_tcp_input(&m,p,n,0,&data,&len)==1&&len==17&&ip_pong(data,len,0x12345678));
        n=incoming(&m,p,16,101,13,app,17);assert(ip_tcp_input(&m,p,n,0,&data,&len)==2&&m.rx_tcp==118);
        n=incoming(&m,p,16,120,13,app,17);assert(!ip_tcp_input(&m,p,n,0,&data,&len));
        n=incoming(&m,p,16,118,14,0,0);assert(!ip_tcp_input(&m,p,n,0,&data,&len));
        n=incoming(&m,p,4,118,13,0,0);assert(!ip_tcp_input(&m,p,n,0,&data,&len));
        n=incoming(&m,p,16,118,13,0,0);assert(ip_tcp_input(&m,p,n,0,&data,&len)==1&&!len);
        assert(!ip_pong(app,17,42));app[5]=1;assert(!ip_pong(app,17,0x12345678));app[5]=0;
    }
    /* Exact car SYN-ACK: reserved TCP bits and checksum remain untouched. */
    {uint8_t real[]={0x00,0x00,0x00,0x06,0x00,0x00,0x00,0x24,0xfa,0xce,0xfa,0xce,0x00,0x00,0x00,0x01,
      0xf2,0x7e,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x5f,0x12,0x02,0x00,0x7f,0x00,0x00,0x01};
      ip_zero(&m,sizeof(m));m.version=2;m.target_port=62078;before=m;
      assert(ip_tcp_input(&m,real,sizeof(real),1,&data,&len)==1&&m.connected&&m.tx_tcp==1&&m.rx_tcp==1&&m.rx_mux==1);
      n=ip_tcp(&m,p,16,0,0);assert(ip_be32(p+8)==0xfeedface&&ip_be32(p+24)==1);
      m=before;ip_w32(real+8,0xdeadbeef);assert(!ip_tcp_input(&m,real,sizeof(real),1,&data,&len)&&!m.connected&&!m.tx_tcp);
      ip_w32(real+8,0xfaceface);ip_w32(real+24,2);assert(!ip_tcp_input(&m,real,sizeof(real),1,&data,&len)&&!m.connected);
      ip_w32(real+24,1);real[19]=2;assert(!ip_tcp_input(&m,real,sizeof(real),1,&data,&len));real[19]=1;
      real[29]=4;assert(ip_tcp_refused(&m,real,sizeof(real)));ip_w32(real+8,0xdeadbeef);assert(!ip_tcp_refused(&m,real,sizeof(real)));
      m=before;n=incoming(&m,p,18,100,1,0,0);ip_w16(p+16,62078);ip_w32(p+8,0xfaceface);assert(ip_tcp_input(&m,p,n,1,&data,&len));
      m.tx_tcp+=12;n=incoming(&m,p,16,101,13,(const uint8_t*)"data",4);ip_w16(p+16,62078);ip_w32(p+8,0xfaceface);
      assert(ip_tcp_input(&m,p,n,0,&data,&len)==1&&len==4&&m.rx_tcp==105);
      before=m;ip_w32(p+8,0xdeadbeef);assert(!ip_tcp_input(&m,p,n,0,&data,&len)&&m.rx_tcp==before.rx_tcp);
    }
    {const char good[]="<plist version=\"1.0\"><dict><key>Type</key><string>com.apple.mobile.lockdown</string><key>Request</key><string>QueryType</string></dict></plist>";
      const char duplicate[]="<plist version=\"1.0\"><dict><key>Type</key><string>com.apple.mobile.lockdown</string><key>Type</key><string>com.apple.mobile.lockdown</string><key>Request</key><string>QueryType</string></dict></plist>";
      assert(ip_lockdown_type((const uint8_t*)good,sizeof(good)-1));
      assert(!ip_lockdown_type((const uint8_t*)good,sizeof(good)-2));
      assert(!ip_lockdown_type((const uint8_t*)duplicate,sizeof(duplicate)-1));
      assert(ip_query_type(p)>4 && ip_be32(p)==ip_query_type(p)-4);
      assert(ip_utf8((const uint8_t*)"hello",5));
      assert(!ip_utf8((const uint8_t*)"\xc0\x80",2));
      assert(!ip_utf8((const uint8_t*)"\xed\xa0\x80",3));
      assert(ip_utf8((const uint8_t*)"\xf0\x9f\x9a\x97",4));
      ip_zero(&m,sizeof(m));m.version=2;m.target_port=62078;
      n=ip_tcp(&m,p,2,0,0);assert(ip_be16(p+18)==62078);
      {char host[40],buid[40];const char file[]="HostID=00112233-4455-6677-8899-AABBCCDDEEFF\nSystemBUID=FFEEDDCC-BBAA-9988-7766-554433221100\n";
        const char win[]="HostID=312698381074587852266825708\nSystemBUID=3105082413935882982042222532\n";
        assert(ip_host_file((const uint8_t*)file,sizeof(file)-1,host,buid)&&ip_uuid(host)&&ip_uuid(buid));
        assert(ip_start_session(p,host,buid)>4);
        assert(ip_host_file((const uint8_t*)win,sizeof(win)-1,host,buid)&&ip_start_session(p,host,buid)>4);
        assert(!ip_start_session(p,"1234567",buid));}
      {uint8_t der[600],body[560];unsigned i,bl=0,dl;IPRsa key;
        body[bl++]=0x02;body[bl++]=0x01;body[bl++]=0x00;
        body[bl++]=0x02;body[bl++]=0x82;body[bl++]=0x01;body[bl++]=0x01;body[bl++]=0x00;body[bl++]=0x80;
        for(i=0;i<255;i++)body[bl++]=0;
        body[bl++]=0x02;body[bl++]=0x03;body[bl++]=0x01;body[bl++]=0x00;body[bl++]=0x01;
        body[bl++]=0x02;body[bl++]=0x82;body[bl++]=0x01;body[bl++]=0x00;for(i=0;i<256;i++)body[bl++]=0x11;
        der[0]=0x30;der[1]=0x82;der[2]=(uint8_t)(bl>>8);der[3]=(uint8_t)bl;ip_copy(der+4,body,bl);dl=4+bl;
        assert(ip_pkcs1_parse(der,dl,&key)&&key.k==256&&(key.n.v[63]>>24)==0x80);
        {uint8_t pkcs8[700];unsigned a=0;static const uint8_t alg[]={0x30,0x0d,0x06,0x09,0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x01,0x01,0x05,0x00};
         pkcs8[a++]=0x02;pkcs8[a++]=0x01;pkcs8[a++]=0x00;ip_copy(pkcs8+a,alg,sizeof(alg));a+=sizeof(alg);
         pkcs8[a++]=0x04;pkcs8[a++]=0x82;pkcs8[a++]=(uint8_t)(dl>>8);pkcs8[a++]=(uint8_t)dl;ip_copy(pkcs8+a,der,dl);a+=dl;
         {uint8_t wrap[720];wrap[0]=0x30;wrap[1]=0x82;wrap[2]=(uint8_t)(a>>8);wrap[3]=(uint8_t)a;ip_copy(wrap+4,pkcs8,a);
          assert(ip_pkcs1_parse(wrap,4+a,&key)&&key.k==256);}}}
      {const char xml[]="<plist version=\"1.0\"><dict><key>EnableSessionSSL</key><true/><key>Request</key><string>StartSession</string><key>SessionID</key><string>ABCD</string></dict></plist>";
        IPLockdownReply r;assert(ip_lockdown_parse((const uint8_t*)xml,sizeof(xml)-1,&r)&&r.ssl==2&&ip_string_equal(r.request,"StartSession"));
        assert(ip_trust_from_session(&r,0)==IP_TRUST_NEED_TLS&&ip_trust_from_session(&r,1)==IP_TRUST_NEED_TLS);}
      {const char xml[]="<plist version=\"1.0\"><dict><key>Error</key><string>InvalidHostID</string><key>Request</key><string>StartSession</string></dict></plist>";
        IPLockdownReply r;assert(ip_lockdown_parse((const uint8_t*)xml,sizeof(xml)-1,&r)&&ip_trust_from_session(&r,1)==IP_TRUST_INVALID);}
      {const uint8_t bp[]={0x62,0x70,0x6c,0x69,0x73,0x74,0x30,0x30,0xd2,0x01,0x02,0x03,0x04,0x55,0x45,0x72,0x72,0x6f,0x72,0x57,0x52,0x65,0x71,0x75,0x65,0x73,0x74,0x5d,0x49,0x6e,0x76,0x61,0x6c,0x69,0x64,0x48,0x6f,0x73,0x74,0x49,0x44,0x5c,0x53,0x74,0x61,0x72,0x74,0x53,0x65,0x73,0x73,0x69,0x6f,0x6e,0x08,0x0d,0x13,0x1b,0x29,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x05,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x36};
        IPLockdownReply r;assert(ip_lockdown_parse(bp,sizeof(bp),&r)&&ip_string_equal(r.error,"InvalidHostID"));}
      {uint8_t h[32],key[16],pt[16],ct[16],tag[16],aad[13],nonce[12];
        ip_sha((const uint8_t*)"",0,h,256);assert(h[0]==0xe3&&h[1]==0xb0&&h[31]==0x55);
        ip_sha((const uint8_t*)"abc",3,h,256);assert(h[0]==0xba&&h[1]==0x78&&h[31]==0xad);
        {IPAes a;unsigned i;for(i=0;i<16;i++)key[i]=(uint8_t)i,pt[i]=(uint8_t)(i*0x11);
         ip_aes_set(&a,key);ip_aes_enc(&a,pt,ct);assert(ct[0]==0x69&&ct[1]==0xc4&&ct[15]==0x5a);}
        ip_zero(key,16);ip_zero(pt,16);ip_zero(nonce,12);ip_zero(aad,13);
        ip_aes_gcm_enc(key,nonce,aad,0,pt,16,tag);ip_aes_gcm_dec(key,nonce,aad,0,pt,16,tag);assert(!pt[0]&&!pt[15]);}
    }
    puts("PASS: descriptor bounds/types, versions, v1/v2 TCP, ACK/sequence validation, duplicate data, RST, nonce, lockdown StartSession, SHA/AES");return 0;
}
