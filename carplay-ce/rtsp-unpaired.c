/* SPDX-License-Identifier: GPL-3.0-or-later
 * Pre-pair endpoint policy based on LIVI stack/control.rs by Lasse Heitgres. */
#include "rtsp-unpaired.h"
static uint32_t unpaired_equal(const uint8_t*p,uint32_t n,const char*s,uint32_t fold){uint32_t i,c,d;for(i=0;i<n;i++){if(!s[i])return 0;c=p[i];d=(uint8_t)s[i];if(fold){if(c>='A'&&c<='Z')c+=32;if(d>='A'&&d<='Z')d+=32;}if(c!=d)return 0;}return !s[n];}
static uint32_t unpaired_path(const uint8_t*p,CP_RTSP_SPAN span,const char*s,uint32_t n){return span.bytes>=n&&unpaired_equal(p+span.offset+span.bytes-n,n,s,1);}
uint32_t cp_rtsp_unpaired_step(CP_RTSP_IP6*c,const CP_RECEIVER_INFO*info,CP_BP_BUILD*scratch,uint32_t now){const uint8_t*p;uint32_t n,token,r,status=470;CP_RTSP_VIEW v;const uint8_t*body=0;uint32_t bytes=0,fields=0;
 static const CP_RTSP_FIELD plist={"Content-Type","application/x-apple-binary-plist",sizeof "Content-Type",sizeof "application/x-apple-binary-plist"};
 r=cp_rtsp_ip6_request(c,&p,&n,&token);if(r)return r;r=cp_rtsp_parse(p,n,&v);if(r)return r;
 if(unpaired_equal(p+v.method.offset,v.method.bytes,"OPTIONS",0))status=200;
 else if(unpaired_path(p,v.path,"/info",5)){
  if(v.body.bytes||(!unpaired_equal(p+v.method.offset,v.method.bytes,"GET",0)&&!unpaired_equal(p+v.method.offset,v.method.bytes,"POST",0)))status=400;
  else if(!scratch||cp_receiver_info(scratch,info))status=500;
  else{status=200;body=scratch->data;bytes=scratch->bytes;fields=1;}
 }else if(unpaired_path(p,v.path,"/pair-setup",11)||unpaired_path(p,v.path,"/pair-verify",12)||unpaired_path(p,v.path,"/auth-setup",11))status=500;
 return cp_rtsp_ip6_complete(c,c->epoch,token,status,fields?&plist:0,fields,body,bytes,now);
}
