/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI pair_setup.rs by Lasse Heitgres; see LICENSE/NOTICE. */
#include "pair-setup.h"
static void psu_copy(void*d,const void*s,uint32_t n){uint8_t*a=d;const uint8_t*b=s;while(n--)*a++=*b++;}
void cp_setup_stop(CP_PAIR_SETUP*c){uint32_t next;if(!c)return;next=c->next_token;cp_crypto_wipe(c,sizeof(*c));c->next_token=next;}
static uint32_t psu_dead(CP_PAIR_SETUP*c,uint32_t r){cp_setup_stop(c);c->state=CP_PS_FAILED;c->error=r;return r;}
static void psu_temporary(CP_PAIR_SETUP*c){cp_tlv8_clear(&c->scratch);cp_crypto_wipe(c->plain,sizeof(c->plain));cp_crypto_wipe(c->sealed,sizeof(c->sealed));cp_crypto_wipe(c->signed_data,sizeof(c->signed_data));cp_crypto_wipe(c->signature,sizeof(c->signature));cp_crypto_wipe(c->accessory_public,sizeof(c->accessory_public));cp_crypto_wipe(c->controller,sizeof(c->controller));cp_crypto_wipe(c->controller_key,sizeof(c->controller_key));c->controller_bytes=0;}
static uint32_t psu_queue(CP_PAIR_SETUP*c,const CP_TLV_ITEM*items,uint32_t count){uint32_t r;if(c->next_token==0xffffffffu)return psu_dead(c,CP_PS_LIMIT);r=cp_tlv8_encode(&c->scratch,items,count);if(r||c->scratch.bytes>sizeof(c->output))return psu_dead(c,CP_PS_LIMIT);c->output_bytes=c->scratch.bytes;psu_copy(c->output,c->scratch.data,c->output_bytes);cp_tlv8_clear(&c->scratch);c->token=++c->next_token;return 0;}
static uint32_t psu_error(CP_PAIR_SETUP*c,uint8_t state,uint32_t error){uint32_t epoch=c->epoch,deadline=c->deadline;uint8_t auth=2;CP_TLV_ITEM items[2]={{6,1,&state},{7,1,&auth}};cp_setup_stop(c);c->epoch=epoch;c->deadline=deadline;c->state=CP_PS_FAILED;c->error=error;return psu_queue(c,items,2);}
uint32_t cp_setup_begin(CP_PAIR_SETUP*c,uint32_t epoch,const CP_SETUP_CONFIG*cfg,uint32_t now){if(!c||!epoch||!cfg||c->epoch)return CP_PS_INVALID;
 cp_setup_stop(c);if(c->next_token==0xffffffffu)return psu_dead(c,CP_PS_LIMIT);if(!cfg->identity||!cfg->identity->id_bytes||cfg->identity->id_bytes>96||!cfg->code||!cfg->code_bytes||cfg->code_bytes>64||!cfg->random||!cfg->save)return CP_PS_INVALID;
 psu_copy(&c->identity,cfg->identity,sizeof(c->identity));psu_copy(c->code,cfg->code,cfg->code_bytes);c->code_bytes=cfg->code_bytes;c->random=cfg->random;c->save=cfg->save;c->user=cfg->user;c->epoch=epoch;c->state=CP_PS_READY;c->deadline=now+30000;return 0;
}
uint32_t cp_setup_tick(CP_PAIR_SETUP*c,uint32_t now){if(!c||!c->epoch)return CP_PS_INVALID;if(c->state==CP_PS_CLAIMED)return 0;if((int32_t)(now-c->deadline)>=0)return psu_dead(c,CP_PS_TIMEOUT);return 0;}
static uint32_t psu_m2(CP_PAIR_SETUP*c){uint8_t entropy[48],state=2;uint32_t n,r,i;const uint8_t*method,*flags;CP_TLV_ITEM items[3];
 if(c->state!=CP_PS_READY)return psu_error(c,2,CP_PS_AUTH);method=cp_tlv8_get(&c->scratch,0,&n);if(method&&(n!=1||method[0]))return psu_error(c,2,CP_PS_AUTH);
 flags=cp_tlv8_get(&c->scratch,19,&n);if(flags){if(!n||n>4)return psu_error(c,2,CP_PS_AUTH);for(i=0;i<n;i++)if(flags[i])return psu_error(c,2,CP_PS_AUTH);}
 cp_crypto_wipe(entropy,sizeof(entropy));r=c->random(c->user,entropy,48);if(!r)r=cp_srp_begin(&c->srp,(const uint8_t*)"Pair-Setup",10,c->code,c->code_bytes,entropy,entropy+16);cp_crypto_wipe(entropy,sizeof(entropy));cp_crypto_wipe(c->code,sizeof(c->code));c->code_bytes=0;c->random=0;
 if(r)return psu_error(c,2,CP_PS_AUTH);items[0]=(CP_TLV_ITEM){6,1,&state};items[1]=(CP_TLV_ITEM){3,384,c->srp.public_key};items[2]=(CP_TLV_ITEM){2,16,c->srp.salt};r=psu_queue(c,items,3);if(!r)c->state=CP_PS_REPLY2;return r;
}
static uint32_t psu_m4(CP_PAIR_SETUP*c){const uint8_t*public_key,*proof;uint32_t bytes,n,r;uint8_t state=4,server_proof[64];CP_TLV_ITEM items[2];
 if(c->state!=CP_PS_M3)return psu_error(c,4,CP_PS_AUTH);public_key=cp_tlv8_get(&c->scratch,3,&bytes);proof=cp_tlv8_get(&c->scratch,4,&n);if(!public_key||!proof||n!=64)return psu_error(c,4,CP_PS_AUTH);
 r=cp_srp_verify(&c->srp,public_key,bytes,proof);if(!r)r=cp_srp_claim(&c->srp,c->session_key,server_proof);if(r){cp_crypto_wipe(server_proof,64);return psu_error(c,4,CP_PS_AUTH);}
 r=cp_crypto_hkdf32(c->encrypt_key,c->session_key,64,(const uint8_t*)"Pair-Setup-Encrypt-Salt",23,(const uint8_t*)"Pair-Setup-Encrypt-Info",23);if(r){cp_crypto_wipe(server_proof,64);return psu_error(c,4,CP_PS_AUTH);}
 items[0]=(CP_TLV_ITEM){6,1,&state};items[1]=(CP_TLV_ITEM){4,64,server_proof};r=psu_queue(c,items,2);cp_crypto_wipe(server_proof,64);if(!r)c->state=CP_PS_REPLY4;return r;
}
static uint32_t psu_m6(CP_PAIR_SETUP*c){const uint8_t*sealed,*id,*key,*sig;uint32_t bytes,n,idn,keyn,sign,r,i;uint8_t state=6;CP_TLV_ITEM items[3],reply[2];
 if(c->state!=CP_PS_M5)return psu_error(c,6,CP_PS_AUTH);sealed=cp_tlv8_get(&c->scratch,5,&bytes);if(!sealed||cp_crypto_open(c->plain,sizeof(c->plain),&n,c->encrypt_key,(const uint8_t*)"\0\0\0\0PS-Msg05",0,0,sealed,bytes))return psu_error(c,6,CP_PS_AUTH);
 if(cp_tlv8_decode(&c->scratch,c->plain,n))return psu_error(c,6,CP_PS_AUTH);id=cp_tlv8_get(&c->scratch,1,&idn);key=cp_tlv8_get(&c->scratch,3,&keyn);sig=cp_tlv8_get(&c->scratch,10,&sign);
 if(!id||!idn||idn>96||!key||keyn!=32||!sig||sign!=64)return psu_error(c,6,CP_PS_AUTH);for(i=0;i<idn;i++)if(!id[i])return psu_error(c,6,CP_PS_AUTH);
 psu_copy(c->controller,id,idn);c->controller_bytes=idn;psu_copy(c->controller_key,key,32);
 r=cp_crypto_hkdf32(c->signed_data,c->session_key,64,(const uint8_t*)"Pair-Setup-Controller-Sign-Salt",31,(const uint8_t*)"Pair-Setup-Controller-Sign-Info",31);
 psu_copy(c->signed_data+32,id,idn);psu_copy(c->signed_data+32+idn,key,32);if(r||cp_crypto_ed_verify(sig,key,c->signed_data,64+idn))return psu_error(c,6,CP_PS_AUTH);
 r=cp_crypto_hkdf32(c->signed_data,c->session_key,64,(const uint8_t*)"Pair-Setup-Accessory-Sign-Salt",30,(const uint8_t*)"Pair-Setup-Accessory-Sign-Info",30);
 if(!r)r=cp_crypto_ed_public(c->accessory_public,c->identity.seed);psu_copy(c->signed_data+32,c->identity.id,c->identity.id_bytes);psu_copy(c->signed_data+32+c->identity.id_bytes,c->accessory_public,32);
 if(!r)r=cp_crypto_ed_sign(c->signature,c->identity.seed,c->signed_data,64+c->identity.id_bytes);if(r)return psu_error(c,6,CP_PS_AUTH);
 items[0]=(CP_TLV_ITEM){1,c->identity.id_bytes,c->identity.id};items[1]=(CP_TLV_ITEM){3,32,c->accessory_public};items[2]=(CP_TLV_ITEM){10,64,c->signature};r=cp_tlv8_encode(&c->scratch,items,3);
 if(!r)r=cp_crypto_seal(c->sealed,sizeof(c->sealed),&bytes,c->encrypt_key,(const uint8_t*)"\0\0\0\0PS-Msg06",0,0,c->scratch.data,c->scratch.bytes);if(r)return psu_error(c,6,CP_PS_AUTH);
 reply[0]=(CP_TLV_ITEM){6,1,&state};reply[1]=(CP_TLV_ITEM){5,bytes,c->sealed};r=psu_queue(c,reply,2);if(r)return r;
 /* Prepare a complete reply first; durable enrollment must succeed before it
  * can escape through output(). Save never observes an unverified signature. */
 if(c->save(c->user,c->controller,c->controller_bytes,c->controller_key))return psu_error(c,6,CP_PS_IO);
 psu_temporary(c);cp_crypto_wipe(c->encrypt_key,sizeof(c->encrypt_key));cp_crypto_wipe(&c->identity,sizeof(c->identity));c->save=0;c->user=0;c->state=CP_PS_REPLY6;return 0;
}
uint32_t cp_setup_handle(CP_PAIR_SETUP*c,uint32_t epoch,const uint8_t*p,uint32_t bytes,uint32_t now){const uint8_t*state;uint32_t n,r;if(!c||!epoch||c->epoch!=epoch)return CP_PS_STALE;r=cp_setup_tick(c,now);if(r)return r;if(c->output_bytes)return CP_PS_WAIT;if(c->state==CP_PS_FAILED||c->state==CP_PS_COMPLETE||c->state==CP_PS_CLAIMED)return CP_PS_INVALID;
 if(cp_tlv8_decode(&c->scratch,p,bytes))return psu_error(c,0,CP_PS_AUTH);state=cp_tlv8_get(&c->scratch,6,&n);if(!state||n!=1)return psu_error(c,0,CP_PS_AUTH);
 if(*state==1)r=psu_m2(c);else if(*state==3)r=psu_m4(c);else if(*state==5)r=psu_m6(c);else return psu_error(c,0,CP_PS_AUTH);
 if(!r&&!c->error)c->deadline=now+30000;return r;
}
uint32_t cp_setup_output(CP_PAIR_SETUP*c,uint32_t epoch,const uint8_t**p,uint32_t*n,uint32_t*token,uint32_t now){uint32_t r;if(p)*p=0;if(n)*n=0;if(token)*token=0;if(!c||!epoch||epoch!=c->epoch)return CP_PS_STALE;if(!p||!n||!token)return CP_PS_INVALID;r=cp_setup_tick(c,now);if(r)return r;if(!c->output_bytes)return CP_PS_WAIT;*p=c->output;*n=c->output_bytes;*token=c->token;return 0;}
uint32_t cp_setup_sent(CP_PAIR_SETUP*c,uint32_t epoch,uint32_t token,uint32_t now){uint32_t r;if(!c||!epoch||epoch!=c->epoch)return CP_PS_STALE;r=cp_setup_tick(c,now);if(r)return r;if(!token||token!=c->token||!c->output_bytes)return CP_PS_STALE;cp_crypto_wipe(c->output,sizeof(c->output));c->output_bytes=c->token=0;
 if(c->state==CP_PS_REPLY2)c->state=CP_PS_M3;else if(c->state==CP_PS_REPLY4)c->state=CP_PS_M5;else if(c->state==CP_PS_REPLY6){c->state=CP_PS_COMPLETE;c->deadline=now+10000;}else if(c->state==CP_PS_FAILED)cp_setup_stop(c);return 0;
}
uint32_t cp_setup_claim(CP_PAIR_SETUP*c,uint32_t epoch,uint8_t*key,uint32_t now){uint32_t r;if(key)cp_crypto_wipe(key,64);if(!c||!key||!epoch||c->epoch!=epoch)return CP_PS_STALE;r=cp_setup_tick(c,now);if(r)return r;if(c->state!=CP_PS_COMPLETE)return CP_PS_STALE;psu_copy(key,c->session_key,64);cp_crypto_wipe(c->session_key,64);c->state=CP_PS_CLAIMED;return 0;}
