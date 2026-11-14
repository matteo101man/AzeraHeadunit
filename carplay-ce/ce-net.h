/* SPDX-License-Identifier: GPL-3.0-or-later
 * CE NDIS4 frame bridge. Target ABI is the measured original Azera ROM.
 * The owner creates these named objects before registering the adapter. */
#ifndef CP_CE_NET_H
#define CP_CE_NET_H
#include <stdint.h>
typedef void* CPNH;
typedef uint16_t CPNW;
#define NW(s) ((const CPNW*)L##s)
#define CPN_MAGIC 0x4e435041u
#define CPN_SLOTS 16u
#define CPN_FRAME 1514u
#define CPN_MAP NW("AzeraCarPlay.Ncm.Frames.v1")
#define CPN_LOCK NW("AzeraCarPlay.Ncm.Lock.v1")
#define CPN_EVENT NW("AzeraCarPlay.Ncm.Receive.v1")
typedef struct{uint32_t bytes;uint8_t data[1516];} CP_NET_FRAME;
typedef struct{uint32_t read,write;CP_NET_FRAME frames[CPN_SLOTS];} CP_NET_RING;
typedef struct{
 uint32_t magic,size,version,epoch,online,heartbeat;
 uint8_t mac[6],reserved[2];
 uint32_t initialized,halted,queries,sets,tx_ok,rx_ok,tx_full,rx_drop,last_oid,last_status;
 CP_NET_RING tx,rx;
} CP_NET_SHARED;
_Static_assert(sizeof(CP_NET_SHARED)==48728,"CE frame mailbox ABI");
/* Ring metadata and frame data always require the named mutex. No borrowed
 * NDIS/USB pointers cross this boundary. Full queues apply backpressure. */
static void cpn_copy(void*d,const void*s,uint32_t n){uint32_t i;for(i=0;i<n;i++)((uint8_t*)d)[i]=((const uint8_t*)s)[i];}
static void cpn_zero(void*d,uint32_t n){uint32_t i;for(i=0;i<n;i++)((uint8_t*)d)[i]=0;}
static int cpn_put(CP_NET_RING*r,const void*frame,uint32_t n){CP_NET_FRAME*f;
 if(n<14||n>CPN_FRAME||r->write-r->read>=CPN_SLOTS)return 0;
 f=&r->frames[r->write%CPN_SLOTS];cpn_copy(f->data,frame,n);f->bytes=n;r->write++;return 1;}
static uint32_t cpn_get(CP_NET_RING*r,void*frame){CP_NET_FRAME*f;uint32_t n;
 if(r->write==r->read)return 0;if(r->write-r->read>CPN_SLOTS)return 0;
 f=&r->frames[r->read%CPN_SLOTS];n=f->bytes;
 if(n>=14&&n<=CPN_FRAME)cpn_copy(frame,f->data,n);else n=0;
 r->read++;return n;}
extern CPNH CreateFileMappingW(CPNH,void*,uint32_t,uint32_t,uint32_t,const CPNW*);
extern void* MapViewOfFile(CPNH,uint32_t,uint32_t,uint32_t,uint32_t);
extern int UnmapViewOfFile(void*);
extern CPNH CreateMutexW(void*,int,const CPNW*);
extern int ReleaseMutex(CPNH);
extern CPNH CreateEventW(void*,int,int,const CPNW*);
extern int EventModify(CPNH,uint32_t);
extern uint32_t WaitForSingleObject(CPNH,uint32_t);
extern CPNH CreateThread(void*,uint32_t,uint32_t(*)(void*),void*,uint32_t,uint32_t*);
extern int CloseHandle(CPNH);
extern uint32_t GetTickCount(void);
extern uint32_t GetLastError(void);
extern void Sleep(uint32_t);
extern CPNH LoadLibraryW(const CPNW*);
extern void* GetProcAddressW(CPNH,const CPNW*);
extern int FreeLibrary(CPNH);
#endif
