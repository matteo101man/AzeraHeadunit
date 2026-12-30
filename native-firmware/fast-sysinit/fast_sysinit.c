/*
 * AzeraFastSysInit.exe — Zero-Sleep Native Replacement for Stock AVNSysInit.exe (HKLM\Init Launch25)
 *
 * Target: TI OMAP3530 Cortex-A8 (ARMv7-A, WinCE 6.0 PE32 Machine 0x01c2, Subsystem 9)
 *
 * Why this exists:
 *   Stock AVNSysInit.exe burns 1,020 ms (20 x 50 ms Sleep polling loop) waiting for
 *   \DISKA3\System\calib.bak before calling SignalStarted(25), blocking gwes.dll
 *   (Depend30=25) and AutoStartUp.exe (Depend100=30) on every cold boot.
 *
 * Behavior (exact same registry contract as stock AVNSysInit.exe, ZERO Sleep() calls):
 *   1. Parse numeric LaunchID from GetCommandLineW() (default 25).
 *   2. Perform ONE immediate non-blocking check for \DiskA3\System\calib.bak,
 *      falling back to \DiskA3\System\calib.cgf.
 *   3. If present and valid (stock 4-byte BuffLen + UTF-16LE format, raw UTF-16LE,
 *      or raw ASCII 5-point "x,y x,y ..." calibration string), restore:
 *        HKLM\HARDWARE\DEVICEMAP\TOUCH\CalibrationData (REG_SZ, UTF-16LE)
 *        HKLM\HARDWARE\DEVICEMAP\TOUCH\CalibCheck      (REG_DWORD = 0)
 *      If absent (default.hv already holds factory calibration), skip immediately
 *      with zero sleeping.
 *   4. Emit OutputDebugStringW(L"[AZERA-FAST-SYSINIT] SIGNAL_STARTED id=<N>\r\n")
 *      and call SignalStarted(launch_id) immediately, then ExitThread(0).
 */

typedef unsigned char  FSI_U8;
typedef unsigned short FSI_U16;
typedef unsigned int   FSI_U32;
typedef int            FSI_I32;
typedef void*          FSI_HANDLE;

#define FSI_INVALID_HANDLE     ((FSI_HANDLE)0xFFFFFFFFu)
#define FSI_INVALID_FILE_SIZE  0xFFFFFFFFu
#define FSI_GENERIC_READ       0x80000000u
#define FSI_FILE_SHARE_READ    0x00000001u
#define FSI_OPEN_EXISTING      3u
#define FSI_FILE_ATTR_NORMAL   0x00000080u

#define FSI_HKEY_LOCAL_MACHINE ((FSI_HANDLE)0x80000002u)
#define FSI_KEY_ALL_ACCESS     0x000F003Fu
#define FSI_REG_SZ             1u
#define FSI_REG_DWORD          4u
#define FSI_ERROR_SUCCESS      0

#define FSI_DEFAULT_LAUNCH_ID  25u
#define FSI_MAX_FILE_BYTES     512u
#define FSI_MAX_CALIB_CHARS    255u

/* WinCE 6.0 coredll.dll API declarations (100% verified against coredll-exports.json; NO Sleep!) */
extern void       SignalStarted(FSI_U32 dw);
extern FSI_U16*   GetCommandLineW(void);
extern void       OutputDebugStringW(const FSI_U16* lpOutputString);
extern FSI_HANDLE CreateFileW(const FSI_U16* lpFileName, FSI_U32 dwDesiredAccess,
                              FSI_U32 dwShareMode, void* lpSecurityAttributes,
                              FSI_U32 dwCreationDisposition, FSI_U32 dwFlagsAndAttributes,
                              FSI_HANDLE hTemplateFile);
extern FSI_U32    GetFileSize(FSI_HANDLE hFile, FSI_U32* lpFileSizeHigh);
extern FSI_I32    ReadFile(FSI_HANDLE hFile, void* lpBuffer, FSI_U32 nNumberOfBytesToRead,
                           FSI_U32* lpNumberOfBytesRead, void* lpOverlapped);
extern FSI_I32    CloseHandle(FSI_HANDLE hObject);
extern FSI_I32    RegOpenKeyExW(FSI_HANDLE hKey, const FSI_U16* lpSubKey, FSI_U32 ulOptions,
                                FSI_U32 samDesired, FSI_HANDLE* phkResult);
