/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_SESSION_ROUTE_H
#define CP_SESSION_ROUTE_H
#include "csm-iap.h"
#include "session-control.h"
/* Initialize caller-owned registration before binding; never overwrite a live
 * registration. Session and registration outlive the bridge's stop callback. */
uint32_t cp_session_route_init(CP_CSM_ROUTE*,CP_SESSION_CONTROL*);
#endif
