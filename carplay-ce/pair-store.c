/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "pair-store.h"
static void ps_copy(void*d,const void*s,uint32_t n){uint8_t*a=d;const uint8_t*b=s;while(n--)*a++=*b++;}
static uint32_t ps_equal(const void*a,const void*b,uint32_t n){const uint8_t*x=a,*y=b;uint32_t different=0;while(n--)different|=*x++^*y++;return !different;}
static uint32_t ps_u32(const uint8_t*p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void ps_put(uint8_t*p,uint32_t n){p[0]=(uint8_t)n;p[1]=(uint8_t)(n>>8);p[2]=(uint8_t)(n>>16);p[3]=(uint8_t)(n>>24);}
static uint32_t ps_zero(const uint8_t*p,uint32_t n){uint32_t sum=0;while(n--)sum|=*p++;return !sum;}
static uint32_t ps_id(const uint8_t*p,uint32_t n){uint32_t i;if(!p||!n||n>96)return 0;for(i=0;i<n;i++)if(!p[i])return 0;return 1;}
void cp_store_stop(CP_PAIR_STORE*c){if(c)cp_crypto_wipe(c,sizeof(*c));}
static uint32_t ps_fail(CP_PAIR_STORE*c,uint32_t result){cp_store_stop(c);return result;}
/* Layout: magic[8],version,generation,count,id_length,id[96],seed[32],
 * eight {id_length,id[96],key[32]} entries, zero reserve[8], SHA512[64]. */
static uint32_t ps_valid(const uint8_t*p){uint8_t digest[64];uint32_t n,i,j,len,ok;
 if(!ps_equal(p,"AZCPDB01",8)||ps_u32(p+8)!=1||!ps_u32(p+12))return 0;
 n=ps_u32(p+16);len=ps_u32(p+20);if(n>8||!ps_id(p+24,len)||!ps_zero(p+24+len,96-len)||!ps_zero(p+1208,8))return 0;
 for(i=0;i<8;i++){const uint8_t*q=p+152+i*132;if(i>=n){if(!ps_zero(q,132))return 0;continue;}len=ps_u32(q);if(!ps_id(q+4,len)||!ps_zero(q+4+len,96-len))return 0;
  for(j=0;j<i;j++){const uint8_t*r=p+152+j*132;if(ps_u32(r)==len&&ps_equal(r+4,q+4,len))return 0;}
 }
 cp_crypto_sha512(digest,p,1216);ok=ps_equal(digest,p+1216,64);cp_crypto_wipe(digest,64);return ok;
}
static void ps_decode(CP_PAIR_STORE*c,const uint8_t*p){uint32_t i;c->generation=ps_u32(p+12);c->count=ps_u32(p+16);c->identity.id_bytes=ps_u32(p+20);ps_copy(c->identity.id,p+24,96);ps_copy(c->identity.seed,p+120,32);
 for(i=0;i<c->count;i++){const uint8_t*q=p+152+i*132;c->controllers[i].bytes=ps_u32(q);ps_copy(c->controllers[i].id,q+4,96);ps_copy(c->controllers[i].key,q+100,32);}
}
static void ps_encode(CP_PAIR_STORE*c,uint8_t*p,uint32_t generation){uint32_t i;cp_crypto_wipe(p,CP_STORE_WIRE_BYTES);ps_copy(p,"AZCPDB01",8);ps_put(p+8,1);ps_put(p+12,generation);ps_put(p+16,c->count);ps_put(p+20,c->identity.id_bytes);ps_copy(p+24,c->identity.id,c->identity.id_bytes);ps_copy(p+120,c->identity.seed,32);
 for(i=0;i<c->count;i++){uint8_t*q=p+152+i*132;ps_put(q,c->controllers[i].bytes);ps_copy(q+4,c->controllers[i].id,c->controllers[i].bytes);ps_copy(q+100,c->controllers[i].key,32);}cp_crypto_sha512(p+1216,p,1216);
}
static uint32_t ps_read(CP_PAIR_STORE*c,CP_STORE_READ read,CP_STORE_WRITE write,void*user,uint32_t*absent){uint32_t r[2],n[2]={0,0},i,g0,g1,chosen;*absent=0;
 if(!c||!read||!write)return CP_STORE_INVALID;if(c->active)return CP_STORE_INVALID;cp_store_stop(c);
 for(i=0;i<2;i++){r[i]=read(user,i,c->wire[i],CP_STORE_WIRE_BYTES,&n[i]);if(r[i]!=0&&r[i]!=CP_STORE_MISSING)return ps_fail(c,CP_STORE_IO);if(r[i]==0&&(n[i]!=CP_STORE_WIRE_BYTES||!ps_valid(c->wire[i])))return ps_fail(c,CP_STORE_CORRUPT);}
 if(r[0]==CP_STORE_MISSING&&r[1]==CP_STORE_MISSING){*absent=1;return ps_fail(c,CP_STORE_MISSING);}
 chosen=r[0]==CP_STORE_MISSING?1:0;
 if(!r[0]&&!r[1]){g0=ps_u32(c->wire[0]+12);g1=ps_u32(c->wire[1]+12);
  if(!ps_equal(c->wire[0]+20,c->wire[1]+20,132))return ps_fail(c,CP_STORE_CONFLICT);
  if(g0==g1){if(!ps_equal(c->wire[0],c->wire[1],CP_STORE_WIRE_BYTES))return ps_fail(c,CP_STORE_CONFLICT);}
  else if(g0>g1){if(g0-g1!=1)return ps_fail(c,CP_STORE_CONFLICT);}
  else{if(g1-g0!=1)return ps_fail(c,CP_STORE_CONFLICT);chosen=1;}
 }
 ps_decode(c,c->wire[chosen]);cp_crypto_wipe(c->wire,sizeof(c->wire));c->slot=chosen;c->read=read;c->write=write;c->user=user;c->active=1;return 0;
}
uint32_t cp_store_load(CP_PAIR_STORE*c,CP_STORE_READ r,CP_STORE_WRITE w,void*u){uint32_t absent;return ps_read(c,r,w,u,&absent);}
static uint32_t ps_commit(CP_PAIR_STORE*c){uint32_t slot=1-c->slot,g=c->generation+1,r;if(!g)return ps_fail(c,CP_STORE_LIMIT);ps_encode(c,c->wire[slot],g);r=c->write(c->user,slot,c->wire[slot],CP_STORE_WIRE_BYTES);if(r)return ps_fail(c,CP_STORE_IO);c->generation=g;c->slot=slot;cp_crypto_wipe(c->wire,sizeof(c->wire));return 0;}
uint32_t cp_store_provision(CP_PAIR_STORE*c,CP_STORE_READ r,CP_STORE_WRITE w,void*u,CP_PAIR_RANDOM random){uint32_t absent,result,i,at=0;uint8_t entropy[48];static const char hex[]="0123456789abcdef";
 if(!random)return CP_STORE_INVALID;result=ps_read(c,r,w,u,&absent);if(!absent)return result?result:CP_STORE_CONFLICT;
 cp_crypto_wipe(entropy,sizeof entropy);result=random(u,entropy,sizeof entropy);if(result){cp_crypto_wipe(entropy,sizeof entropy);return ps_fail(c,CP_STORE_IO);}
 ps_copy(c->identity.seed,entropy,32);entropy[38]=(entropy[38]&15)|64;entropy[40]=(entropy[40]&63)|128;
 for(i=32;i<48;i++){if(i==36||i==38||i==40||i==42)c->identity.id[at++]='-';c->identity.id[at++]=(uint8_t)hex[entropy[i]>>4];c->identity.id[at++]=(uint8_t)hex[entropy[i]&15];}
 cp_crypto_wipe(entropy,sizeof entropy);c->identity.id_bytes=at;c->read=r;c->write=w;c->user=u;c->active=1;c->slot=1;return ps_commit(c);
}
static int ps_find(CP_PAIR_STORE*c,const uint8_t*id,uint32_t bytes){uint32_t i;for(i=0;i<c->count;i++)if(c->controllers[i].bytes==bytes&&ps_equal(id,c->controllers[i].id,bytes))return (int)i;return -1;}
uint32_t cp_store_enroll(CP_PAIR_STORE*c,const uint8_t*id,uint32_t bytes,const uint8_t*key){int found;CP_STORE_CONTROLLER*q;if(!c||!key||!ps_id(id,bytes))return CP_STORE_INVALID;if(!c->active)return CP_STORE_CLOSED;found=ps_find(c,id,bytes);if(found>=0)return ps_equal(key,c->controllers[found].key,32)?0:CP_STORE_CONFLICT;if(c->count==8||c->generation==0xffffffffu)return CP_STORE_LIMIT;
 q=&c->controllers[c->count++];q->bytes=bytes;ps_copy(q->id,id,bytes);ps_copy(q->key,key,32);return ps_commit(c);
}
uint32_t cp_store_remove(CP_PAIR_STORE*c,const uint8_t*id,uint32_t bytes){int found;uint32_t i;if(!c||!ps_id(id,bytes))return CP_STORE_INVALID;if(!c->active)return CP_STORE_CLOSED;found=ps_find(c,id,bytes);if(found<0)return CP_STORE_MISSING;if(c->generation==0xffffffffu)return CP_STORE_LIMIT;
 for(i=(uint32_t)found;i+1<c->count;i++)ps_copy(&c->controllers[i],&c->controllers[i+1],sizeof(c->controllers[i]));cp_crypto_wipe(&c->controllers[--c->count],sizeof(c->controllers[0]));return ps_commit(c);
}
uint32_t cp_store_lookup(void*user,const uint8_t*id,uint32_t bytes,uint8_t*key){CP_PAIR_STORE*c=user;int found;if(key)cp_crypto_wipe(key,32);if(!key||!c||!ps_id(id,bytes))return CP_STORE_INVALID;if(!c->active)return CP_STORE_CLOSED;found=ps_find(c,id,bytes);if(found<0)return CP_STORE_MISSING;ps_copy(key,c->controllers[found].key,32);return 0;}
