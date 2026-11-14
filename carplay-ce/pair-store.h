/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_PAIR_STORE_H
#define CP_PAIR_STORE_H
#include "pair-verify.h"
#define CP_STORE_CONTROLLERS 8u
#define CP_STORE_WIRE_BYTES 1280u
enum {CP_STORE_OK,CP_STORE_INVALID,CP_STORE_MISSING,CP_STORE_IO,CP_STORE_CORRUPT,CP_STORE_CONFLICT,CP_STORE_LIMIT,CP_STORE_CLOSED};
/* read: OK plus exact bytes, MISSING only for absent files, IO otherwise.
 * write: OK only after ALL bytes are durably written and the handle closed.
 * Slot 0/1 are exclusively owned by this serialized store. Never write the
 * active slot. Callbacks are synchronous, retain nothing, and must outlive it.
 * Failed writes may have changed storage: the store retires until reloaded. */
typedef uint32_t (*CP_STORE_READ)(void*,uint32_t slot,uint8_t*,uint32_t capacity,uint32_t*bytes);
typedef uint32_t (*CP_STORE_WRITE)(void*,uint32_t slot,const uint8_t*,uint32_t bytes);
typedef struct {uint32_t bytes;uint8_t id[96],key[32];} CP_STORE_CONTROLLER;
typedef struct {
 uint32_t active,slot,generation,count;CP_PAIR_IDENTITY identity;
 CP_STORE_CONTROLLER controllers[CP_STORE_CONTROLLERS];
 CP_STORE_READ read;CP_STORE_WRITE write;void*user;
 uint8_t wire[2][CP_STORE_WIRE_BYTES];
} CP_PAIR_STORE;
/* Initially zeroed/retired storage; no inputs/output buffers may alias it.
 * Load never generates a replacement identity. Any malformed existing slot or
 * read failure closes the store. A higher valid generation wins, provided the
 * identity is unchanged and generations are adjacent (or identical bytes).
 * Provision is explicit and allowed ONLY when both slots are absent. */
uint32_t cp_store_load(CP_PAIR_STORE*,CP_STORE_READ,CP_STORE_WRITE,void*);
uint32_t cp_store_provision(CP_PAIR_STORE*,CP_STORE_READ,CP_STORE_WRITE,void*,CP_PAIR_RANDOM);
/* Call only after authenticated enrollment/local user authorization. This is
 * NOT an enrollment endpoint. Existing IDs cannot silently change keys.
 * Revocation callers must also terminate live sessions for that controller.
 * On uncertain I/O failure, retire dependent sessions and reload before reuse.
 * All successful mutations persist before becoming available to lookup. */
uint32_t cp_store_enroll(CP_PAIR_STORE*,const uint8_t*id,uint32_t bytes,const uint8_t key[32]);
uint32_t cp_store_remove(CP_PAIR_STORE*,const uint8_t*id,uint32_t bytes);
/* Directly matches CP_PAIR_LOOKUP. Clears output on every failure. */
uint32_t cp_store_lookup(void*,const uint8_t*id,uint32_t bytes,uint8_t key[32]);
void cp_store_stop(CP_PAIR_STORE*);
/* Fixed little-endian, versioned SHA-512 checksum format. Checksum detects
 * corruption, NOT adversarial edits/rollback. Seed is plaintext: storage must
 * be private, not exposed by the PC file server. Physical secure storage and
 * entropy quality are separate target requirements. No secrets survive stop. */
#endif
