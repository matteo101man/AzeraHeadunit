#ifndef AZERA_IPHONE_TRANSFER_TRACE_H
#define AZERA_IPHONE_TRANSFER_TRACE_H
#define IP_TRACE_NAME W("AzeraIPhoneLab.Transfers.v3")
#define IP_TRACE_LOCK W("AzeraIPhoneLab.TransferLock.v3")
#define IP_TRACE_MAGIC 0x33544941u
#define IP_TRACE_RECORDS 64
typedef struct {DWORD kind,tick,elapsed,flags,requested,returned,error,result;uint8_t data[64];} IPTransferRecord;
typedef struct {DWORD magic,size,count,dropped;IPTransferRecord records[IP_TRACE_RECORDS];} IPTransferTrace;
#endif
