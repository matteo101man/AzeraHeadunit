/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI pair_verify.rs by Lasse Heitgres. Bounded owner adaptation. */
#include "pair-verify.h"
static void pv_copy(uint8_t*d,const uint8_t*s,uint32_t n){uint32_t i;for(i=0;i<n;i++)d[i]=s[i];}
void cp_pair_verify_stop(CP_PAIR_VERIFY*c){uint32_t next;if(!c)return;next=c->next_token;cp_crypto_wipe(c,sizeof(*c));c->next_token=next;}
static uint32_t pv_dead(CP_PAIR_VERIFY*c,uint32_t error){cp_pair_verify_stop(c);c->state=CP_PV_FAILED;c->error=error;return error;}
uint32_t cp_pair_verify_begin(CP_PAIR_VERIFY*c,uint32_t epoch,uint32_t now){if(!c||!epoch||c->epoch)return CP_PV_INVALID;cp_pair_verify_stop(c);if(c->next_token==0xffffffffu)return pv_dead(c,CP_PV_LIMIT);c->epoch=epoch;c->state=CP_PV_READY;c->deadline=now+10000;return 0;}
uint32_t cp_pair_verify_tick(CP_PAIR_VERIFY*c,uint32_t now){if(!c||!c->epoch)return CP_PV_INVALID;if(c->state==CP_PV_VERIFIED||c->state==CP_PV_CLAIMED)return 0;if((int32_t)(now-c->deadline)>=0)return pv_dead(c,CP_PV_TIMEOUT);return 0;}
static uint32_t pv_queue(CP_PAIR_VERIFY*c,const CP_TLV_ITEM*items,uint32_t count){uint32_t r;if(c->next_token==0xffffffffu)return pv_dead(c,CP_PV_LIMIT);r=cp_tlv8_encode(&c->scratch,items,count);if(r||c->scratch.bytes>sizeof c->output)return pv_dead(c,CP_PV_LIMIT);c->output_bytes=c->scratch.bytes;pv_copy(c->output,c->scratch.data,c->output_bytes);cp_tlv8_clear(&c->scratch);c->token=++c->next_token;return 0;}
static void pv_temporary(CP_PAIR_VERIFY*c){cp_tlv8_clear(&c->scratch);cp_crypto_wipe(c->plain,sizeof c->plain);cp_crypto_wipe(c->sealed,sizeof c->sealed);cp_crypto_wipe(c->signed_data,sizeof c->signed_data);}
static uint32_t pv_error(CP_PAIR_VERIFY*c,uint8_t state){uint8_t auth=2;CP_TLV_ITEM items[2]={{6,1,&state},{7,1,&auth}};uint32_t epoch=c->epoch,deadline=c->deadline;cp_pair_verify_stop(c);c->epoch=epoch;c->deadline=deadline;c->state=CP_PV_FAILED;c->error=CP_PV_AUTH;return pv_queue(c,items,2);}
static int pv_transcript(CP_PAIR_VERIFY*c,const uint8_t*p,uint32_t n){if(n>sizeof c->transcript-c->transcript_bytes)return 0;pv_copy(c->transcript+c->transcript_bytes,p,n);c->transcript_bytes+=n;return 1;}
static uint32_t pv_m2(CP_PAIR_VERIFY*c,const CP_PAIR_IDENTITY*id,CP_PAIR_RANDOM random,void*user,const uint8_t*client,uint32_t bytes){uint8_t private_key[32],signature[64],state=2;uint32_t n,r=0;CP_TLV_ITEM sub[2],reply[3];
 /* A restart revokes every previous handshake/key before generating M2. */
 cp_crypto_wipe(c->own,32*6);cp_crypto_wipe(c->controller,sizeof c->controller);c->controller_bytes=0;c->transcript_bytes=0;cp_crypto_wipe(c->transcript,sizeof c->transcript);
 if(!client)return pv_error(c,2);if(bytes!=32)return pv_error(c,1);pv_copy(c->peer,client,32);
 if(!id||!id->id_bytes||id->id_bytes>96||!random)return pv_error(c,2);
 cp_crypto_wipe(private_key,sizeof private_key);cp_crypto_wipe(signature,sizeof signature);
 if(random(user,private_key,32)||cp_crypto_x_public(c->own,private_key)||cp_crypto_x_shared(c->shared,private_key,c->peer))r=1;
 cp_crypto_wipe(private_key,sizeof private_key);
 if(!r)r=cp_crypto_hkdf32(c->encrypt_key,c->shared,32,(const uint8_t*)"Pair-Verify-Encrypt-Salt",24,(const uint8_t*)"Pair-Verify-Encrypt-Info",24);
 if(!r){pv_copy(c->signed_data,c->own,32);pv_copy(c->signed_data+32,id->id,id->id_bytes);pv_copy(c->signed_data+32+id->id_bytes,c->peer,32);r=cp_crypto_ed_sign(signature,id->seed,c->signed_data,64+id->id_bytes);}
 sub[0]=(CP_TLV_ITEM){1,id->id_bytes,id->id};sub[1]=(CP_TLV_ITEM){10,64,signature};
 if(!r)r=cp_tlv8_encode(&c->scratch,sub,2);
 if(!r)r=cp_crypto_seal(c->sealed,sizeof c->sealed,&n,c->encrypt_key,(const uint8_t*)"\0\0\0\0PV-Msg02",0,0,c->scratch.data,c->scratch.bytes);
 cp_crypto_wipe(signature,sizeof signature);if(r)return pv_error(c,1);
 reply[0]=(CP_TLV_ITEM){6,1,&state};reply[1]=(CP_TLV_ITEM){3,32,c->own};reply[2]=(CP_TLV_ITEM){5,n,c->sealed};r=pv_queue(c,reply,3);pv_temporary(c);if(!r)c->state=CP_PV_M3;return r;
}
static uint32_t pv_m4(CP_PAIR_VERIFY*c,CP_PAIR_LOOKUP lookup,void*user,const uint8_t*sealed,uint32_t bytes){const uint8_t*id,*sig;uint8_t pub[32],state=4;uint32_t n,idn,sign,r;CP_TLV_ITEM reply={6,1,&state};
 if(c->state!=CP_PV_M3||!sealed)return pv_error(c,4);
 r=cp_crypto_open(c->plain,sizeof c->plain,&n,c->encrypt_key,(const uint8_t*)"\0\0\0\0PV-Msg03",0,0,sealed,bytes);if(r)return pv_error(c,3);
 if(cp_tlv8_decode(&c->scratch,c->plain,n))return pv_error(c,4);id=cp_tlv8_get(&c->scratch,1,&idn);sig=cp_tlv8_get(&c->scratch,10,&sign);
 if(!id||!idn||idn>96||!sig||sign!=64||!lookup)return pv_error(c,4);
 cp_crypto_wipe(pub,32);r=lookup(user,id,idn,pub);
 if(!r){pv_copy(c->signed_data,c->peer,32);pv_copy(c->signed_data+32,id,idn);pv_copy(c->signed_data+32+idn,c->own,32);r=cp_crypto_ed_verify(sig,pub,c->signed_data,64+idn);}
 cp_crypto_wipe(pub,32);if(r)return pv_error(c,4);pv_copy(c->controller,id,idn);c->controller_bytes=idn;
 r=cp_crypto_hkdf32(c->read_key,c->shared,32,(const uint8_t*)"Control-Salt",12,(const uint8_t*)"Control-Write-Encryption-Key",28);
 if(!r)r=cp_crypto_hkdf32(c->write_key,c->shared,32,(const uint8_t*)"Control-Salt",12,(const uint8_t*)"Control-Read-Encryption-Key",27);
 if(r)return pv_error(c,4);r=pv_queue(c,&reply,1);pv_temporary(c);if(!r)c->state=CP_PV_REPLY4;return r;
}
uint32_t cp_pair_verify_handle(CP_PAIR_VERIFY*c,uint32_t epoch,const uint8_t*p,uint32_t bytes,const CP_PAIR_IDENTITY*id,CP_PAIR_RANDOM random,CP_PAIR_LOOKUP lookup,void*user,uint32_t now){const uint8_t*state,*value;uint32_t n,r;if(!c||!epoch||epoch!=c->epoch)return CP_PV_STALE;
 r=cp_pair_verify_tick(c,now);if(r)return r;if(c->output_bytes)return CP_PV_WAIT;if(c->state==CP_PV_VERIFIED||c->state==CP_PV_CLAIMED||c->state==CP_PV_FAILED)return CP_PV_INVALID;
 if(cp_tlv8_decode(&c->scratch,p,bytes))return pv_error(c,0);state=cp_tlv8_get(&c->scratch,6,&n);if(!state||n!=1)return pv_error(c,0);
 if(*state==1){value=cp_tlv8_get(&c->scratch,3,&n);r=pv_m2(c,id,random,user,value,n);}
 else if(*state==3){value=cp_tlv8_get(&c->scratch,5,&n);r=pv_m4(c,lookup,user,value,n);}
 else return pv_error(c,*state);
 if(!r&&!c->error){if(!pv_transcript(c,p,bytes)||!pv_transcript(c,c->output,c->output_bytes))return pv_dead(c,CP_PV_LIMIT);c->deadline=now+10000;}
 return r;
}
uint32_t cp_pair_verify_output(CP_PAIR_VERIFY*c,uint32_t epoch,const uint8_t**p,uint32_t*n,uint32_t*token,uint32_t now){uint32_t r;if(p)*p=0;if(n)*n=0;if(token)*token=0;if(!c||epoch!=c->epoch||!epoch)return CP_PV_STALE;if(!p||!n||!token)return CP_PV_INVALID;r=cp_pair_verify_tick(c,now);if(r)return r;if(!c->output_bytes)return CP_PV_WAIT;*p=c->output;*n=c->output_bytes;*token=c->token;return 0;}
uint32_t cp_pair_verify_sent(CP_PAIR_VERIFY*c,uint32_t epoch,uint32_t token,uint32_t now){uint32_t r;if(!c||epoch!=c->epoch||!epoch)return CP_PV_STALE;r=cp_pair_verify_tick(c,now);if(r)return r;if(!token||token!=c->token||!c->output_bytes)return CP_PV_STALE;cp_crypto_wipe(c->output,sizeof c->output);c->output_bytes=c->token=0;if(c->state==CP_PV_REPLY4){c->state=CP_PV_VERIFIED;cp_crypto_wipe(c->encrypt_key,32);}else if(c->state==CP_PV_FAILED)cp_pair_verify_stop(c);return 0;}
uint32_t cp_pair_verify_keys(CP_PAIR_VERIFY*c,uint32_t epoch,uint8_t*read,uint8_t*write){if(!c||!epoch||epoch!=c->epoch||c->state!=CP_PV_VERIFIED||!read||!write){cp_crypto_wipe(read,32);cp_crypto_wipe(write,32);return CP_PV_STALE;}pv_copy(read,c->read_key,32);pv_copy(write,c->write_key,32);return 0;}
uint32_t cp_pair_verify_claim_keys(CP_PAIR_VERIFY*c,uint32_t epoch,uint8_t*read,uint8_t*write){uint32_t r=cp_pair_verify_keys(c,epoch,read,write);if(r)return r;cp_crypto_wipe(c->read_key,32);cp_crypto_wipe(c->write_key,32);c->state=CP_PV_CLAIMED;return 0;}
