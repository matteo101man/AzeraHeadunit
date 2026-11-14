/* Deterministic SRP fixture; production arithmetic is linked unchanged. */
#include "srp.h"
#include <stddef.h>
CP_SRP owner;
uint8_t identity[65],password[65],salt[16],secret[32],client[385],proof[64],key[64],server[64];
uint32_t identity_bytes=10,password_bytes=4,client_bytes=384;
const uint8_t*observed;
uint32_t Run(uint32_t op){uint32_t i,any=0;switch(op){
 case 0:return cp_srp_begin(&owner,identity,identity_bytes,password,password_bytes,salt,secret);
 case 1:return cp_srp_verify(&owner,client,client_bytes,proof);
 case 2:return cp_srp_claim(&owner,key,server);
 case 3:cp_srp_stop(&owner);return 0;
 case 4:return sizeof(owner);
 case 5:for(i=0;i<sizeof(owner);i++)any|=((uint8_t*)&owner)[i];return !any;
 case 6:for(i=4;i<offsetof(CP_SRP,session_key);i++)any|=((uint8_t*)&owner)[i];return !any;
 case 7:observed=owner.public_key;return 0;
 }return 99;}
