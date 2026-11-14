/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_HOST_CONFIG_H
#define CP_HOST_CONFIG_H
#include <stdint.h>
#define CP_HOST_KEY ((const uint16_t*)L"Software\\AzeraHeadunit\\CarPlay\\v1")
#define CP_HOST_MUTEX ((const uint16_t*)L"AzeraCarPlay.Host.Configuration.v1")
#define CP_HOST_STOP ((const uint16_t*)L"AzeraCarPlay.Host.Stop.v1")
#define CP_HOST_STARTED ((const uint16_t*)L"AzeraCarPlay.Host.Started.v1")
enum {CP_HOST_OK,CP_HOST_INVALID,CP_HOST_IO};
/* BackendFlags describe explicit operator configuration, not authentication
 * success: bit 0 USB receiver configured, bit 1 authentication provider
 * configured. Enabled defaults to zero. Configuration writers must hold the
 * host configuration mutex; stop the host before changing these values. */
typedef struct {uint32_t enabled,backend_flags;uint16_t store_directory[220];} CP_HOST_CONFIG;
typedef struct {void*key;uint32_t os_error;} CP_HOST_CONFIG_READER;
uint32_t cp_host_config_valid(const CP_HOST_CONFIG*);
uint32_t cp_ce_host_config_read(CP_HOST_CONFIG_READER*,CP_HOST_CONFIG*);
uint32_t cp_ce_host_config_close(CP_HOST_CONFIG_READER*);
#endif
