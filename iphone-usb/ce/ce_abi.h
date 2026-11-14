#ifndef AZERA_CE_ABI_H
#define AZERA_CE_ABI_H
#include <stdint.h>
typedef uint32_t DWORD;typedef int32_t BOOL;typedef void *HANDLE;
typedef uint16_t WCHAR;typedef const WCHAR *LPCWSTR;
#define W(x) ((const WCHAR*)L##x)
extern HANDLE CreateMutexW(void*,BOOL,LPCWSTR);
extern DWORD WaitForSingleObject(HANDLE,DWORD);
extern BOOL ReleaseMutex(HANDLE);
extern BOOL CloseHandle(HANDLE);
extern HANDLE CreateFileMappingW(HANDLE,void*,DWORD,DWORD,DWORD,LPCWSTR);
extern void *MapViewOfFile(HANDLE,DWORD,DWORD,DWORD,DWORD);
extern BOOL UnmapViewOfFile(void*);
extern DWORD GetLastError(void);
extern void SetLastError(DWORD);
extern BOOL CryptAcquireContextW(DWORD*,LPCWSTR,LPCWSTR,DWORD,DWORD);
extern BOOL CryptGenRandom(DWORD,DWORD,uint8_t*);
extern BOOL CryptReleaseContext(DWORD,DWORD);
extern DWORD GetTickCount(void);
extern void Sleep(DWORD);
extern HANDLE CreateThread(void*,DWORD,DWORD(*)(void*),void*,DWORD,DWORD*);
extern DWORD GetModuleFileNameW(HANDLE,WCHAR*,DWORD);
extern HANDLE LoadLibraryW(LPCWSTR);
extern BOOL FreeLibrary(HANDLE);
extern void FreeLibraryAndExitThread(HANDLE,DWORD);
extern int32_t InterlockedCompareExchange(volatile int32_t*,int32_t,int32_t);
extern int32_t InterlockedExchange(volatile int32_t*,int32_t);
extern int MessageBoxW(HANDLE,LPCWSTR,LPCWSTR,DWORD);
extern void ExitThread(DWORD);
/* USB_FUNCS indexes verified in original usbd.dll table at C06360D0 (172 bytes).
 * Each index below includes dwCount at index 0. Do not use desktop WinUSB ABI. */
typedef struct { DWORD bytes;void *fn[42]; } CEUSB;
typedef struct {DWORD bytes,vid,pid,release,dc,ds,dp,ic,is,ip;} USBSettings;
typedef struct __attribute__((packed)) {uint8_t type,request;uint16_t value,index,length;} USBRequest;
typedef BOOL (*USBNotify)(void*,DWORD,void*,void*,void*,void*);
typedef BOOL (*USBRegister)(HANDLE,USBNotify,void*);
typedef HANDLE (*USBVendor)(HANDLE,void*,void*,DWORD,const USBRequest*,void*,DWORD);
typedef BOOL (*USBComplete)(HANDLE);
typedef BOOL (*USBStatus)(HANDLE,DWORD*,DWORD*);
typedef BOOL (*USBAbort)(HANDLE,DWORD);
typedef BOOL (*USBClose)(HANDLE);
#define USB_FN(u,index,type) ((type)((u)->fn[(index)-1]))
/* USB_NO_WAIT checked against original driver code; standard CE direction
 * and detach constants remain subject to physical integration verification. */
#define CE_USB_NO_WAIT 0x100u
#define CE_USB_IN 0x80u
#define CE_USB_SHORT_OK 0x200u /* Original USBHID interrupt reads pass 0x280 at C0642064. */
#define CE_USB_CLOSE_DEVICE 1u
typedef HANDLE (*USBDescriptor)(HANDLE,void*,void*,DWORD,uint8_t,uint8_t,uint16_t,uint16_t,void*);
typedef HANDLE (*USBOpenPipe)(HANDLE,const void*);
typedef HANDLE (*USBBulk)(HANDLE,void*,void*,DWORD,DWORD,void*,DWORD);
typedef const void *(*USBInfo)(HANDLE);
typedef const void *(*USBFindInterface)(const void*,uint8_t,uint8_t);
extern HANDLE CreateFileW(LPCWSTR,DWORD,DWORD,void*,DWORD,DWORD,HANDLE);
extern BOOL ReadFile(HANDLE,void*,DWORD,DWORD*,void*);
extern BOOL WriteFile(HANDLE,const void*,DWORD,DWORD*,void*);
extern BOOL FlushFileBuffers(HANDLE);
extern void *GetProcAddressW(HANDLE,LPCWSTR);
extern int RegCreateKeyExW(HANDLE,LPCWSTR,DWORD,WCHAR*,DWORD,DWORD,void*,HANDLE*,DWORD*);
extern int RegOpenKeyExW(HANDLE,LPCWSTR,DWORD,DWORD,HANDLE*);
extern int RegSetValueExW(HANDLE,LPCWSTR,DWORD,DWORD,const void*,DWORD);
extern int RegQueryValueExW(HANDLE,LPCWSTR,DWORD*,DWORD*,void*,DWORD*);
extern int RegDeleteKeyW(HANDLE,LPCWSTR);
extern int RegDeleteValueW(HANDLE,LPCWSTR);
extern int RegCloseKey(HANDLE);
#endif
