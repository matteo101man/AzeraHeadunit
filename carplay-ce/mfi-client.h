/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI) */
#ifndef CP_MFI_CLIENT_H
#define CP_MFI_CLIENT_H
#include <stdint.h>
#define CP_MFI_MAX 8182u
enum{CP_MFI_OK,CP_MFI_WAIT,CP_MFI_INVALID,CP_MFI_LIMIT,CP_MFI_IO,CP_MFI_REMOTE,CP_MFI_TIMEOUT,CP_MFI_STALE,CP_MFI_DEAD};
enum{CP_MFI_IDLE,CP_MFI_CONNECTING,CP_MFI_WRITING,CP_MFI_HEADER,CP_MFI_BODY,CP_MFI_DONE,CP_MFI_FAILED,CP_MFI_STOPPED};
enum{CP_MFI_CERT=1,CP_MFI_SIGN=2,CP_MFI_PROTOCOL=3};
/* Nonblocking transport. OK/WAIT with accepted byte count are permitted.
 * Write copies its accepted prefix into owned storage. Read copies out.
 * IO/DEAD means failure/EOF; close must retire only this connection/lease.
 * The enclosing owner pumps its network backend and serializes every call. */
typedef struct{void*context;uint32_t(*open)(void*);uint32_t(*state)(void*);uint32_t(*write)(void*,const uint8_t*,uint32_t,uint32_t*);uint32_t(*read)(void*,uint8_t*,uint32_t,uint32_t*);void(*close)(void*);} CP_MFI_TRANSPORT;
typedef struct{CP_MFI_TRANSPORT transport;uint32_t bound,epoch,token,last_token,operation,state,error,opened,deadline,request_bytes,request_offset,header_bytes,response_bytes,response_offset,remote_status,sent_bytes,received_bytes;uint8_t request[131],header[3],response[CP_MFI_MAX];} CP_MFI_CLIENT;
/* Zeroed/retired context. Explicitly configured authorized provider transport;
 * no discovery, fabricated credentials, fallback, or automatic request retry. */
uint32_t cp_mfi_bind(CP_MFI_CLIENT*,const CP_MFI_TRANSPORT*,uint32_t epoch);
uint32_t cp_mfi_start(CP_MFI_CLIENT*,uint32_t epoch,uint32_t token,uint32_t operation,const uint8_t*challenge,uint32_t bytes,uint32_t now);
uint32_t cp_mfi_step(CP_MFI_CLIENT*,uint32_t epoch,uint32_t now);
uint32_t cp_mfi_take(CP_MFI_CLIENT*,uint32_t epoch,uint32_t token,uint8_t*,uint32_t capacity,uint32_t*bytes);
/* Retires connection and clears all borrowed transport references and bytes. */
void cp_mfi_stop(CP_MFI_CLIENT*);
#endif
