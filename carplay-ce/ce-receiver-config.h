/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_CE_RECEIVER_CONFIG_H
#define CP_CE_RECEIVER_CONFIG_H
#include "host-binding.h"
#include "service-receiver.h"
/* Join the current resident generation and obtain its immutable configuration.
 * No USB IO, provisioning or backend claim occurs. Caller closes the binding,
 * loads the existing store at config.store_directory, then activates this same
 * backend bus with cp_service_backend_activate. On failure retire the backend
 * and close the binding; failed closes retain ownership for retry. */
uint32_t cp_ce_receiver_config(CP_SERVICE_BACKEND*,CP_CE_HOST_BINDING*,CP_HOST_CONFIG*,uint32_t now);
#endif
