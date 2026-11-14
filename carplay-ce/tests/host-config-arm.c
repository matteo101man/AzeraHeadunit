#include "host-config.h"
CP_HOST_CONFIG config;CP_HOST_CONFIG_READER reader;
uint32_t missing,version=1,enabled=1,flags=3,value_type=4,value_bytes=4,path_type=1,path_bytes=18,query_fail,close_fail,closes;
uint16_t path[220]={'\\','P','r','i','v','a','t','e',0};
int RegOpenKeyExW(void*a,const uint16_t*b,uint32_t c,uint32_t d,void**out){(void)a;(void)b;(void)c;(void)d;*out=missing?0:(void*)100;return missing;}
int RegQueryValueExW(void*a,const uint16_t*n,uint32_t*b,uint32_t*t,uint8_t*out,uint32_t*size){uint32_t i,v;(void)a;(void)b;if(query_fail)return query_fail;
 if(n[0]=='S'){*t=path_type;if(*size<path_bytes){*size=path_bytes;return 234;}*size=path_bytes;for(i=0;i<path_bytes;i++)out[i]=((uint8_t*)path)[i];return 0;}
 v=n[0]=='V'?version:n[0]=='E'?enabled:flags;*t=value_type;*size=value_bytes;for(i=0;i<value_bytes&&i<4;i++)out[i]=(uint8_t)(v>>(8*i));return 0;}
int RegCloseKey(void*a){(void)a;closes++;return close_fail;}
uint32_t Run(uint32_t op){if(op==0)return cp_ce_host_config_read(&reader,&config);if(op==1)return cp_ce_host_config_close(&reader);if(op==2)return cp_host_config_valid(&config);if(op==3)return sizeof(config);return 99;}