extern FSI_I32    RegCreateKeyExW(FSI_HANDLE hKey, const FSI_U16* lpSubKey, FSI_U32 Reserved,
                                  FSI_U16* lpClass, FSI_U32 dwOptions, FSI_U32 samDesired,
                                  void* lpSecurityAttributes, FSI_HANDLE* phkResult,
                                  FSI_U32* lpdwDisposition);
extern FSI_I32    RegSetValueExW(FSI_HANDLE hKey, const FSI_U16* lpValueName, FSI_U32 Reserved,
                                 FSI_U32 dwType, const FSI_U8* lpData, FSI_U32 cbData);
extern FSI_I32    RegCloseKey(FSI_HANDLE hKey);
extern void       ExitThread(FSI_U32 dwExitCode);

static const FSI_U16 PATH_CALIB_BAK[]     = u"\\DiskA3\\System\\calib.bak";
static const FSI_U16 PATH_CALIB_CGF[]     = u"\\DiskA3\\System\\calib.cgf";
static const FSI_U16 REG_TOUCH_SUBKEY[]   = u"HARDWARE\\DEVICEMAP\\TOUCH";
static const FSI_U16 REG_VAL_CALIB_DATA[] = u"CalibrationData";
static const FSI_U16 REG_VAL_CALIB_CHK[]  = u"CalibCheck";

static const FSI_U16 LOG_CALIB_RESTORED[] = u"[AZERA-FAST-SYSINIT] CALIB_RESTORED\r\n";
static const FSI_U16 LOG_CALIB_SKIPPED[]  = u"[AZERA-FAST-SYSINIT] CALIB_DEFAULT_HV\r\n";

static FSI_U32 fsi_parse_launch_id(const FSI_U16* cmd) {
    FSI_U32 val = 0u;
    FSI_U32 digits = 0u;
    if (!cmd) return FSI_DEFAULT_LAUNCH_ID;

    while (*cmd == (FSI_U16)' ' || *cmd == (FSI_U16)'\t' || *cmd == (FSI_U16)'"') {
        ++cmd;
    }

    while (*cmd >= (FSI_U16)'0' && *cmd <= (FSI_U16)'9') {
        FSI_U32 d = (FSI_U32)(*cmd - (FSI_U16)'0');
        if (digits < 9u) {
            val = (val << 3) + (val << 1) + d;
        }
        ++digits;
        ++cmd;
    }

    if (digits == 0u || val == 0u) {
        return FSI_DEFAULT_LAUNCH_ID;
    }
    return val;
}

static FSI_U32 fsi_append_w(FSI_U16* dst, FSI_U32 pos, FSI_U32 cap, const char* src) {
    while (src && *src && pos + 1u < cap) {
        dst[pos++] = (FSI_U16)(FSI_U8)(*src++);
    }
    if (cap > 0u) dst[pos] = 0u;
    return pos;
}

static FSI_U32 fsi_append_u32_w(FSI_U16* dst, FSI_U32 pos, FSI_U32 cap, FSI_U32 val) {
    static const FSI_U32 pow10[10] = {
        1000000000u, 100000000u, 10000000u, 1000000u, 100000u,
        10000u, 1000u, 100u, 10u, 1u
    };
    FSI_U32 i;
    FSI_I32 started = 0;
    for (i = 0u; i < 10u; ++i) {
        FSI_U32 digit = 0u;
        FSI_U32 p = pow10[i];
        while (val >= p) {
            val -= p;
            ++digit;
        }
        if (digit != 0u || started || i == 9u) {
            started = 1;
            if (pos + 1u < cap) {
                dst[pos++] = (FSI_U16)('0' + digit);
            }
        }
    }
    if (cap > 0u) dst[pos] = 0u;
    return pos;
}

/* Validate a UTF-16LE touch calibration string (e.g., "509,568 220,236 219,800 806,815 809,286 ").
 * Returns number of non-NUL UTF-16 characters if valid, or 0 if invalid. */
