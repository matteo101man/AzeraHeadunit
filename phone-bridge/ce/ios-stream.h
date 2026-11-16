#ifndef AZERA_IOS_STREAM_H
#define AZERA_IOS_STREAM_H
#include "../../iphone-usb/core/wire.h"
#include "../../pc-access/channel.h"
enum{IOS_STREAM_OK,IOS_STREAM_IO_ERROR,IOS_STREAM_INVALID,IOS_STREAM_AUTH,IOS_STREAM_STALE};
typedef struct {void*context;int(*read)(void*,uint8_t*,uint32_t,uint32_t*);int(*write)(void*,const uint8_t*,uint32_t,uint32_t*);int(*random)(void*,uint8_t*,uint32_t);uint32_t(*clock)(void*);const uint32_t*lease;} IOS_STREAM_IO;
typedef struct {IOS_STREAM_IO io;IPMux mux;AZPC_CHANNEL channel;uint32_t epoch,active,error,payload_at,payload_bytes,packet_bytes,received_records,sent_records;uint8_t packet[IP_PACKET_MAX],tx[4096],record[AZPC_FRAME_MAX+28];} IOS_STREAM;
/* One serialized native USBmux connection, app ports 32414/32415 only. Caller
 * has already enumerated the actual interface and owns bounded cancellable USB
 * transfers. Each callback is synchronous and must retain failed OS ownership
 * itself. Production callbacks must enforce deadlines even inside a blocked OS
 * call; this library checks 10s progress bounds between calls. Fresh native RNG,
 * random PSK and independent local consent are prerequisites. No lockdown/MFi,
 * QuickTime mode switch, microphone or implicit factory audio acquisition.
 * read_record output is disjoint, with 32768-byte capacity. An empty record is
 * an authenticated keepalive. write_record(empty) asks the phone app to stop.
 * Stop wipes keys and buffers, performs no hidden USB I/O or handle release.
 */
uint32_t ios_stream_begin(IOS_STREAM*,const IOS_STREAM_IO*,uint32_t epoch,const uint8_t key[32],uint32_t port);
uint32_t ios_stream_read_record(IOS_STREAM*,uint8_t*out,uint32_t*bytes);
uint32_t ios_stream_write_record(IOS_STREAM*,const uint8_t*,uint32_t bytes);
void ios_stream_stop(IOS_STREAM*);
#endif
