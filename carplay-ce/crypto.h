/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_CRYPTO_H
#define CP_CRYPTO_H
#include <stdint.h>
enum {CP_CRYPTO_OK,CP_CRYPTO_INVALID,CP_CRYPTO_AUTH};
#define CP_CRYPTO_MAX 65536u
/* Single-call primitives using pinned, unchanged Monocypher 4.0.3.
 * Each variable input is bounded to MAX bytes. Fixed outputs require their
 * stated size. No input may overlap an output. Caller supplies real entropy
 * for secret keys/seeds; this module provides neither RNG nor pairing state.
 * Secrets, signatures and public keys are raw bytes; Ed25519 uses SHA-512.
 * Fixed outputs are erased on error; seed inputs are never modified. */
uint32_t cp_crypto_sha512(uint8_t out[64],const uint8_t*,uint32_t bytes);
uint32_t cp_crypto_hmac(uint8_t out[64],const uint8_t*key,uint32_t key_bytes,const uint8_t*,uint32_t bytes);
uint32_t cp_crypto_hkdf32(uint8_t out[32],const uint8_t*secret,uint32_t secret_bytes,const uint8_t*salt,uint32_t salt_bytes,const uint8_t*info,uint32_t info_bytes);
uint32_t cp_crypto_x_public(uint8_t out[32],const uint8_t secret[32]);
uint32_t cp_crypto_x_shared(uint8_t out[32],const uint8_t secret[32],const uint8_t peer[32]);
uint32_t cp_crypto_ed_public(uint8_t out[32],const uint8_t seed[32]);
uint32_t cp_crypto_ed_sign(uint8_t out[64],const uint8_t seed[32],const uint8_t*,uint32_t bytes);
uint32_t cp_crypto_ed_verify(const uint8_t signature[64],const uint8_t public_key[32],const uint8_t*,uint32_t bytes);
/* RFC 8439 IETF nonce (12 bytes), detached AD, output ciphertext || 16-byte tag.
 * Destination capacity <= MAX+16, allocated and writable in full. Every call
 * erases that capacity first, and reports zero output length on failure.
 * Open never exposes unauthenticated plaintext. Nonces must not repeat with a
 * key. A fresh backend context per call avoids the stream API's rekeying. */
uint32_t cp_crypto_seal(uint8_t*out,uint32_t capacity,uint32_t*out_bytes,const uint8_t key[32],const uint8_t nonce[12],const uint8_t*ad,uint32_t ad_bytes,const uint8_t*plain,uint32_t bytes);
uint32_t cp_crypto_open(uint8_t*out,uint32_t capacity,uint32_t*out_bytes,const uint8_t key[32],const uint8_t nonce[12],const uint8_t*ad,uint32_t ad_bytes,const uint8_t*sealed,uint32_t bytes);
void cp_crypto_wipe(void*,uint32_t bytes);
#endif