static FSI_U32 fsi_validate_calib_w(FSI_U16* wbuf, FSI_U32 max_chars) {
    FSI_U32 len = 0u;
    FSI_U32 commas = 0u;
    FSI_U32 digits = 0u;

    while (len < max_chars && wbuf[len] != 0u) {
        FSI_U16 ch = wbuf[len];
        if (ch == (FSI_U16)'\r' || ch == (FSI_U16)'\n') {
            wbuf[len] = 0u;
            break;
        }
        if (ch >= (FSI_U16)'0' && ch <= (FSI_U16)'9') {
            ++digits;
        } else if (ch == (FSI_U16)',') {
            ++commas;
        } else if (ch != (FSI_U16)' ' && ch != (FSI_U16)'\t') {
            return 0u;
        }
        ++len;
    }

    wbuf[len] = 0u;
    /* WinCE 5-point touch calibration requires 5 "x,y" pairs (>= 5 commas, >= 10 digits) */
    if (len < 19u || commas < 5u || digits < 10u) {
        return 0u;
    }
    return len;
}

/* Parse raw calibration file bytes into a validated NUL-terminated UTF-16LE string.
 * Supports:
 *   1. Stock Hyundai AVNSysInit format: 4-byte LE BuffLen (== file_size - 4) + UTF-16LE payload
 *   2. Raw UTF-16LE calibration string (optional BOM skipped)
 *   3. Raw ASCII calibration string (widened to UTF-16LE)
 * Returns total byte size including NUL terminator (for RegSetValueExW), or 0 if invalid. */
static FSI_U32 fsi_parse_calib_bytes(const FSI_U8* raw, FSI_U32 raw_len, FSI_U16* out_w, FSI_U32 out_cap) {
    FSI_U32 i;
    FSI_U32 valid_chars;

    if (!raw || raw_len < 19u || raw_len > FSI_MAX_FILE_BYTES || out_cap < 2u) {
        return 0u;
    }

    /* Format 1: Stock 4-byte LE BuffLen header + UTF-16LE string (exact My Device\DiskA3\System\calib.cgf format) */
    if (raw_len >= 6u) {
        FSI_U32 hdr_len = (FSI_U32)raw[0]
                        | ((FSI_U32)raw[1] << 8)
                        | ((FSI_U32)raw[2] << 16)
                        | ((FSI_U32)raw[3] << 24);
        if (hdr_len == (raw_len - 4u) && (hdr_len & 1u) == 0u && hdr_len >= 38u) {
            FSI_U32 nchars = hdr_len >> 1;
            if (nchars >= out_cap) nchars = out_cap - 1u;
            for (i = 0u; i < nchars; ++i) {
                out_w[i] = (FSI_U16)((FSI_U32)raw[4u + i * 2u] | ((FSI_U32)raw[5u + i * 2u] << 8));
            }
            out_w[nchars] = 0u;
            valid_chars = fsi_validate_calib_w(out_w, nchars);
            if (valid_chars > 0u) {
                return (valid_chars + 1u) * 2u;
            }
        }
    }

    /* Format 2: Raw UTF-16LE (with or without 0xFF 0xFE BOM) */
    if ((raw_len & 1u) == 0u && raw_len >= 38u) {
        FSI_U32 off = 0u;
        if (raw[0] == 0xFFu && raw[1] == 0xFEu) {
            off = 2u;
        }
        if (off + 2u <= raw_len && raw[off] >= (FSI_U8)'0' && raw[off] <= (FSI_U8)'9' && raw[off + 1u] == 0u) {
            FSI_U32 nchars = (raw_len - off) >> 1;
            if (nchars >= out_cap) nchars = out_cap - 1u;
            for (i = 0u; i < nchars; ++i) {
                out_w[i] = (FSI_U16)((FSI_U32)raw[off + i * 2u] | ((FSI_U32)raw[off + 1u + i * 2u] << 8));
            }
            out_w[nchars] = 0u;
            valid_chars = fsi_validate_calib_w(out_w, nchars);
            if (valid_chars > 0u) {
                return (valid_chars + 1u) * 2u;
            }
        }
    }

    /* Format 3: Raw ASCII */
    if (raw[0] >= (FSI_U8)'0' && raw[0] <= (FSI_U8)'9') {
        FSI_U32 nchars = raw_len;
        if (nchars >= out_cap) nchars = out_cap - 1u;
        for (i = 0u; i < nchars; ++i) {
            out_w[i] = (FSI_U16)raw[i];
        }
        out_w[nchars] = 0u;
        valid_chars = fsi_validate_calib_w(out_w, nchars);
        if (valid_chars > 0u) {
            return (valid_chars + 1u) * 2u;
        }
    }

    return 0u;
}

