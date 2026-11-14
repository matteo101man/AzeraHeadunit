/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres; see LICENSE/NOTICE. */
#ifndef CP_SRP_H
#define CP_SRP_H
#include "crypto.h"
enum {CP_SRP_OK,CP_SRP_INVALID,CP_SRP_AUTH};
enum {CP_SRP_OFF,CP_SRP_READY,CP_SRP_VERIFIED};
typedef struct {
 uint32_t state;uint8_t salt[16],private_key[32],public_key[384],identity_hash[64];
 uint16_t n[206],v[206],a[206],x[206],y[206],z[206],tmp[6800];
 uint8_t scratch[1024],digest[64],session_key[64],server_proof[64];
} CP_SRP;
/* Serialized bounded SRP-6a server, 3072-bit group, g=5 and SHA512, matching
 * LIVI's minimal shared-secret hash encoding. Allocate outside small CE stacks.
 * Context initially zeroed/retired, all inputs/outputs disjoint from context.
 * Caller supplies a FRESH salt and nonzero 32-byte cryptographic secret on
 * every start, owns scheduling/deadlines and erases that input secret afterward.
 * Identity/password each 1..64 bytes. No entropy, transport or enrollment here.
 * Begin refuses an active context; stop explicitly before starting another.
 * Group/public values are exactly 384-byte big-endian padded encodings. */
uint32_t cp_srp_begin(CP_SRP*,const uint8_t*identity,uint32_t identity_bytes,const uint8_t*password,uint32_t password_bytes,const uint8_t salt[16],const uint8_t secret[32]);
/* Accept 1..384-byte A strictly in 1..N-1 and a 64-byte client proof. Invalid
 * input or wrong proof retires all state; retries require a fresh exchange.
 * Success erases salt/private/verifier/workspace and retains only key/proof. */
uint32_t cp_srp_verify(CP_SRP*,const uint8_t*client_public,uint32_t bytes,const uint8_t client_proof[64]);
/* One-time transfer. Both 64-byte outputs are cleared on failure. Success
 * erases this context; callers must retain no unused secret copies. */
uint32_t cp_srp_claim(CP_SRP*,uint8_t session_key[64],uint8_t server_proof[64]);
void cp_srp_stop(CP_SRP*);
#endif
