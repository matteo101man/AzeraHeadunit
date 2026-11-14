#ifndef AZERA_NET_CE_ABI_H
#define AZERA_NET_CE_ABI_H
#include <stdint.h>
typedef uint32_t DWORD;typedef int32_t BOOL;typedef void*HANDLE;typedef uint16_t WCHAR;typedef const WCHAR*LPCWSTR;
#define W(s) ((const WCHAR*)L##s)
extern HANDLE CreateMutexW(void*,BOOL,LPCWSTR);
extern DWORD WaitForSingleObject(HANDLE,DWORD);
extern BOOL ReleaseMutex(HANDLE);
extern HANDLE CreateFileMappingW(HANDLE,void*,DWORD,DWORD,DWORD,LPCWSTR);
extern void*MapViewOfFile(HANDLE,DWORD,DWORD,DWORD,DWORD);
extern DWORD GetTickCount(void);
extern void Sleep(DWORD);
extern void SetLastError(DWORD);
extern DWORD GetModuleFileNameW(HANDLE,WCHAR*,DWORD);
extern HANDLE LoadLibraryW(LPCWSTR);
extern int32_t InterlockedCompareExchange(volatile int32_t*,int32_t,int32_t);
extern int32_t InterlockedExchange(volatile int32_t*,int32_t);
#endif