static FSI_I32 fsi_try_restore_from_file(const FSI_U16* path) {
    FSI_HANDLE hFile;
    FSI_U32 fsize;
    FSI_U32 bytes_read = 0u;
    FSI_U8  raw[FSI_MAX_FILE_BYTES];
    FSI_U16 calib_w[FSI_MAX_CALIB_CHARS + 1u];
    FSI_U32 calib_bytes;
    FSI_HANDLE hKey = (FSI_HANDLE)0;
    FSI_U32 disp = 0u;
    FSI_U32 calib_check = 0u;
    FSI_I32 rc;

    hFile = CreateFileW(
        path,
        FSI_GENERIC_READ,
        FSI_FILE_SHARE_READ,
        (void*)0,
        FSI_OPEN_EXISTING,
        FSI_FILE_ATTR_NORMAL,
        (FSI_HANDLE)0
    );
    if (hFile == FSI_INVALID_HANDLE || hFile == (FSI_HANDLE)0) {
        return 0;
    }

    fsize = GetFileSize(hFile, (FSI_U32*)0);
    if (fsize == FSI_INVALID_FILE_SIZE || fsize < 19u || fsize > FSI_MAX_FILE_BYTES) {
        CloseHandle(hFile);
        return 0;
    }

    if (!ReadFile(hFile, raw, fsize, &bytes_read, (void*)0) || bytes_read != fsize) {
        CloseHandle(hFile);
        return 0;
    }
    CloseHandle(hFile);

    calib_bytes = fsi_parse_calib_bytes(raw, fsize, calib_w, FSI_MAX_CALIB_CHARS + 1u);
    if (calib_bytes == 0u) {
        return 0;
    }

    rc = RegOpenKeyExW(FSI_HKEY_LOCAL_MACHINE, REG_TOUCH_SUBKEY, 0u, FSI_KEY_ALL_ACCESS, &hKey);
    if (rc != FSI_ERROR_SUCCESS) {
        rc = RegCreateKeyExW(
            FSI_HKEY_LOCAL_MACHINE,
            REG_TOUCH_SUBKEY,
            0u,
            (FSI_U16*)0,
            0u,
            FSI_KEY_ALL_ACCESS,
            (void*)0,
            &hKey,
            &disp
        );
        if (rc != FSI_ERROR_SUCCESS) {
            return 0;
        }
    }

    rc = RegSetValueExW(
        hKey,
        REG_VAL_CALIB_DATA,
        0u,
        FSI_REG_SZ,
        (const FSI_U8*)calib_w,
        calib_bytes
    );
    if (rc == FSI_ERROR_SUCCESS) {
        (void)RegSetValueExW(
            hKey,
            REG_VAL_CALIB_CHK,
            0u,
            FSI_REG_DWORD,
            (const FSI_U8*)&calib_check,
            sizeof(calib_check)
        );
    }
    RegCloseKey(hKey);
    return (rc == FSI_ERROR_SUCCESS) ? 1 : 0;
}

void FastSysInitEntry(void) {
    FSI_U16* cmd = GetCommandLineW();
    FSI_U32  launch_id = fsi_parse_launch_id(cmd);
    FSI_U16  msg[96];
    FSI_U32  pos = 0u;

    /* Single immediate non-blocking check: calib.bak then calib.cgf (ZERO sleeps!) */
    if (fsi_try_restore_from_file(PATH_CALIB_BAK) || fsi_try_restore_from_file(PATH_CALIB_CGF)) {
        OutputDebugStringW(LOG_CALIB_RESTORED);
    } else {
        OutputDebugStringW(LOG_CALIB_SKIPPED);
    }

    /* Emit diagnostic banner and unblock gwes.dll (Depend30 = 25) immediately */
    pos = fsi_append_w(msg, pos, 96u, "[AZERA-FAST-SYSINIT] SIGNAL_STARTED id=");
    pos = fsi_append_u32_w(msg, pos, 96u, launch_id);
    pos = fsi_append_w(msg, pos, 96u, "\r\n");
    OutputDebugStringW(msg);

    SignalStarted(launch_id);
    ExitThread(0u);
}
