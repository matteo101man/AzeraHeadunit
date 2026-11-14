/* Disposable discovery helper, never automatically installed. */
#define REGISTRATION_KERNEL 1
#define CollectorEntry RegistrationProbe
#include "../native-register-probe.c"
BOOL DllEntry(HANDLE module,DWORD reason,void*arg){(void)module;(void)reason;(void)arg;return 1;}
DWORD AZS_Init(DWORD context){(void)context;RegistrationProbe();return 1;}
BOOL AZS_Deinit(DWORD context){(void)context;return 1;}
DWORD AZS_Open(DWORD context,DWORD access,DWORD share){(void)context;(void)access;(void)share;return 1;}
BOOL AZS_Close(DWORD context){(void)context;return 1;}
BOOL AZS_IOControl(DWORD context,DWORD code,void*in,DWORD in_bytes,void*out,DWORD out_bytes,DWORD*actual){(void)context;(void)code;(void)in;(void)in_bytes;(void)out;(void)out_bytes;if(actual)*actual=0;return 0;}
