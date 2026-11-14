/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_CE_IO_H
#define CP_CE_IO_H
#include <stdint.h>
typedef void *CPIO_HANDLE;
typedef struct {uint32_t bytes;void*fn[42];} CP_CE_FUNCS;
typedef struct __attribute__((packed)) {uint8_t type,request;uint16_t value,index,length;} CPIO_REQUEST;
enum {CPIO_OK=0,CPIO_INVALID=1,CPIO_BUSY=2,CPIO_IO=3,CPIO_CANCELLED=4,CPIO_TIMEOUT=5,CPIO_RETAINED=6,CPIO_NOT_READY=7};
enum {CPIO_BUFFER=32768,CPIO_CONTROL=4096};
typedef struct {
 uint32_t magic;volatile int32_t busy,cancelled;
 CP_CE_FUNCS api;CPIO_HANDLE device,in_pipe,out_pipe,pending;
 uint32_t epoch,error,last_bytes,requested,aborting,retained,opened;
 uint8_t in_desc[7],out_desc[7];CPIO_REQUEST request;
 uint8_t control[CPIO_CONTROL],rx[CPIO_BUFFER],tx[CPIO_BUFFER];
} CP_CE_IO;
/* Fixed storage must outlive all transfers. The USB owner keeps its DLL and
 * device/API table alive, serializes attach/close, and supplies cancellation
 * before stack handle destruction. These functions do not claim a device,
 * register notifications or make a freed handle safe. Full USBDeviceAttach /
 * disconnect ownership belongs to the enclosing client driver.
 * Never memset/reinitialize a live context, including after a timeout.
 * cp_ceio_close/reap returning RETAINED means preserve the entire context.
 * Only cancel/quiesce may be called concurrently. Other calls return BUSY on overlap.
 * Read/control output is copied only after successful transfer closure. */
uint32_t cp_ceio_bind(CP_CE_IO*,CPIO_HANDLE,const CP_CE_FUNCS*,uint32_t epoch);
uint32_t cp_ceio_open(CP_CE_IO*,const uint8_t in_descriptor[7],const uint8_t out_descriptor[7]);
uint32_t cp_ceio_write(CP_CE_IO*,const uint8_t*,uint32_t length,uint32_t timeout);
uint32_t cp_ceio_read(CP_CE_IO*,uint8_t*,uint32_t capacity,uint32_t timeout,uint32_t*received);
/* Use a dedicated bound context for interrupt notifications. It owns one IN
 * pipe and the same retained/cancelled transfer storage. Bulk operations refuse
 * this mode. The enclosing device owner coordinates all contexts at unplug. */
uint32_t cp_ceio_open_interrupt(CP_CE_IO*,const uint8_t in_descriptor[7]);
uint32_t cp_ceio_interrupt_read(CP_CE_IO*,uint8_t*,uint32_t capacity,uint32_t timeout,uint32_t*received);
uint32_t cp_ceio_control(CP_CE_IO*,const CPIO_REQUEST*,uint8_t*,uint32_t capacity,uint32_t timeout,uint32_t*received);
uint32_t cp_ceio_expose_carplay(CP_CE_IO*,uint32_t timeout,uint32_t*reply);
uint32_t cp_ceio_set_alt(CP_CE_IO*,uint32_t interface_number,uint32_t alt,uint32_t timeout);
void cp_ceio_cancel(CP_CE_IO*);
/* Early-removal owner handoff. Stop issuing work, quiesce, then join the worker
 * before returning from the patched USBD removal callback. Unlike ordinary
 * cancel, an active call retains its native transfer for callback-thread
 * retirement and publishes no payload. The context and DLL must remain alive.
 * This does not make stock USBD's late notification safe. */
void cp_ceio_quiesce(CP_CE_IO*);
uint32_t cp_ceio_close(CP_CE_IO*);
uint32_t cp_ceio_reap(CP_CE_IO*);
#endif
