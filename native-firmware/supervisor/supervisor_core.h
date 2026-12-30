#ifndef AZERA_SUPERVISOR_CORE_H
#define AZERA_SUPERVISOR_CORE_H

typedef unsigned char      SUP_U8;
typedef unsigned short     SUP_U16;
typedef unsigned int       SUP_U32;
typedef int                SUP_I32;
typedef void*              SUP_HANDLE;

#define SUP_INVALID_HANDLE ((SUP_HANDLE)0xFFFFFFFFu)
#define SUP_INVALID_ATTRS  0xFFFFFFFFu
#define SUP_ATTR_DIRECTORY 0x00000010u

#define SUP_GENERIC_READ        0x80000000u
#define SUP_GENERIC_WRITE       0x40000000u
#define SUP_FILE_SHARE_READ     0x00000001u
#define SUP_FILE_SHARE_WRITE    0x00000002u
#define SUP_OPEN_EXISTING       3u
#define SUP_OPEN_ALWAYS         4u
#define SUP_FILE_ATTRIBUTE_NORM 0x00000080u
#define SUP_FILE_END            2u
#define SUP_INFINITE            0xFFFFFFFFu

#define SUP_DEFAULT_LAUNCH_ID   100u
#define SUP_CRASH_WINDOW_MS     15000u
#define SUP_CRASH_LIMIT         2u
#define SUP_RESTART_DELAY_MS    250u
#define SUP_MAX_LAUNCH_FAILS    2u
#define SUP_EXIT_SELF_UPDATE    0x4155u /* GMarket.exe staged update restart ('AU') */

typedef struct {
    SUP_HANDLE hProcess;
    SUP_HANDLE hThread;
    SUP_U32    dwProcessId;
    SUP_U32    dwThreadId;
} SUP_PROCESS_INFO;

/* WinCE 6.0 coredll.dll API declarations (100% verified against coredll-exports.json) */
extern void       SignalStarted(SUP_U32 dw);
extern SUP_U16*   GetCommandLineW(void);
extern void       OutputDebugStringW(const SUP_U16* lpOutputString);
extern SUP_U32    GetFileAttributesW(const SUP_U16* lpFileName);
extern SUP_I32    CreateDirectoryW(const SUP_U16* lpPathName, void* lpSecurityAttributes);
extern SUP_I32    DeleteFileW(const SUP_U16* lpFileName);
extern SUP_I32    MoveFileW(const SUP_U16* lpExistingFileName, const SUP_U16* lpNewFileName);
extern SUP_HANDLE CreateFileW(const SUP_U16* lpFileName, SUP_U32 dwDesiredAccess,
                              SUP_U32 dwShareMode, void* lpSecurityAttributes,
                              SUP_U32 dwCreationDisposition, SUP_U32 dwFlagsAndAttributes,
                              SUP_HANDLE hTemplateFile);
extern SUP_U32    SetFilePointer(SUP_HANDLE hFile, SUP_I32 lDistanceToMove,
                                 SUP_I32* lpDistanceToMoveHigh, SUP_U32 dwMoveMethod);
extern SUP_I32    WriteFile(SUP_HANDLE hFile, const void* lpBuffer, SUP_U32 nNumberOfBytesToWrite,
                            SUP_U32* lpNumberOfBytesWritten, void* lpOverlapped);
extern SUP_I32    FlushFileBuffers(SUP_HANDLE hFile);
extern SUP_I32    CloseHandle(SUP_HANDLE hObject);
extern SUP_I32    CreateProcessW(const SUP_U16* lpszImageName, const SUP_U16* lpszCmdLine,
                                 void* lpsaProcess, void* lpsaThread, SUP_I32 fInheritHandles,
                                 SUP_U32 fdwCreate, void* lpvEnvironment, const SUP_U16* lpszCurDir,
                                 void* lpsiStartInfo, SUP_PROCESS_INFO* lppiProcInfo);
extern SUP_U32    WaitForSingleObject(SUP_HANDLE hHandle, SUP_U32 dwMilliseconds);
extern SUP_I32    GetExitCodeProcess(SUP_HANDLE hProcess, SUP_U32* lpExitCode);
extern SUP_U32    GetTickCount(void);
extern void       Sleep(SUP_U32 dwMilliseconds);
extern void       ExitThread(SUP_U32 dwExitCode);
extern SUP_HANDLE CreateThread(void* lpsa, SUP_U32 cbStack, SUP_U32 (*lpStartAddr)(void*),
                               void* lpvThreadParam, SUP_U32 fdwCreate, SUP_U32* lpIDThread);
extern SUP_HANDLE FindWindowW(const SUP_U16* lpClassName, const SUP_U16* lpWindowName);

