/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI) */
#include "ce-ncm-mac.h"
uint32_t cp_ce_ncm_read_mac(CP_CE_IO*io,const CP_NCM_FUNCTION*f,CP_CE_NCM_MAC*out,uint32_t timeout){
 uint8_t raw[254]={0},mac[6];uint32_t i,n=0,r,language=0,requests=0;CPIO_REQUEST q;
 if(!out)return CP_LINK_INVALID;for(i=0;i<sizeof *out;i++)((uint8_t*)out)[i]=0;
 if(!io||!f||f->mac_string>255||f->control>255||f->capabilities>255||timeout<1||timeout>30000)return CP_LINK_INVALID;
 if(!f->mac_string){
  if(!(f->capabilities&2))return CP_LINK_MISSING;
  q=(CPIO_REQUEST){0xa1,0x81,0,(uint16_t)f->control,6};requests++;
  r=cp_ceio_control(io,&q,raw,sizeof raw,timeout,&n);if(r)goto failed;
  r=cp_ncm_mac_bytes(raw,n,mac);if(r){out->requests=requests;return r;}out->direct=1;
 }else{
  q=(CPIO_REQUEST){0x80,6,0x0300,0,254};requests++;
  r=cp_ceio_control(io,&q,raw,sizeof raw,timeout,&n);if(r)goto failed;
  r=cp_ncm_language(raw,n,&language);if(r){out->requests=requests;return r;}
  q=(CPIO_REQUEST){0x80,6,(uint16_t)(0x0300|f->mac_string),(uint16_t)language,254};requests++;
  r=cp_ceio_control(io,&q,raw,sizeof raw,timeout,&n);if(r)goto failed;
  r=cp_ncm_mac_string(raw,n,mac);if(r){out->requests=requests;return r;}out->language=language;
 }
 for(i=0;i<6;i++)out->mac[i]=mac[i];out->requests=requests;return CP_LINK_OK;
failed:out->requests=requests;out->io_result=r;return CP_LINK_IO;
}
