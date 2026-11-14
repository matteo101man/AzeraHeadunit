/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI) */
#ifndef CP_CSM_CONTROL_H
#define CP_CSM_CONTROL_H
#include "csm.h"
enum{CP_CTRL_AUTH_NONE,CP_CTRL_CERT_PENDING,CP_CTRL_CERT_QUEUED,CP_CTRL_CERT_SENT,CP_CTRL_SIGN_PENDING,CP_CTRL_SIGN_QUEUED,CP_CTRL_SIGN_SENT,CP_CTRL_AUTH_OK,CP_CTRL_AUTH_FAILED};
enum{CP_CTRL_ID_NONE,CP_CTRL_ID_QUEUED,CP_CTRL_ID_SENT,CP_CTRL_ID_ACCEPTED,CP_CTRL_ID_REJECTED};
enum{CP_CTRL_CERTIFICATE=1,CP_CTRL_SIGNATURE=2};
typedef struct{uint32_t epoch,token,kind,bytes;uint8_t challenge[128];} CP_CTRL_JOB;
typedef struct{uint32_t epoch,active,auth,identification,error,next_token,output_token,output_kind,job_taken,deadline,rejected_fields,unknown_messages;CP_CTRL_JOB job;CP_CSM_IDENTITY identity;CP_CSM_BUILD output;} CP_CONTROL;
/* Init only zeroed/retired owner storage. Caller supplies an actual stable
 * accessory identity; no manufactured credentials or guessed power current.
 * One owner serializes calls. Job sequence survives retired-context reinit;
 * use a new epoch for a new device. This layer has no OS/crypto/provider code. */
uint32_t cp_control_init(CP_CONTROL*,const CP_CSM_IDENTITY*,uint32_t epoch);
/* Handle complete control-session CSM frames. WAIT leaves input unconsumed.
 * Other iAP2 sessions are owned by their respective higher layers. */
uint32_t cp_control_message(CP_CONTROL*,uint32_t epoch,const uint8_t*,uint32_t bytes,uint32_t now);
uint32_t cp_control_request(CP_CONTROL*,CP_CTRL_JOB*);
/* The owner calls an authorized authentication provider asynchronously, then
 * returns owned certificate/signature bytes with the same epoch/job token.
 * This does not validate the credential or imply real phone authentication. */
uint32_t cp_control_complete(CP_CONTROL*,uint32_t epoch,uint32_t token,const uint8_t*,uint32_t bytes,uint32_t now);
uint32_t cp_control_provider_failed(CP_CONTROL*,uint32_t epoch,uint32_t token,uint32_t now);
/* Peek/copy retains output until sent commits acceptance into the reliable
 * link's owned queue. Stop control/link after any ambiguous transport failure. */
uint32_t cp_control_output(CP_CONTROL*,uint8_t*,uint32_t capacity,uint32_t*bytes,uint32_t*token);
uint32_t cp_control_sent(CP_CONTROL*,uint32_t epoch,uint32_t token);
uint32_t cp_control_tick(CP_CONTROL*,uint32_t epoch,uint32_t now);
void cp_control_stop(CP_CONTROL*);
#endif
