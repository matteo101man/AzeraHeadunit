/* Isolated PPP test peer, never built into the headunit or ESP32 firmware.
   Exercises the recovered CE stack with RFC 1661/1662 framing and IPv4 IPCP. */
#ifndef AZERA_PPP_FIXTURE_H
#define AZERA_PPP_FIXTURE_H
typedef struct {uint8_t frame[1608];unsigned used,escape,overflow,lcp_sent,ip_sent,started;
 unsigned valid,bad_fcs,sent,lcp_ack,ip_ack,ip_offer,ip_accept,dropped,dhcp,udp_echo;} PPPFixture;
static PPPFixture peer;
static unsigned pf_fcs(unsigned f,uint8_t b){unsigned j;f^=b;for(j=0;j<8;j++)f=(f>>1)^((f&1)?0x8408u:0);return f;}
static unsigned pf_u16(const uint8_t*p){return ((unsigned)p[0]<<8)|p[1];}
static int pf_send(unsigned proto,const uint8_t*p,unsigned n){uint8_t raw[1610],encoded[3224];unsigned i,len=0,h=0,f=0xffff;
 if(n>1600)return 0;if(!peer.lcp_ack||proto==0xc021){raw[h++]=255;raw[h++]=3;}
 if(!peer.lcp_ack||proto>255)raw[h++]=proto>>8;raw[h++]=proto;
 an_copy(raw+h,p,n);for(i=0;i<n+h;i++)f=pf_fcs(f,raw[i]);f^=0xffff;raw[n+h]=f;raw[n+h+1]=f>>8;
 encoded[len++]=0x7e;for(i=0;i<n+h+2;i++){uint8_t b=raw[i];if(b<32||b==0x7d||b==0x7e){encoded[len++]=0x7d;encoded[len++]=b^32;}else encoded[len++]=b;}
 encoded[len++]=0x7e;
#ifdef PF_EMIT
 if(!PF_EMIT(encoded,len)){peer.dropped++;return 0;}
#else
 if(AN_CAPACITY-mail->from_net.count<len){peer.dropped++;return 0;}
 an_put(&mail->from_net,encoded,len);
#endif
 peer.sent++;return 1;
}
static void pf_ip_request(void){static const uint8_t request[]={1,2,0,10,3,6,10,77,0,1};
 if(!peer.ip_sent){pf_send(0x8021,request,sizeof(request));peer.ip_sent=1;}}
static unsigned pf_checksum(const uint8_t*p,unsigned n){unsigned sum=0,i;for(i=0;i+1<n;i+=2)sum+=pf_u16(p+i);if(n&1)sum+=(unsigned)p[n-1]<<8;
 while(sum>>16)sum=(sum&65535)+(sum>>16);return (~sum)&65535;}
