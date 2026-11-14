/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)
 * CE-owned IO translation; negotiation errors do not silently enable a link. */
#include "ce-ncm.h"
uint32_t cp_ce_ncm_configure(CP_CE_IO*io,const CP_CE_NCM_PLAN*plan,CP_CE_NCM_STATE*out,uint32_t timeout){
 CP_NCM_PARAMS params;CPIO_REQUEST q;uint8_t bytes[28]={0},size[4];uint32_t n=0,r;
 if(!io||!plan||!out||timeout<1||timeout>30000||plan->control>255||plan->data>255||
  plan->control==plan->data||!plan->alt||plan->alt>255||plan->capabilities>255||plan->frame_max<14||plan->frame_max>32740)return CP_NCM_INVALID;
 if(out->stage||out->ready||out->requires_retire)return CP_NCM_INVALID;
 out->requires_retire=1;out->stage=CP_NCM_ALT_ZERO;
 r=cp_ceio_set_alt(io,plan->data,0,timeout);if(r)goto failed;
 out->stage=CP_NCM_PARAMETERS;q=(CPIO_REQUEST){0xa1,0x80,0,(uint16_t)plan->control,28};
 r=cp_ceio_control(io,&q,bytes,sizeof bytes,timeout,&n);if(r)goto failed;
 r=cp_ncm_parameters(bytes,n,plan->frame_max,&params);if(r)return r;
 if(plan->capabilities&0x10){out->stage=CP_NCM_CRC;
  q=(CPIO_REQUEST){0x21,0x8a,0,(uint16_t)plan->control,0};r=cp_ceio_control(io,&q,0,0,timeout,&n);if(r)goto failed;}
 if(params.formats&2){out->stage=CP_NCM_FORMAT;
  q=(CPIO_REQUEST){0x21,0x84,0,(uint16_t)plan->control,0};r=cp_ceio_control(io,&q,0,0,timeout,&n);if(r)goto failed;}
 out->stage=CP_NCM_INPUT_SIZE;size[0]=(uint8_t)params.rx_max;size[1]=(uint8_t)(params.rx_max>>8);size[2]=(uint8_t)(params.rx_max>>16);size[3]=(uint8_t)(params.rx_max>>24);
 q=(CPIO_REQUEST){0x21,0x86,0,(uint16_t)plan->control,4};r=cp_ceio_control(io,&q,size,4,timeout,&n);if(r)goto failed;
 out->stage=CP_NCM_ALT_DATA;r=cp_ceio_set_alt(io,plan->data,plan->alt,timeout);if(r)goto failed;
 if(plan->capabilities&1){out->stage=CP_NCM_FILTER;
  q=(CPIO_REQUEST){0x21,0x43,0x000e,(uint16_t)plan->control,0};r=cp_ceio_control(io,&q,0,0,timeout,&n);if(r)goto failed;}
 out->parameters=params;out->ready=1;out->stage=CP_NCM_READY;return CP_NCM_OK;
failed:out->io_result=r;return CP_NCM_IO;
}
