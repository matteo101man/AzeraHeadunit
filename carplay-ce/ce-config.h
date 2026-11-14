/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_CE_CONFIG_H
#define CP_CE_CONFIG_H
#include <stdint.h>
enum {
 CP_CFG_OK=0, CP_CFG_INVALID=1, CP_CFG_BUSY=2, CP_CFG_IO=3,
 CP_CFG_CONFLICT=4, CP_CFG_BAD_JOURNAL=5, CP_CFG_TOO_LARGE=6
};
/* These APIs only change the exact VID/PID/release enumeration preference.
 * They do not register a driver, reset a device or select an active config.
 * The USB owner must quiesce, expose config 6 and re-enumerate separately.
 * A durable recovery record precedes the preference write. Restore refuses
 * to overwrite a later foreign edit. All operations serialize on a CE mutex.
 * Identity is model/firmware scoped: the CE lookup cannot distinguish serials. */
uint32_t cp_ce_config_enable(uint32_t pid,uint32_t release);
uint32_t cp_ce_config_restore(uint32_t pid,uint32_t release);
#endif