static void pf_udp(unsigned source,unsigned dest,const uint8_t*p,unsigned n){uint8_t packet[700];unsigned size=n+28,c;
 if(size>sizeof(packet))return;an_zero(packet,28);packet[0]=0x45;packet[2]=size>>8;packet[3]=size;packet[8]=64;packet[9]=17;
 packet[12]=10;packet[13]=77;packet[15]=1;packet[16]=10;packet[17]=77;packet[19]=2;
 if(source==67)packet[16]=packet[17]=packet[18]=packet[19]=255;
 c=pf_checksum(packet,20);packet[10]=c>>8;packet[11]=c;packet[20]=source>>8;packet[21]=source;packet[22]=dest>>8;packet[23]=dest;
 packet[24]=(n+8)>>8;packet[25]=n+8;an_copy(packet+28,p,n);pf_send(0x21,packet,size);
}
static void pf_ipv4(uint8_t*p,unsigned n){unsigned h,total,u,source,dest,i,kind=0;uint8_t reply[600];
 if(n<28||(p[0]>>4)!=4)return;h=(p[0]&15)*4;total=pf_u16(p+2);
 if(h<20||h+8>total||total>n||p[9]!=17||(pf_u16(p+6)&0x3fff)||pf_checksum(p,h))return;
 if(p[12]!=10||p[13]!=77||p[14]!=0||p[15]!=2)return;
 source=pf_u16(p+h);dest=pf_u16(p+h+2);u=pf_u16(p+h+4);if(u<8||u>total-h)return;p+=h+8;u-=8;
 if(source==68&&dest==67&&u>=240&&p[0]==1&&p[236]==99&&p[237]==130&&p[238]==83&&p[239]==99){
  for(i=240;i<u;){unsigned opt=p[i++],len;if(opt==255)break;if(!opt)continue;if(i>=u)return;len=p[i++];if(len>u-i)return;
   if(opt==53&&len==1)kind=p[i];i+=len;}
  if(kind!=8)return;an_copy(reply,p,240);reply[0]=2;an_zero(reply+16,12);reply[20]=10;reply[21]=77;reply[23]=1;i=240;
  {static const uint8_t options[]={53,1,5,54,4,10,77,0,1,1,4,255,255,255,252,3,4,10,77,0,1,6,4,10,77,0,1,15,10,'a','z','e','r','a','.','t','e','s','t',255};
   an_copy(reply+i,options,sizeof(options));i+=sizeof(options);}
  if(i<300){an_zero(reply+i,300-i);i=300;}pf_udp(67,68,reply,i);peer.dhcp++;
 }else if(dest==45123&&u==19){unsigned same=1;for(i=0;i<u;i++)if(p[i]!=(uint8_t)"Azera PPP UDP proof"[i])same=0;
  if(same){pf_udp(dest,source,p,u);peer.udp_echo++;}}
}
static void pf_packet(uint8_t*p,unsigned n){unsigned proto,pos=0,len,i,reply_n;uint8_t reply[1600],reject[1600],nak[1600];unsigned r=4,k=4;
 if(n<3)return;if(p[0]==255&&p[1]==3)pos=2;if(pos>=n)return;
 proto=p[pos++];if(!(proto&1)){if(pos>=n)return;proto=(proto<<8)|p[pos++];}
 p+=pos;n-=pos;if(proto==0x21){pf_ipv4(p,n);return;}if(n<4)return;len=pf_u16(p+2);if(len<4||len>n)return;n=len;
 if(proto==0xc021){
  if(p[0]==1){an_copy(reply,p,n);reply[0]=2;pf_send(proto,reply,n);
   if(!peer.lcp_sent){static const uint8_t request[]={1,1,0,8,7,2,8,2};pf_send(proto,request,sizeof(request));peer.lcp_sent=1;}}
  else if(p[0]==2&&p[1]==1){peer.lcp_ack++;pf_ip_request();}
  else if(p[0]==5){an_copy(reply,p,n);reply[0]=6;pf_send(proto,reply,n);}
  else if(p[0]==9&&n>=8){an_copy(reply,p,n);reply[0]=10;an_zero(reply+4,4);pf_send(proto,reply,n);}
  return;
 }
 if(proto!=0x8021)return;
 if(p[0]==2&&p[1]==2){peer.ip_ack++;return;}
 if(p[0]!=1)return;
 for(i=4;i<n;){unsigned type,size;if(i+2>n)return;type=p[i];size=p[i+1];if(size<2||size>n-i)return;
  if((type==3||type==129||type==131)&&size==6){uint8_t desired[4]={10,77,0,1};unsigned j,diff=0;if(type==3)desired[3]=2;
   for(j=0;j<4;j++)if(p[i+2+j]!=desired[j])diff=1;
   if(diff){nak[k++]=type;nak[k++]=6;an_copy(nak+k,desired,4);k+=4;}
  }else{an_copy(reject+r,p+i,size);r+=size;}
  i+=size;
 }
 if(r>4){reply_n=r;an_copy(reply,reject,r);reply[0]=4;}
 else if(k>4){reply_n=k;an_copy(reply,nak,k);reply[0]=3;peer.ip_offer++;}
 else{reply_n=n;an_copy(reply,p,n);reply[0]=2;peer.ip_accept++;}
 reply[1]=p[1];reply[2]=reply_n>>8;reply[3]=reply_n;pf_send(proto,reply,reply_n);pf_ip_request();
}
static void pf_feed(const uint8_t*p,unsigned n){unsigned i;for(i=0;i<n;i++){uint8_t b=p[i];
 if(b==0x7e){if(peer.started&&!peer.overflow&&!peer.escape&&peer.used>=4){unsigned f=0xffff,j;for(j=0;j<peer.used;j++)f=pf_fcs(f,peer.frame[j]);
   if(f==0xf0b8){peer.valid++;pf_packet(peer.frame,peer.used-2);}else peer.bad_fcs++;}
  peer.used=peer.escape=peer.overflow=0;peer.started=1;continue;}
 if(!peer.started)continue;
 if(peer.overflow)continue;if(b==0x7d){peer.escape=1;continue;}if(peer.escape){b^=32;peer.escape=0;}
 if(peer.used==sizeof(peer.frame)){peer.overflow=1;continue;}peer.frame[peer.used++]=b;
 }}
#endif
