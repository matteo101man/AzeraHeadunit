/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI) */
#ifndef CP_CE_IAP_H
#define CP_CE_IAP_H
#include "iap-link.h"
#include "ce-io.h"
enum{CP_IAPIO_OK,CP_IAPIO_WAIT,CP_IAPIO_INVALID,CP_IAPIO_IO,CP_IAPIO_LINK,CP_IAPIO_STALE};
typedef struct{
 CP_CE_IO*io;CP_IAP_LINK*link;uint32_t epoch,active,error,last_io;
 uint32_t tx_frames,rx_transfers,tx_bytes,rx_bytes,idle_timeouts,rx_size,rx_offset;
 uint8_t tx[CP_IAP_WIRE],rx[CPIO_BUFFER];
} CP_CE_IAP;
/* Zeroed adapter; link is initialized and IDLE, IO already bound/opened.
 * One owner calls step and consumes link events. IO/link/adapter storage and
 * USB device/module ownership must outlive all pending work and retirement. */
uint32_t cp_ce_iap_start(CP_CE_IAP*,CP_CE_IO*,CP_IAP_LINK*,uint32_t epoch,int initiate,uint32_t now);
uint32_t cp_ce_iap_step(CP_CE_IAP*,uint32_t now,uint32_t read_timeout,uint32_t write_timeout);
/* Stops protocol work and clears borrowed references. Does not close/free USB
 * IO: owner calls cp_ceio_close/reap only while device handles remain valid. */
void cp_ce_iap_stop(CP_CE_IAP*);
#endif
