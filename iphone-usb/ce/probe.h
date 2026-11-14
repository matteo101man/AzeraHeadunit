#ifndef AZERA_IPHONE_PROBE_H
#define AZERA_IPHONE_PROBE_H
#define IP_PROBE_NAME W("AzeraIPhoneLab.Probe.v2")
#define IP_PROBE_LOCK W("AzeraIPhoneLab.ProbeLock.v2")
#define IP_PROBE_MAGIC 0x32504941u
/* No pointers cross processes. Records attach entry even when rejected. */
typedef struct {DWORD magic,size,calls,reason,tick,vid,pid,api_bytes,interface_driver,detail;} IPProbe;
#endif