/* Freestanding helpers (no libc / no __aeabi_uidiv dependencies) */
static inline void sup_zero(void* dst, SUP_U32 len) {
    volatile SUP_U8* p = (volatile SUP_U8*)dst;
    SUP_U32 i;
    for (i = 0; i < len; ++i) {
        p[i] = 0;
    }
}

static inline SUP_U32 sup_strlen_w(const SUP_U16* s) {
    SUP_U32 n = 0;
    if (!s) return 0;
    while (s[n] != 0) ++n;
    return n;
}

static inline SUP_U32 sup_strlen_a(const char* s) {
    SUP_U32 n = 0;
    if (!s) return 0;
    while (s[n] != 0) ++n;
    return n;
}

/* Parse LaunchN numeric argument from WinCE HKLM\Init command line.
 * WinCE passes e.g. L"100". Defaults to SUP_DEFAULT_LAUNCH_ID (100)
 * if empty, non-numeric, or zero. */
static inline SUP_U32 sup_parse_launch_id(const SUP_U16* cmd) {
    SUP_U32 val = 0;
    SUP_U32 digits = 0;
    if (!cmd) return SUP_DEFAULT_LAUNCH_ID;

    while (*cmd == (SUP_U16)' ' || *cmd == (SUP_U16)'\t' || *cmd == (SUP_U16)'"') {
        ++cmd;
    }

    while (*cmd >= (SUP_U16)'0' && *cmd <= (SUP_U16)'9') {
        SUP_U32 d = (SUP_U32)(*cmd - (SUP_U16)'0');
        if (digits < 9u) {
            val = (val << 3) + (val << 1) + d;
        }
        ++digits;
        ++cmd;
    }

    if (digits == 0u || val == 0u) {
        return SUP_DEFAULT_LAUNCH_ID;
    }
    return val;
}

static inline SUP_U32 sup_append_a(char* dst, SUP_U32 pos, SUP_U32 cap, const char* src) {
    while (src && *src && pos + 1u < cap) {
        dst[pos++] = *src++;
    }
    if (cap > 0u) dst[pos] = 0;
    return pos;
}

static inline SUP_U32 sup_append_hex_a(char* dst, SUP_U32 pos, SUP_U32 cap, SUP_U32 val) {
    static const char hex[] = "0123456789ABCDEF";
    SUP_I32 shift;
    pos = sup_append_a(dst, pos, cap, "0x");
    for (shift = 28; shift >= 0; shift -= 4) {
        if (pos + 1u < cap) {
            dst[pos++] = hex[(val >> (SUP_U32)shift) & 0xFu];
        }
    }
    if (cap > 0u) dst[pos] = 0;
    return pos;
}

/* Shift-subtract decimal conversion: avoids __aeabi_uidiv on arm7tdmi */
static inline SUP_U32 sup_append_u32_a(char* dst, SUP_U32 pos, SUP_U32 cap, SUP_U32 val) {
    static const SUP_U32 pow10[10] = {
        1000000000u, 100000000u, 10000000u, 1000000u, 100000u,
        10000u, 1000u, 100u, 10u, 1u
    };
    SUP_U32 i;
    SUP_I32 started = 0;
    for (i = 0; i < 10u; ++i) {
        SUP_U32 digit = 0;
        SUP_U32 p = pow10[i];
        while (val >= p) {
            val -= p;
            ++digit;
        }
        if (digit != 0u || started || i == 9u) {
            started = 1;
            if (pos + 1u < cap) {
                dst[pos++] = (char)('0' + digit);
            }
        }
    }
    if (cap > 0u) dst[pos] = 0;
    return pos;
}

static inline void sup_ascii_to_wide(const char* src, SUP_U16* dst, SUP_U32 cap_w) {
    SUP_U32 i = 0;
    if (!dst || cap_w == 0u) return;
    while (src && src[i] != 0 && i + 1u < cap_w) {
        dst[i] = (SUP_U16)(SUP_U8)src[i];
        ++i;
    }
    dst[i] = 0;
}

typedef struct {
    SUP_U32 first_crash_tick;
    SUP_U32 rapid_crashes;
} SUP_CRASH_TRACKER;

static inline void sup_crash_tracker_init(SUP_CRASH_TRACKER* t) {
    t->first_crash_tick = 0u;
    t->rapid_crashes = 0u;
}

/* Returns 1 if rapid crash threshold (>=2 crashes within 15s) has been reached. */
static inline SUP_I32 sup_crash_tracker_record(SUP_CRASH_TRACKER* t, SUP_U32 now_tick) {
    if (t->rapid_crashes == 0u || (now_tick - t->first_crash_tick) > SUP_CRASH_WINDOW_MS) {
        t->first_crash_tick = now_tick;
        t->rapid_crashes = 1u;
        return 0;
    }
    t->rapid_crashes += 1u;
    return (t->rapid_crashes >= SUP_CRASH_LIMIT) ? 1 : 0;
}

#endif /* AZERA_SUPERVISOR_CORE_H */
