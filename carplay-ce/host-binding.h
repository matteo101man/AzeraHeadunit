/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_HOST_BINDING_H
#define CP_HOST_BINDING_H
#include "host-config.h"
#include "app-control.h"
#define CP_HOST_BINDING_MAP ((const uint16_t*)L"AzeraCarPlay.Host.Binding.v1")
#define CP_HOST_BINDING_GATE ((const uint16_t*)L"AzeraCarPlay.Host.Binding.Gate.v1")
/* Private, pointer-free configuration. No identity or controller keys. */
typedef struct {uint32_t magic,bytes,version,session;CP_HOST_CONFIG config;} CP_HOST_DESCRIPTOR;
typedef struct {void*mapping,*mutex;CP_HOST_DESCRIPTOR*shared;uint32_t session,owner,locked;} CP_CE_HOST_BINDING;
/* Publish only while owning CP_HOST_MUTEX. Session is the resident generation.
 * Clear/close before requesting resident shutdown. Readers must subsequently
 * attach to that exact service generation, before any USB or store operation. */
uint32_t cp_ce_host_binding_publish(CP_CE_HOST_BINDING*,uint32_t,const CP_HOST_CONFIG*);
uint32_t cp_ce_host_binding_read(CP_CE_HOST_BINDING*,uint32_t,CP_HOST_CONFIG*);
uint32_t cp_ce_host_binding_close(CP_CE_HOST_BINDING*);
#endif
