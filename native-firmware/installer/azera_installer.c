/*
 * AzeraInstaller.exe — 1-Tap 800x480 Touchscreen Installer v1.2.3 for 2013 Hyundai Azera HG
 *
 * Features:
 *   - Custom left-offset in-app modal dialogs (x=28..536, y=74..372) on top of the
 *     installer window so YES/NO/OK prompts NEVER clip off-screen or hide behind TOPMOST.
 *   - Completely removes legacy factory HGaMedia (\DiskA\Application\AV) on install or cleanup.
 *   - Freestanding Cortex-A8 ARMv7 WinCE 6.0 PE32 (verified coredll.dll imports only).
 *
 * Actions:
 *   1. Backup Stock OS                     -> AzeraFlasher.exe /backup
 *   2. Install Native WinCE v1.2.3 + Clean -> Removes HGaMedia + copies helpers + flashes .azfw
 *   3. Clear Map Drive + Remove HGaMedia   -> Left-offset YES/NO -> AzeraClearMapDrive /yes + delete HGaMedia
 *   4. Restore Stock WinCE OS              -> AzeraFlasher.exe /restore
 *   5. Restore Stock EBOOT                 -> AzeraBootFlasher.exe /restore-eboot
 *   6. Launch Linux 6.6 Now (USB Test)     -> AzeraChainload.exe (with full DMA/McBSP silence & 0x86000000 DTB)
 *   7. Toggle Auto-Boot Linux USB Flag     -> Creates/deletes \DiskB\AZERA-LINUX\boot.flag
 *   8. Install Zero-Brick Dual-OS U-Boot   -> AzeraBootFlasher.exe /flash-uboot
 *   9. Flash Linux 6.6 to Internal eMMC    -> AzeraBootFlasher.exe /flash-linux
 *  10. Set Default Boot OS                 -> Left-offset LINUX / WINCE / CANCEL modal
 */

typedef unsigned char  U8;
typedef unsigned short W;
typedef unsigned int   U32;
typedef int            I32;
typedef void*          H;
typedef unsigned long long U64;

#define BAD_HANDLE ((H)0xFFFFFFFFu)
#define INVALID_ATTR 0xFFFFFFFFu
#define ATTR_DIR 0x00000010u

#define GENERIC_READ  0x80000000u
#define GENERIC_WRITE 0x40000000u
#define FILE_SHARE_READ  1u
#define FILE_SHARE_WRITE 2u
#define CREATE_ALWAYS 2u
#define OPEN_EXISTING 3u
#define OPEN_ALWAYS   4u
#define FILE_ATTR_NORMAL 0x80u
#define FILE_END 2u
#define INFINITE_WAIT 0xFFFFFFFFu

#define WS_POPUP   0x80000000u
#define WS_VISIBLE 0x10000000u
#define WM_DESTROY     0x0002u
#define WM_PAINT       0x000Fu
#define WM_ERASEBKGND  0x0014u
#define WM_LBUTTONDOWN 0x0201u
#define WM_LBUTTONUP   0x0202u

#define MODAL_OK            1
#define MODAL_YESNO         2
#define MODAL_YESNOCANCEL   3

#define IDOK     1
#define IDCANCEL 2
#define IDYES    6
#define IDNO     7

#define DT_LEFT       0x0000u
#define DT_CENTER     0x0001u
#define DT_VCENTER    0x0004u
#define DT_WORDBREAK  0x0010u
#define DT_SINGLELINE 0x0020u
#define TRANSPARENT_BK 1

#define RGB_C(r,g,b) ((U32)(((U32)(r)&0xFFu)|(((U32)(g)&0xFFu)<<8)|(((U32)(b)&0xFFu)<<16)))

typedef struct { I32 left, top, right, bottom; } RECT;
typedef struct {
    H hdc;
    I32 fErase;
    RECT rcPaint;
    I32 fRestore;
    I32 fIncUpdate;
    U8 rgbReserved[32];
} PAINTSTRUCT;

typedef struct {
    H hwnd;
    U32 message;
    U32 wParam;
    I32 lParam;
    U32 time;
    I32 pt_x;
    I32 pt_y;
} MSG;

typedef I32 (*WNDPROC)(H, U32, U32, I32);

typedef struct {
    U32 style;
    WNDPROC lpfnWndProc;
    I32 cbClsExtra;
    I32 cbWndExtra;
    H hInstance;
    H hIcon;
    H hCursor;
    H hbrBackground;
    const W* lpszMenuName;
    const W* lpszClassName;
} WNDCLASSW;

typedef struct {
    I32 lfHeight;
    I32 lfWidth;
    I32 lfEscapement;
    I32 lfOrientation;
    I32 lfWeight;
    U8  lfItalic;
    U8  lfUnderline;
    U8  lfStrikeOut;
    U8  lfCharSet;
    U8  lfOutPrecision;
    U8  lfClipPrecision;
    U8  lfQuality;
    U8  lfPitchAndFamily;
    W   lfFaceName[32];
} LOGFONTW;

typedef struct {
    H hProcess;
    H hThread;
    U32 dwProcessId;
    U32 dwThreadId;
} PROC_INFO;

typedef struct {
    U32 attr;
    U32 ctime[2], atime[2], wtime[2];
    U32 size_hi, size_lo;
    U32 res0, res1;
    W   name[260];
} FIND_DATA;

typedef struct {
    U32 cbSize;
    W   szPartitionName[32];
    W   szFileSys[32];
    W   szVolumeName[32];
    U64 snNumSectors;
    U32 ftCreated[2];
    U32 ftLastModified[2];
    U32 dwAttributes;
    U8  bPartType;
    U8  pad[3];
} PARTINFO_CE;

/* Verified WinCE 6.0 coredll.dll imports */
extern H    GetModuleHandleW(const W*);
extern U32  RegisterClassW(const WNDCLASSW*);
extern H    CreateWindowExW(U32, const W*, const W*, U32, I32, I32, I32, I32, H, H, H, void*);
extern I32  ShowWindow(H, I32);
extern I32  UpdateWindow(H);
extern I32  GetMessageW(MSG*, H, U32, U32);
extern I32  TranslateMessage(const MSG*);
extern I32  DispatchMessageW(const MSG*);
extern I32  DefWindowProcW(H, U32, U32, I32);
extern void PostQuitMessage(I32);
extern I32  InvalidateRect(H, const RECT*, I32);
extern H    BeginPaint(H, PAINTSTRUCT*);
extern I32  EndPaint(H, const PAINTSTRUCT*);
extern H    CreateSolidBrush(U32);
extern H    CreatePen(I32, I32, U32);
extern H    CreateFontIndirectW(const LOGFONTW*);
extern H    SelectObject(H, H);
extern I32  DeleteObject(H);
extern I32  FillRect(H, const RECT*, H);
extern I32  Rectangle(H, I32, I32, I32, I32);
extern I32  SetBkMode(H, I32);
extern U32  SetTextColor(H, U32);
extern I32  DrawTextW(H, const W*, I32, RECT*, U32);
extern U32  GetFileAttributesW(const W*);
extern I32  SetFileAttributesW(const W*, U32);
extern I32  CreateDirectoryW(const W*, void*);
extern I32  RemoveDirectoryW(const W*);
extern H    CreateFileW(const W*, U32, U32, void*, U32, U32, H);
extern I32  ReadFile(H, void*, U32, U32*, void*);
extern I32  WriteFile(H, const void*, U32, U32*, void*);
extern U32  SetFilePointer(H, I32, I32*, U32);
extern I32  FlushFileBuffers(H);
extern I32  CloseHandle(H);
extern I32  DeleteFileW(const W*);
extern H    FindFirstFileW(const W*, FIND_DATA*);
extern I32  FindNextFileW(H, FIND_DATA*);
extern I32  FindClose(H);
extern H    OpenStore(const W*);
extern H    OpenPartition(H, const W*);
extern I32  GetPartitionInfo(H, void*);
extern I32  SetPartitionAttributes(H, U32);
extern I32  CreateProcessW(const W*, const W*, void*, void*, I32, U32, void*, const W*, void*, PROC_INFO*);
extern U32  WaitForSingleObject(H, U32);
extern I32  GetExitCodeProcess(H, U32*);
extern U32  GetTickCount(void);
extern void Sleep(U32);
extern void ExitThread(U32);

/* ---- Paths ---- */
static const W P_DISKB[]           = u"\\DiskB";
static const W P_DISKA3[]          = u"\\DiskA3";
static const W P_DISKA3_GM[]       = u"\\DiskA3\\GMarket";
static const W P_LOG[]             = u"\\DiskB\\AzeraInstaller.log";

static const W P_BACKUP_CHK[]      = u"\\DiskB\\AZERA-RESTORE\\backup-verified.chk";
static const W P_FLASHER_USB[]     = u"\\DiskB\\AZERA-FLASH\\AzeraFlasher.exe";
static const W P_FLASHER_REST[]    = u"\\DiskB\\AZERA-RESTORE\\AzeraFlasher.exe";
static const W P_FLASHER_ROM[]     = u"\\Windows\\AzeraFlasher.exe";

static const W P_BFLASHER_USB[]    = u"\\DiskB\\AZERA-UBOOT\\AzeraBootFlasher.exe";
static const W P_BFLASHER_FLASH[]  = u"\\DiskB\\AZERA-FLASH\\AzeraBootFlasher.exe";
static const W P_BFLASHER_REST[]   = u"\\DiskB\\AZERA-RESTORE\\AzeraBootFlasher.exe";
static const W P_BFLASHER_ROM[]    = u"\\Windows\\AzeraBootFlasher.exe";

static const W P_BUNDLE_V123[]     = u"\\DiskB\\AZERA-FLASH\\azera-v1.2.3.azfw";
static const W P_BUNDLE_V122[]     = u"\\DiskB\\AZERA-FLASH\\azera-v1.2.2.azfw";
static const W P_BUNDLE_V121[]     = u"\\DiskB\\AZERA-FLASH\\azera-v1.2.1.azfw";
static const W P_BUNDLE_V120[]     = u"\\DiskB\\AZERA-FLASH\\azera-v1.2.0.azfw";

static const W P_CHAIN_USB[]       = u"\\DiskB\\AZERA-LINUX\\AzeraChainload.exe";
static const W P_CHAIN_ROM[]       = u"\\Windows\\AzeraChainload.exe";
static const W P_LINUX_DIR[]       = u"\\DiskB\\AZERA-LINUX";
static const W P_LINUX_FLAG[]      = u"\\DiskB\\AZERA-LINUX\\boot.flag";
static const W P_LINUX_PEND_DUMP[] = u"\\DiskB\\AZERA-LINUX\\pending-ramlog.flag";
static const W P_LINUX_ZIMAGE[]    = u"\\DiskB\\AZERA-LINUX\\zImage";
static const W P_LINUX_SLOT[]      = u"\\DiskB\\AZERA-LINUX\\azera-linux-slot.bin";
static const W P_UBOOT_BIN[]       = u"\\DiskB\\AZERA-UBOOT\\azera-uboot-eboot.bin";
static const W P_CLEAR_MAP_EXE[]   = u"\\DiskB\\AzeraClearMapDrive.exe";
static const W P_CLEAR_MAP_ALT[]   = u"\\DiskB\\AZERA-FLASH\\AzeraClearMapDrive.exe";

/* Legacy factory HGaMedia paths to permanently remove */
static const W P_HGAMEDIA_DIR[]    = u"\\DiskA\\Application\\AV";
static const W P_HGAMEDIA_EXE[]    = u"\\DiskA\\Application\\AV\\HGaMedia.exe";
static const W P_LEGACY_ISV_DIR[]  = u"\\DiskA3\\Isv";

static const W P_SETUP_DIR[]       = u"\\DiskB\\GMarketSetup";
static const W* const HELPER_FILES[] = {
    u"AzeraMusic.exe",
    u"AzeraCamera.exe",
    u"AzeraSTT.exe",
    u"AzeraIPhoneVideo.exe",
    u"AzeraIPhone.dll",
    u"audio_probe.exe",
    u"ABH.dll",
    u"manifest.txt",
    (const W*)0
};

/* ---- State ---- */
static H g_hwnd = (H)0;
static H g_font_title = (H)0;
static H g_font_btn   = (H)0;
static H g_font_sub   = (H)0;
static H g_font_log   = (H)0;

static W g_status_lines[3][140];
static I32 g_pressed_btn = -1;
static I32 g_busy = 0;
static U8 g_copy_buf[32768];

/* ---- Left-Offset In-App Modal State (ALWAYS visible on top of installer!) ---- */
#define MDL_X 28
#define MDL_Y 74
#define MDL_W 508
#define MDL_H 298

static I32 g_modal_active = 0;
static I32 g_modal_kind   = 0; /* MODAL_OK, MODAL_YESNO, MODAL_YESNOCANCEL */
static I32 g_modal_result = 0;
static I32 g_modal_pressed = -1;
static U32 g_modal_accent = 0;
static W   g_modal_title[96];
static W   g_modal_body[420];
static W   g_modal_lbl[3][28];
static I32 g_modal_val[3];
static I32 g_modal_nbtns = 0;
static RECT g_modal_btn_rc[3];

/* ---- Freestanding string helpers ---- */
static void mem_zero(void* p, U32 n) {
    volatile U8* b = (volatile U8*)p;
    while (n--) *b++ = 0;
}

static U32 wlen(const W* s) {
    U32 n = 0;
    if (!s) return 0;
    while (s[n]) n++;
    return n;
}

static U32 wcopy(W* dst, U32 cap, const W* src) {
    U32 i = 0;
    if (!dst || !cap) return 0;
    while (src && src[i] && i + 1u < cap) { dst[i] = src[i]; i++; }
    dst[i] = 0;
    return i;
}

static U32 wcat(W* dst, U32 cap, const W* src) {
    U32 pos = wlen(dst);
    while (src && *src && pos + 1u < cap) dst[pos++] = *src++;
    if (cap) dst[pos] = 0;
    return pos;
}

static U32 wcat_u32(W* dst, U32 cap, U32 v) {
    static const U32 p10[10] = {
        1000000000u, 100000000u, 10000000u, 1000000u, 100000u,
        10000u, 1000u, 100u, 10u, 1u
    };
    U32 i, started = 0, pos = wlen(dst);
    for (i = 0; i < 10u; i++) {
        U32 d = 0;
        while (v >= p10[i]) { v -= p10[i]; d++; }
        if (d || started || i == 9u) {
            started = 1;
            if (pos + 1u < cap) dst[pos++] = (W)(u'0' + d);
        }
    }
    if (cap) dst[pos] = 0;
    return pos;
}

static I32 dir_exists(const W* p) {
    U32 a = GetFileAttributesW(p);
    return (a != INVALID_ATTR) && ((a & ATTR_DIR) != 0u);
}

static I32 file_exists(const W* p) {
    U32 a = GetFileAttributesW(p);
    return (a != INVALID_ATTR) && ((a & ATTR_DIR) == 0u);
}

static void log_usb(const W* msg) {
    char buf[260];
    U32 i = 0, written = 0;
    H f;
    if (!dir_exists(P_DISKB)) return;
    while (msg && msg[i] && i < 252u) {
        W c = msg[i];
        buf[i] = (c >= 32 && c < 127) ? (char)c : '?';
        i++;
    }
    buf[i++] = '\r';
    buf[i++] = '\n';
    f = CreateFileW(P_LOG, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                    (void*)0, OPEN_ALWAYS, FILE_ATTR_NORMAL, (H)0);
    if (f != BAD_HANDLE && f != (H)0) {
        SetFilePointer(f, 0, (I32*)0, FILE_END);
        WriteFile(f, buf, i, &written, (void*)0);
        FlushFileBuffers(f);
        CloseHandle(f);
    }
}

static void set_status(const W* line) {
    wcopy(g_status_lines[0], 140, g_status_lines[1]);
    wcopy(g_status_lines[1], 140, g_status_lines[2]);
    wcopy(g_status_lines[2], 140, line);
    log_usb(line);
    if (g_hwnd) {
        InvalidateRect(g_hwnd, (const RECT*)0, 0);
        UpdateWindow(g_hwnd);
    }
}

/* ---- Left-Offset In-App Modal Implementation ---- */
static I32 show_modal(const W* title, const W* body, I32 kind, U32 accent,
                      const W* b0, const W* b1, const W* b2) {
    MSG msg;
    I32 i, btn_y = MDL_Y + MDL_H - 68, btn_h = 52;

    wcopy(g_modal_title, 96, title);
    wcopy(g_modal_body, 420, body);
    g_modal_kind = kind;
    g_modal_accent = accent;
    g_modal_result = 0;
    g_modal_pressed = -1;

    if (kind == MODAL_OK) {
        g_modal_nbtns = 1;
        wcopy(g_modal_lbl[0], 28, b0 ? b0 : u"OK");
        g_modal_val[0] = IDOK;
        g_modal_btn_rc[0].left   = MDL_X + 140;
        g_modal_btn_rc[0].top    = btn_y;
        g_modal_btn_rc[0].right  = MDL_X + MDL_W - 140;
        g_modal_btn_rc[0].bottom = btn_y + btn_h;
    } else if (kind == MODAL_YESNO) {
        I32 bw = (MDL_W - 54) / 2;
        g_modal_nbtns = 2;
        wcopy(g_modal_lbl[0], 28, b0 ? b0 : u"YES");
        wcopy(g_modal_lbl[1], 28, b1 ? b1 : u"NO");
        g_modal_val[0] = IDYES;
        g_modal_val[1] = IDNO;
        g_modal_btn_rc[0].left   = MDL_X + 18;
        g_modal_btn_rc[0].top    = btn_y;
        g_modal_btn_rc[0].right  = MDL_X + 18 + bw;
        g_modal_btn_rc[0].bottom = btn_y + btn_h;
        g_modal_btn_rc[1].left   = MDL_X + 36 + bw;
        g_modal_btn_rc[1].top    = btn_y;
        g_modal_btn_rc[1].right  = MDL_X + MDL_W - 18;
        g_modal_btn_rc[1].bottom = btn_y + btn_h;
    } else {
        I32 bw = (MDL_W - 64) / 3;
        g_modal_nbtns = 3;
        wcopy(g_modal_lbl[0], 28, b0 ? b0 : u"LINUX");
        wcopy(g_modal_lbl[1], 28, b1 ? b1 : u"WINCE");
        wcopy(g_modal_lbl[2], 28, b2 ? b2 : u"CANCEL");
        g_modal_val[0] = IDYES;
        g_modal_val[1] = IDNO;
        g_modal_val[2] = IDCANCEL;
        for (i = 0; i < 3; i++) {
            g_modal_btn_rc[i].left   = MDL_X + 18 + i * (bw + 14);
            g_modal_btn_rc[i].top    = btn_y;
            g_modal_btn_rc[i].right  = g_modal_btn_rc[i].left + bw;
            g_modal_btn_rc[i].bottom = btn_y + btn_h;
        }
    }

    g_modal_active = 1;
    InvalidateRect(g_hwnd, (const RECT*)0, 0);
    UpdateWindow(g_hwnd);

    while (g_modal_active && GetMessageW(&msg, (H)0, 0u, 0u) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    g_modal_active = 0;
    g_modal_pressed = -1;
    InvalidateRect(g_hwnd, (const RECT*)0, 0);
    UpdateWindow(g_hwnd);
    return g_modal_result;
}

static const W* pick_flasher(void) {
    if (file_exists(P_FLASHER_USB))  return P_FLASHER_USB;
    if (file_exists(P_FLASHER_REST)) return P_FLASHER_REST;
    if (file_exists(P_FLASHER_ROM))  return P_FLASHER_ROM;
    return (const W*)0;
}

static const W* pick_boot_flasher(void) {
    if (file_exists(P_BFLASHER_USB))   return P_BFLASHER_USB;
    if (file_exists(P_BFLASHER_FLASH)) return P_BFLASHER_FLASH;
    if (file_exists(P_BFLASHER_REST))  return P_BFLASHER_REST;
    if (file_exists(P_BFLASHER_ROM))   return P_BFLASHER_ROM;
    return (const W*)0;
}

static const W* pick_chainloader(void) {
    if (file_exists(P_CHAIN_USB)) return P_CHAIN_USB;
    if (file_exists(P_CHAIN_ROM)) return P_CHAIN_ROM;
    return (const W*)0;
}

static const W* pick_clear_map(void) {
    if (file_exists(P_CLEAR_MAP_EXE)) return P_CLEAR_MAP_EXE;
    if (file_exists(P_CLEAR_MAP_ALT)) return P_CLEAR_MAP_ALT;
    return (const W*)0;
}

static I32 run_tool_wait_ms(const W* exe, const W* args, U32 timeout_ms, U32* out_code) {
    PROC_INFO pi;
    U32 code = 0xFFFFFFFFu;
    U32 wres;
    mem_zero(&pi, sizeof(pi));
    if (!CreateProcessW(exe, args, (void*)0, (void*)0, 0, 0u, (void*)0, (void*)0, (void*)0, &pi)) {
        if (out_code) *out_code = 0xFFFFFFFFu;
        return 0;
    }
    wres = WaitForSingleObject(pi.hProcess, timeout_ms);
    if (wres == 0u) {
        GetExitCodeProcess(pi.hProcess, &code);
    } else {
        code = 0xFFFFFFFEu; /* timed out */
    }
    if (pi.hThread)  CloseHandle(pi.hThread);
    if (pi.hProcess) CloseHandle(pi.hProcess);
    if (out_code) *out_code = code;
    return (wres == 0u) ? 1 : 0;
}

static I32 run_tool_wait(const W* exe, const W* args, U32* out_code) {
    return run_tool_wait_ms(exe, args, INFINITE_WAIT, out_code);
}

static void mark_pending_ramlog(void) {
    H f;
    U32 nw = 0;
    static const char tag[] = "PENDING\r\n";
    if (!dir_exists(P_LINUX_DIR)) return;
    f = CreateFileW(P_LINUX_PEND_DUMP, GENERIC_WRITE, 0u, (void*)0, CREATE_ALWAYS, FILE_ATTR_NORMAL, (H)0);
    if (f != BAD_HANDLE && f != (H)0) {
        WriteFile(f, tag, sizeof(tag) - 1u, &nw, (void*)0);
        FlushFileBuffers(f);
        CloseHandle(f);
    }
}

/* ---- Complete HGaMedia Removal (\DiskA\Application\AV & legacy wrappers) ---- */
static void unlock_part00_rw(void) {
    H store = OpenStore(u"DSK1:");
    H part;
    PARTINFO_CE pi;
    if (!store || store == BAD_HANDLE) return;
    part = OpenPartition(store, u"Part00");
    if (part && part != BAD_HANDLE) {
        mem_zero(&pi, sizeof(pi));
        pi.cbSize = sizeof(pi);
        if (GetPartitionInfo(part, &pi)) {
            if (pi.dwAttributes & 0x2u) {
                SetPartitionAttributes(part, pi.dwAttributes & ~0x2u);
            }
        }
        CloseHandle(part);
    }
    CloseHandle(store);
}

static U32 delete_tree_recursive(const W* dir, I32 depth) {
    W pat[280], child[280];
    FIND_DATA fd;
    H h;
    U32 removed = 0u;
    if (depth > 8 || wlen(dir) > 235u) return 0u;
    wcopy(pat, 280, dir); wcat(pat, 280, u"\\*");
    mem_zero(&fd, sizeof(fd));
    h = FindFirstFileW(pat, &fd);
    if (h && h != BAD_HANDLE) {
        do {
            if (fd.name[0] == u'.' && (fd.name[1] == 0 || (fd.name[1] == u'.' && fd.name[2] == 0)))
                continue;
            wcopy(child, 280, dir); wcat(child, 280, u"\\"); wcat(child, 280, fd.name);
            if (fd.attr & ATTR_DIR) {
                removed += delete_tree_recursive(child, depth + 1);
                SetFileAttributesW(child, FILE_ATTR_NORMAL);
                RemoveDirectoryW(child);
            } else {
                SetFileAttributesW(child, FILE_ATTR_NORMAL);
                if (DeleteFileW(child)) removed++;
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    return removed;
}

static U32 remove_hgamedia_completely(void) {
    U32 removed = 0u;
    /* Unlock Part00 (DiskA) if read-only so factory AV/HGaMedia can be permanently deleted.
     * NEVER touches \DiskA\Application\Navi\DrFish.exe (GPS) or \DiskA\Application\Bt\HGaPcomH.exe (BT). */
    unlock_part00_rw();
    if (file_exists(P_HGAMEDIA_EXE)) {
        SetFileAttributesW(P_HGAMEDIA_EXE, FILE_ATTR_NORMAL);
        if (DeleteFileW(P_HGAMEDIA_EXE)) removed++;
    }
    if (dir_exists(P_HGAMEDIA_DIR)) {
        removed += delete_tree_recursive(P_HGAMEDIA_DIR, 0);
        SetFileAttributesW(P_HGAMEDIA_DIR, FILE_ATTR_NORMAL);
        RemoveDirectoryW(P_HGAMEDIA_DIR);
    }
    if (dir_exists(P_LEGACY_ISV_DIR)) {
        removed += delete_tree_recursive(P_LEGACY_ISV_DIR, 0);
        SetFileAttributesW(P_LEGACY_ISV_DIR, FILE_ATTR_NORMAL);
        RemoveDirectoryW(P_LEGACY_ISV_DIR);
    }
    return removed;
}

static I32 copy_one_file(const W* src, const W* dst) {
    H fin, fout;
    U32 nr = 0, nw = 0;
    I32 ok = 1;
    fin = CreateFileW(src, GENERIC_READ, FILE_SHARE_READ, (void*)0, OPEN_EXISTING, FILE_ATTR_NORMAL, (H)0);
    if (fin == BAD_HANDLE || fin == (H)0) return 0;
    fout = CreateFileW(dst, GENERIC_WRITE, 0u, (void*)0, CREATE_ALWAYS, FILE_ATTR_NORMAL, (H)0);
    if (fout == BAD_HANDLE || fout == (H)0) { CloseHandle(fin); return 0; }
    for (;;) {
        nr = 0;
        if (!ReadFile(fin, g_copy_buf, sizeof(g_copy_buf), &nr, (void*)0)) { ok = 0; break; }
        if (nr == 0u) break;
        nw = 0;
        if (!WriteFile(fout, g_copy_buf, nr, &nw, (void*)0) || nw != nr) { ok = 0; break; }
    }
    FlushFileBuffers(fout);
    CloseHandle(fout);
    CloseHandle(fin);
    return ok;
}

static U32 install_gmarket_helpers(void) {
    U32 i, copied = 0;
    W src[260], dst[260];
    if (!dir_exists(P_SETUP_DIR) || !dir_exists(P_DISKA3)) return 0u;
    CreateDirectoryW(P_DISKA3_GM, (void*)0);
    for (i = 0; HELPER_FILES[i]; i++) {
        wcopy(src, 260, P_SETUP_DIR); wcat(src, 260, u"\\"); wcat(src, 260, HELPER_FILES[i]);
        if (!file_exists(src)) continue;
        wcopy(dst, 260, P_DISKA3_GM); wcat(dst, 260, u"\\"); wcat(dst, 260, HELPER_FILES[i]);
        if (copy_one_file(src, dst)) copied++;
    }
    return copied;
}

static I32 toggle_linux_boot_flag(void) {
    if (file_exists(P_LINUX_FLAG)) {
        if (DeleteFileW(P_LINUX_FLAG)) {
            set_status(u"Auto-Boot Linux USB turned OFF (deleted boot.flag).");
            return 1;
        }
        set_status(u"ERROR: Could not delete \\DiskB\\AZERA-LINUX\\boot.flag");
        return 0;
    } else {
        H f;
        U32 nw = 0;
        static const char flag_txt[] = "AZERA-LINUX-BOOT-ENABLED\r\n";
        CreateDirectoryW(P_LINUX_DIR, (void*)0);
        f = CreateFileW(P_LINUX_FLAG, GENERIC_WRITE, 0u, (void*)0, CREATE_ALWAYS, FILE_ATTR_NORMAL, (H)0);
        if (f == BAD_HANDLE || f == (H)0) {
            set_status(u"ERROR: Could not create \\DiskB\\AZERA-LINUX\\boot.flag");
            return 0;
        }
        WriteFile(f, flag_txt, sizeof(flag_txt) - 1u, &nw, (void*)0);
        FlushFileBuffers(f);
        CloseHandle(f);
        set_status(u"Auto-Boot Linux USB turned ON (created boot.flag). Reboot to boot Linux.");
        return 1;
    }
}

/* ---- Button Definitions ---- */
typedef struct {
    I32 x, y, w, h;
    const W* title;
    const W* sub;
    U32 accent;
} BTN_DEF;

#define NUM_BTNS 10
#define EXIT_X 692
#define EXIT_Y 8
#define EXIT_W 96
#define EXIT_H 38

static const BTN_DEF g_btns[NUM_BTNS] = {
    /* Left column: WinCE & Recovery */
    { 14,  66, 376, 56, u"1. Backup Stock OS (Safe Read-Only)", u"Saves verified original-os.nb0 to USB", RGB_C(38, 128, 210) },
    { 14, 130, 376, 56, u"2. Install WinCE v1.2.3 + Remove HGaMedia", u"Heron + Dreamcast chime, car link, deletes HGaMedia", RGB_C(32, 165, 118) },
    { 14, 194, 376, 56, u"3. Clear Map Drive + Remove HGaMedia", u"Frees ~6-7 GB DiskA2 & deletes factory HGaMedia", RGB_C(196, 132, 34) },
    { 14, 258, 376, 56, u"4. Restore Stock Hyundai WinCE OS", u"Flashes backed-up original-os.nb0 from USB", RGB_C(176, 72, 72) },
    { 14, 322, 376, 56, u"5. Restore Stock Hyundai EBOOT", u"Restores stock bootloader from USB backup", RGB_C(176, 72, 72) },

    /* Right column: Linux 6.6 LTS & Dual-OS U-Boot */
    { 410,  66, 376, 56, u"6. Launch Linux 6.6 Now (USB Test)", u"Boots Linux 6.6 cleanly (zero flash risk!)", RGB_C(42, 152, 224) },
    { 410, 130, 376, 56, u"7. Toggle Auto-Boot Linux USB Flag", u"Creates/deletes \\DiskB\\AZERA-LINUX\\boot.flag", RGB_C(88, 118, 206) },
    { 410, 194, 376, 56, u"8. Install Zero-Brick Dual-OS U-Boot", u"Atomic 5-step failsafe bootloader (keeps WinCE)", RGB_C(138, 92, 214) },
    { 410, 258, 376, 56, u"9. Flash Linux 6.6 to Internal eMMC", u"Writes Linux 6.6 Slot A (runs without USB!)", RGB_C(36, 158, 162) },
    { 410, 322, 376, 56, u"10. Set Default Boot OS (Linux / WinCE)", u"Choose which OS U-Boot starts automatically", RGB_C(62, 136, 198) }
};

static void show_result_box(const W* title, const W* ok_msg, const W* fail_prefix, U32 code) {
    W msg[240];
    if (code == 0u) {
        set_status(ok_msg);
        show_modal(title, ok_msg, MODAL_OK, RGB_C(32, 165, 118), u"OK", (const W*)0, (const W*)0);
    } else {
        wcopy(msg, 240, fail_prefix);
        wcat(msg, 240, u" (exit code ");
        wcat_u32(msg, 240, code);
        wcat(msg, 240, u"). Check log on USB.");
        set_status(msg);
        show_modal(title, msg, MODAL_OK, RGB_C(186, 56, 56), u"OK", (const W*)0, (const W*)0);
    }
}

static void handle_button(I32 id) {
    U32 code = 0xFFFFFFFFu;
    const W* exe;
    W args[300];
    W msg[300];

    if (g_busy) return;
    g_busy = 1;

    if (id == 0) {
        /* 1. Backup Stock OS */
        exe = pick_flasher();
        if (!exe) {
            set_status(u"ERROR: AzeraFlasher.exe not found on USB or ROM.");
            show_modal(u"Backup Stock OS", u"AzeraFlasher.exe was not found on USB (\\DiskB\\AZERA-FLASH).",
                       MODAL_OK, RGB_C(186, 56, 56), u"OK", (const W*)0, (const W*)0);
        } else {
            set_status(u"Running double-read stock OS backup to USB... (15-25s)");
            if (!run_tool_wait(exe, u"/backup", &code)) {
                set_status(u"ERROR: Failed to launch AzeraFlasher.exe /backup");
            } else {
                show_result_box(u"Backup Stock OS",
                                u"Stock OS backup PASSED & verified on USB (\\DiskB\\AZERA-RESTORE).",
                                u"Stock OS backup FAILED", code);
            }
        }
    } else if (id == 1) {
        /* 2. Install Native WinCE v1.2.3 + Helpers + Permanently Remove HGaMedia */
        const W* bundle = file_exists(P_BUNDLE_V123) ? P_BUNDLE_V123 :
                          (file_exists(P_BUNDLE_V122) ? P_BUNDLE_V122 :
                          (file_exists(P_BUNDLE_V121) ? P_BUNDLE_V121 :
                          (file_exists(P_BUNDLE_V120) ? P_BUNDLE_V120 : (const W*)0)));
        exe = pick_flasher();
        if (!exe || !bundle) {
            set_status(u"ERROR: Missing AzeraFlasher.exe or azera-v1.2.3.azfw on USB.");
            show_modal(u"Install WinCE v1.2.3", u"Missing AzeraFlasher.exe or azera-v1.2.3.azfw in \\DiskB\\AZERA-FLASH\\.",
                       MODAL_OK, RGB_C(186, 56, 56), u"OK", (const W*)0, (const W*)0);
        } else if (show_modal(u"Confirm WinCE v1.2.3 Install",
                              u"Install Native WinCE v1.2.3 (smooth Heron + Dreamcast startup theme), copy helpers, and permanently delete legacy HGaMedia?\r\n\r\nDo NOT turn off car power while flashing (~25 seconds).",
                              MODAL_YESNO, RGB_C(32, 165, 118), u"YES, INSTALL", u"CANCEL", (const W*)0) == IDYES) {
            U32 copied, deleted_hga;
            set_status(u"Step 1/3: Permanently deleting legacy HGaMedia from \\DiskA\\Application\\AV...");
            deleted_hga = remove_hgamedia_completely();
            wcopy(msg, 300, u"Removed "); wcat_u32(msg, 300, deleted_hga); wcat(msg, 300, u" legacy HGaMedia/ISV files.");
            set_status(msg);

            set_status(u"Step 2/3: Copying GMarket helper EXEs to \\DiskA3\\GMarket...");
            copied = install_gmarket_helpers();
            wcopy(msg, 300, u"Copied "); wcat_u32(msg, 300, copied); wcat(msg, 300, u" helper files to \\DiskA3\\GMarket.");
            set_status(msg);

            set_status(u"Step 3/3: Flashing signed Native WinCE v1.2.3 bundle... DO NOT POWER OFF!");
            wcopy(args, 300, u"/flash-bundle ");
            wcat(args, 300, bundle);
            if (!run_tool_wait(exe, args, &code)) {
                set_status(u"ERROR: Failed to launch AzeraFlasher.exe");
            } else {
                show_result_box(u"Install Native WinCE v1.2.3",
                                u"Native WinCE v1.2.3 flashed & verified! HGaMedia removed, Heron + Dreamcast startup theme installed. Reboot car now.",
                                u"Native WinCE flash FAILED", code);
            }
        }
    } else if (id == 2) {
        /* 3. Clear Internal Map Drive (DiskA2) + Permanently Remove HGaMedia (Left-offset in-app YES/NO!) */
        exe = pick_clear_map();
        if (!exe) {
            set_status(u"ERROR: AzeraClearMapDrive.exe not found on USB.");
            show_modal(u"Clear Map Drive", u"\\DiskB\\AzeraClearMapDrive.exe was not found on USB.",
                       MODAL_OK, RGB_C(186, 56, 56), u"OK", (const W*)0, (const W*)0);
        } else if (show_modal(u"Clear Map Drive & HGaMedia?",
                              u"Delete factory 2013 maps on \\DiskA2\\MAP (~6-7 GB) AND permanently delete legacy HGaMedia (\\DiskA\\Application\\AV)?\r\n\r\nGPS (DrFish), Bluetooth (HGaPcomH), and GMarket (\\DiskA3) are NEVER touched.",
                              MODAL_YESNO, RGB_C(196, 132, 34), u"YES, CLEAR", u"NO", (const W*)0) == IDYES) {
            U32 deleted_hga;
            set_status(u"Deleting legacy HGaMedia (\\DiskA\\Application\\AV)...");
            deleted_hga = remove_hgamedia_completely();

            set_status(u"Clearing \\DiskA2\\MAP via AzeraClearMapDrive.exe /yes...");
            if (!run_tool_wait(exe, u"/yes", &code)) {
                set_status(u"ERROR: Failed to launch AzeraClearMapDrive.exe /yes");
                show_modal(u"Clear Map Drive", u"Failed to launch AzeraClearMapDrive.exe.",
                           MODAL_OK, RGB_C(186, 56, 56), u"OK", (const W*)0, (const W*)0);
            } else {
                wcopy(msg, 300, u"Internal Map Drive (\\DiskA2) cleared (code ");
                wcat_u32(msg, 300, code);
                wcat(msg, 300, u") and removed ");
                wcat_u32(msg, 300, deleted_hga);
                wcat(msg, 300, u" HGaMedia files.\r\nCheck \\DiskB\\AzeraClearMapDrive.log for exact MB freed.");
                set_status(msg);
                show_modal(u"Clear Map Drive Done", msg, MODAL_OK,
                           code == 0u ? RGB_C(32, 165, 118) : RGB_C(196, 132, 34),
                           u"OK", (const W*)0, (const W*)0);
            }
        }
    } else if (id == 3) {
        /* 4. Restore Stock WinCE OS */
        exe = pick_flasher();
        if (!exe || !file_exists(P_BACKUP_CHK)) {
            set_status(u"ERROR: Verified backup or AzeraFlasher.exe not found.");
            show_modal(u"Restore Stock OS", u"Verified backup (\\DiskB\\AZERA-RESTORE\\backup-verified.chk) or AzeraFlasher.exe not found.",
                       MODAL_OK, RGB_C(186, 56, 56), u"OK", (const W*)0, (const W*)0);
        } else if (show_modal(u"Confirm Stock OS Restore",
                              u"Restore original Hyundai stock WinCE 6.0 OS from USB backup?\r\n\r\nDo NOT turn off car power during restore.",
                              MODAL_YESNO, RGB_C(176, 72, 72), u"YES, RESTORE", u"CANCEL", (const W*)0) == IDYES) {
            set_status(u"Restoring stock Hyundai WinCE OS... DO NOT POWER OFF!");
            if (!run_tool_wait(exe, u"/restore", &code)) {
                set_status(u"ERROR: Failed to launch AzeraFlasher.exe /restore");
            } else {
                show_result_box(u"Restore Stock OS",
                                u"Stock Hyundai WinCE OS restored & verified! Reboot car now.",
                                u"Stock OS restore FAILED", code);
            }
        }
    } else if (id == 4) {
        /* 5. Restore Stock EBOOT */
        exe = pick_boot_flasher();
        if (!exe) {
            set_status(u"ERROR: AzeraBootFlasher.exe not found.");
            show_modal(u"Restore Stock EBOOT", u"AzeraBootFlasher.exe not found on USB or ROM.",
                       MODAL_OK, RGB_C(186, 56, 56), u"OK", (const W*)0, (const W*)0);
        } else if (show_modal(u"Confirm EBOOT Restore",
                              u"Restore original Hyundai stock EBOOT bootloader from USB backup?\r\n\r\nDo NOT turn off car power.",
                              MODAL_YESNO, RGB_C(176, 72, 72), u"YES, RESTORE", u"CANCEL", (const W*)0) == IDYES) {
            set_status(u"Restoring stock Hyundai EBOOT...");
            if (!run_tool_wait(exe, u"/restore-eboot", &code)) {
                set_status(u"ERROR: Failed to launch AzeraBootFlasher.exe /restore-eboot");
            } else {
                show_result_box(u"Restore Stock EBOOT",
                                u"Stock EBOOT restored & verified! Reboot car now.",
                                u"Stock EBOOT restore FAILED", code);
            }
        }
    } else if (id == 5) {
        /* 6. Launch Linux 6.6 Now (USB Test) */
        exe = pick_chainloader();
        if (!exe || !file_exists(P_LINUX_ZIMAGE)) {
            set_status(u"ERROR: Missing AzeraChainload.exe or \\DiskB\\AZERA-LINUX\\zImage.");
            show_modal(u"Launch Linux 6.6", u"Missing AzeraChainload.exe or \\DiskB\\AZERA-LINUX\\zImage on USB.",
                       MODAL_OK, RGB_C(186, 56, 56), u"OK", (const W*)0, (const W*)0);
        } else if (show_modal(u"Launch Linux 6.6 Now",
                              u"Chainload Linux 6.6 LTS live from USB right now?\r\n\r\nZero flash changes — turning the car off returns cleanly to WinCE.",
                              MODAL_YESNO, RGB_C(42, 152, 224), u"YES, LAUNCH", u"CANCEL", (const W*)0) == IDYES) {
            mark_pending_ramlog();
            set_status(u"Launching Linux 6.6 LTS via AzeraChainload.exe...");
            if (!run_tool_wait_ms(exe, (const W*)0, 15000u, &code)) {
                set_status(u"ERROR: AzeraChainload.exe timed out or failed to launch. Check AzeraChainload.log.");
            } else {
                show_result_box(u"Launch Linux 6.6",
                                u"AzeraChainload finished.",
                                u"AzeraChainload returned error", code);
            }
        }
    } else if (id == 6) {
        /* 7. Toggle Auto-Boot Linux USB Flag */
        toggle_linux_boot_flag();
    } else if (id == 7) {
        /* 8. Install Zero-Brick Dual-OS U-Boot */
        exe = pick_boot_flasher();
        if (!exe || !file_exists(P_UBOOT_BIN)) {
            set_status(u"ERROR: Missing AzeraBootFlasher.exe or azera-uboot-eboot.bin.");
            show_modal(u"Install Dual-OS U-Boot", u"Missing AzeraBootFlasher.exe or \\DiskB\\AZERA-UBOOT\\azera-uboot-eboot.bin.",
                       MODAL_OK, RGB_C(186, 56, 56), u"OK", (const W*)0, (const W*)0);
        } else if (show_modal(u"Confirm Dual-OS U-Boot",
                              u"Install Zero-Brick Dual-OS U-Boot?\r\n\r\n1. Backs up stock EBOOT to USB + Golden Slot.\r\n2. Installs failsafe U-Boot with auto-fallback.\r\nDo NOT turn off car power (~10 seconds).",
                              MODAL_YESNO, RGB_C(138, 92, 214), u"YES, INSTALL", u"CANCEL", (const W*)0) == IDYES) {
            set_status(u"Installing Zero-Brick Dual-OS U-Boot... DO NOT POWER OFF!");
            wcopy(args, 300, u"/flash-uboot ");
            wcat(args, 300, P_UBOOT_BIN);
            if (!run_tool_wait(exe, args, &code)) {
                set_status(u"ERROR: Failed to launch AzeraBootFlasher.exe /flash-uboot");
            } else {
                show_result_box(u"Install Dual-OS U-Boot",
                                u"Zero-Brick Dual-OS U-Boot installed & verified! Stock EBOOT backed up safely.",
                                u"U-Boot install FAILED", code);
            }
        }
    } else if (id == 8) {
        /* 9. Flash Linux 6.6 to Internal eMMC */
        exe = pick_boot_flasher();
        if (!exe || !file_exists(P_LINUX_SLOT)) {
            set_status(u"ERROR: Missing AzeraBootFlasher.exe or azera-linux-slot.bin.");
            show_modal(u"Flash Linux to eMMC", u"Missing AzeraBootFlasher.exe or \\DiskB\\AZERA-LINUX\\azera-linux-slot.bin.",
                       MODAL_OK, RGB_C(186, 56, 56), u"OK", (const W*)0, (const W*)0);
        } else if (show_modal(u"Confirm Linux eMMC Flash",
                              u"Flash Linux 6.6 LTS (~7 MB) into internal eMMC Slot A?\r\n\r\nAfter this, Linux boots standalone even without USB.\r\nDo NOT turn off car power (~15 seconds).",
                              MODAL_YESNO, RGB_C(36, 158, 162), u"YES, FLASH", u"CANCEL", (const W*)0) == IDYES) {
            set_status(u"Flashing Linux 6.6 LTS to internal eMMC Slot A... DO NOT POWER OFF!");
            wcopy(args, 300, u"/flash-linux ");
            wcat(args, 300, P_LINUX_SLOT);
            if (!run_tool_wait(exe, args, &code)) {
                set_status(u"ERROR: Failed to launch AzeraBootFlasher.exe /flash-linux");
            } else {
                show_result_box(u"Flash Linux 6.6 to eMMC",
                                u"Linux 6.6 LTS flashed & CRC32-verified in internal eMMC Slot A! Use button 10 to set default boot OS.",
                                u"Linux eMMC flash FAILED", code);
            }
        }
    } else if (id == 9) {
        /* 10. Set Default Boot OS */
        exe = pick_boot_flasher();
        if (!exe) {
            set_status(u"ERROR: AzeraBootFlasher.exe not found.");
            show_modal(u"Set Default Boot OS", u"AzeraBootFlasher.exe not found.",
                       MODAL_OK, RGB_C(186, 56, 56), u"OK", (const W*)0, (const W*)0);
        } else {
            I32 choice = show_modal(u"Set Default Boot OS",
                                    u"Choose which OS Zero-Brick U-Boot starts automatically on power-on:\r\n\r\nLINUX = Boot Linux 6.6 LTS (Internal eMMC)\r\nWINCE = Boot Native WinCE 6.0",
                                    MODAL_YESNOCANCEL, RGB_C(62, 136, 198),
                                    u"LINUX 6.6", u"WINCE 6.0", u"CANCEL");
            if (choice == IDYES) {
                set_status(u"Setting default boot OS -> Linux 6.6 LTS (Slot A)...");
                if (run_tool_wait(exe, u"/set-boot-linux", &code)) {
                    show_result_box(u"Default Boot OS",
                                    u"Default boot OS set to Linux 6.6 LTS! Reboot car to start Linux natively.",
                                    u"Failed to set Linux default", code);
                }
            } else if (choice == IDNO) {
                set_status(u"Setting default boot OS -> Native WinCE 6.0...");
                if (run_tool_wait(exe, u"/set-boot-wince", &code)) {
                    show_result_box(u"Default Boot OS",
                                    u"Default boot OS set to Native WinCE 6.0! Reboot car to start WinCE.",
                                    u"Failed to set WinCE default", code);
                }
            }
        }
    }

    g_busy = 0;
    if (g_hwnd) InvalidateRect(g_hwnd, (const RECT*)0, 0);
}

/* ---- Painting ---- */
static void draw_box(H dc, I32 x, I32 y, I32 w, I32 h, U32 fill, U32 border) {
    H br = CreateSolidBrush(fill);
    H pen = CreatePen(0, 1, border);
    H ob = SelectObject(dc, br);
    H op = SelectObject(dc, pen);
    Rectangle(dc, x, y, x + w, y + h);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(br);
    DeleteObject(pen);
}

static void draw_text_rect(H dc, H font, U32 color, const W* text, I32 x, I32 y, I32 w, I32 h, U32 fmt) {
    RECT r;
    H of;
    r.left = x; r.top = y; r.right = x + w; r.bottom = y + h;
    of = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT_BK);
    SetTextColor(dc, color);
    DrawTextW(dc, text, -1, &r, fmt);
    SelectObject(dc, of);
}

static void paint_modal(H dc) {
    I32 i;
    /* Crisp outer drop-frame + dark high-contrast panel offset LEFT (x=28..536, y=74..372) */
    draw_box(dc, MDL_X - 4, MDL_Y - 4, MDL_W + 8, MDL_H + 8, RGB_C(4, 8, 14), RGB_C(130, 196, 255));
    draw_box(dc, MDL_X, MDL_Y, MDL_W, MDL_H, RGB_C(16, 26, 42), RGB_C(110, 178, 240));
    /* Header bar */
    draw_box(dc, MDL_X + 1, MDL_Y + 1, MDL_W - 2, 46, g_modal_accent, g_modal_accent);
    draw_text_rect(dc, g_font_title, RGB_C(255, 255, 255), g_modal_title,
                   MDL_X + 16, MDL_Y + 6, MDL_W - 32, 34, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    /* Body text */
    draw_text_rect(dc, g_font_btn, RGB_C(235, 244, 255), g_modal_body,
                   MDL_X + 18, MDL_Y + 60, MDL_W - 36, MDL_H - 140, DT_LEFT | DT_WORDBREAK);
    /* Large touch-friendly action buttons */
    for (i = 0; i < g_modal_nbtns; i++) {
        const RECT* rc = &g_modal_btn_rc[i];
        I32 down = (g_modal_pressed == i);
        U32 fill, brd;
        if (g_modal_val[i] == IDYES || g_modal_val[i] == IDOK) {
            fill = down ? RGB_C(46, 196, 140) : RGB_C(28, 144, 102);
            brd  = RGB_C(130, 242, 198);
        } else if (g_modal_val[i] == IDNO) {
            fill = down ? RGB_C(196, 72, 72) : RGB_C(136, 46, 52);
            brd  = RGB_C(242, 150, 150);
        } else {
            fill = down ? RGB_C(78, 96, 122) : RGB_C(48, 60, 80);
            brd  = RGB_C(156, 180, 210);
        }
        draw_box(dc, rc->left, rc->top, rc->right - rc->left, rc->bottom - rc->top, fill, brd);
        draw_text_rect(dc, g_font_title, RGB_C(255, 255, 255), g_modal_lbl[i],
                       rc->left, rc->top, rc->right - rc->left, rc->bottom - rc->top,
                       DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}

static void paint_ui(H hwnd) {
    PAINTSTRUCT ps;
    H dc = BeginPaint(hwnd, &ps);
    RECT full = { 0, 0, 800, 480 };
    H bg = CreateSolidBrush(RGB_C(11, 17, 27));
    I32 i;
    I32 usb_ok = dir_exists(P_DISKB);
    I32 bkp_ok = file_exists(P_BACKUP_CHK);
    I32 lnx_on = file_exists(P_LINUX_FLAG);

    FillRect(dc, &full, bg);
    DeleteObject(bg);

    /* Top Header */
    draw_box(dc, 0, 0, 800, 54, RGB_C(18, 28, 44), RGB_C(40, 74, 114));
    draw_text_rect(dc, g_font_title, RGB_C(238, 246, 255),
                   u"AZERA HG INSTALLER  v1.2.3",
                   16, 8, 410, 38, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    /* Live Status Badges */
    draw_box(dc, 434, 12, 74, 30, usb_ok ? RGB_C(22, 86, 58) : RGB_C(124, 34, 34), RGB_C(78, 124, 168));
    draw_text_rect(dc, g_font_sub, RGB_C(235, 248, 255), usb_ok ? u"USB: OK" : u"NO USB",
                   434, 12, 74, 30, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    draw_box(dc, 514, 12, 82, 30, bkp_ok ? RGB_C(22, 86, 58) : RGB_C(116, 78, 20), RGB_C(78, 124, 168));
    draw_text_rect(dc, g_font_sub, RGB_C(235, 248, 255), bkp_ok ? u"BKP: OK" : u"NO BKP",
                   514, 12, 82, 30, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    draw_box(dc, 602, 12, 82, 30, lnx_on ? RGB_C(32, 108, 178) : RGB_C(42, 54, 72), RGB_C(78, 124, 168));
    draw_text_rect(dc, g_font_sub, RGB_C(235, 248, 255), lnx_on ? u"FLAG: ON" : u"FLAG: OFF",
                   602, 12, 82, 30, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    /* EXIT button */
    draw_box(dc, EXIT_X, EXIT_Y, EXIT_W, EXIT_H,
             (g_pressed_btn == 99) ? RGB_C(170, 52, 52) : RGB_C(112, 38, 46),
             RGB_C(224, 120, 120));
    draw_text_rect(dc, g_font_btn, RGB_C(255, 240, 240), u"EXIT",
                   EXIT_X, EXIT_Y, EXIT_W, EXIT_H, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    /* 10 Big Touchscreen Buttons */
    for (i = 0; i < NUM_BTNS; i++) {
        const BTN_DEF* b = &g_btns[i];
        I32 down = (!g_modal_active && g_pressed_btn == i);
        U32 fill = down ? RGB_C(44, 76, 118) : RGB_C(22, 34, 52);
        U32 border = down ? RGB_C(146, 206, 255) : RGB_C(52, 84, 122);
        U32 bar_col = b->accent;
        const W* title = b->title;
        if (i == 6) {
            bar_col = lnx_on ? RGB_C(48, 186, 122) : RGB_C(88, 118, 206);
            title = lnx_on ? u"7. Auto-Boot Linux USB: [ON]" : u"7. Auto-Boot Linux USB: [OFF]";
        }
        draw_box(dc, b->x, b->y, b->w, b->h, fill, border);
        draw_box(dc, b->x + 1, b->y + 1, 8, b->h - 2, bar_col, bar_col);
        draw_text_rect(dc, g_font_btn, RGB_C(242, 248, 255), title,
                       b->x + 16, b->y + 5, b->w - 22, 25, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_text_rect(dc, g_font_sub, RGB_C(156, 186, 218), b->sub,
                       b->x + 16, b->y + 30, b->w - 22, 22, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }

    /* Bottom Status Log Panel (fits cleanly above 26px WinCE taskbar) */
    draw_box(dc, 14, 384, 772, 68, RGB_C(14, 22, 34), RGB_C(56, 94, 138));
    draw_text_rect(dc, g_font_log, RGB_C(138, 174, 210), g_status_lines[0],
                   24, 388, 752, 20, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    draw_text_rect(dc, g_font_log, RGB_C(176, 206, 236), g_status_lines[1],
                   24, 408, 752, 20, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    draw_text_rect(dc, g_font_log, RGB_C(112, 228, 182), g_status_lines[2],
                   24, 428, 752, 20, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    /* Render left-offset in-app modal directly on top whenever active */
    if (g_modal_active) {
        paint_modal(dc);
    }

    EndPaint(hwnd, &ps);
}

static I32 hit_test_modal(I32 x, I32 y) {
    I32 i;
    for (i = 0; i < g_modal_nbtns; i++) {
        const RECT* rc = &g_modal_btn_rc[i];
        if (x >= rc->left && x < rc->right && y >= rc->top && y < rc->bottom) return i;
    }
    return -1;
}

static I32 hit_test(I32 x, I32 y) {
    I32 i;
    if (x >= EXIT_X && x < EXIT_X + EXIT_W && y >= EXIT_Y && y < EXIT_Y + EXIT_H) return 99;
    for (i = 0; i < NUM_BTNS; i++) {
        const BTN_DEF* b = &g_btns[i];
        if (x >= b->x && x < b->x + b->w && y >= b->y && y < b->y + b->h) return i;
    }
    return -1;
}

static I32 wnd_proc(H hwnd, U32 msg, U32 wp, I32 lp) {
    if (msg == WM_ERASEBKGND) return 1;
    if (msg == WM_PAINT) {
        paint_ui(hwnd);
        return 0;
    }
    if (msg == WM_LBUTTONDOWN) {
        I32 x = (I32)(lp & 0xFFFF);
        I32 y = (I32)((lp >> 16) & 0xFFFF);
        if (g_modal_active) {
            g_modal_pressed = hit_test_modal(x, y);
            InvalidateRect(hwnd, (const RECT*)0, 0);
            return 0;
        }
        g_pressed_btn = hit_test(x, y);
        if (g_pressed_btn >= 0) InvalidateRect(hwnd, (const RECT*)0, 0);
        return 0;
    }
    if (msg == WM_LBUTTONUP) {
        I32 x = (I32)(lp & 0xFFFF);
        I32 y = (I32)((lp >> 16) & 0xFFFF);
        if (g_modal_active) {
            I32 hit = hit_test_modal(x, y);
            I32 prev = g_modal_pressed;
            g_modal_pressed = -1;
            if (hit >= 0 && hit == prev) {
                g_modal_result = g_modal_val[hit];
                g_modal_active = 0;
            }
            InvalidateRect(hwnd, (const RECT*)0, 0);
            return 0;
        }
        {
            I32 hit = hit_test(x, y);
            I32 prev = g_pressed_btn;
            g_pressed_btn = -1;
            InvalidateRect(hwnd, (const RECT*)0, 0);
            if (hit >= 0 && hit == prev) {
                if (hit == 99) {
                    PostQuitMessage(0);
                } else {
                    handle_button(hit);
                }
            }
        }
        return 0;
    }
    if (msg == WM_DESTROY) {
        g_modal_active = 0;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static H make_font(I32 px, I32 weight) {
    LOGFONTW lf;
    mem_zero(&lf, sizeof(lf));
    lf.lfHeight = -px;
    lf.lfWeight = weight;
    wcopy(lf.lfFaceName, 32, u"Tahoma");
    return CreateFontIndirectW(&lf);
}

void AzeraInstallerEntry(void) {
    static const W cls_name[] = u"AzeraInstallerWnd";
    static const W wnd_title[] = u"Azera All-In-One Installer";
    WNDCLASSW wc;
    MSG msg;
    H hInst = GetModuleHandleW((const W*)0);

    mem_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = hInst;
    wc.lpszClassName = cls_name;
    RegisterClassW(&wc);

    g_font_title = make_font(18, 700);
    g_font_btn   = make_font(15, 700);
    g_font_sub   = make_font(12, 400);
    g_font_log   = make_font(13, 400);

    wcopy(g_status_lines[0], 140, u"Azera HG All-In-One Installer v1.2.3 Ready.");
    wcopy(g_status_lines[1], 140, u"Tap [2] for WinCE v1.2.3 + Dreamcast chime, [3] Clear Map/HGaMedia, [6] Linux 6.6.");
    wcopy(g_status_lines[2], 140, u"Log file: \\DiskB\\AzeraInstaller.log");

    g_hwnd = CreateWindowExW(0x00000008u, cls_name, wnd_title, WS_POPUP | WS_VISIBLE,
                             0, 0, 800, 480, (H)0, (H)0, hInst, (void*)0);
    if (!g_hwnd) {
        ExitThread(1u);
        return;
    }

    ShowWindow(g_hwnd, 5);
    UpdateWindow(g_hwnd);
    log_usb(u"=== AzeraInstaller v1.2.4 Started ===");

    /* Only harvest a Linux SDRAM crash log right after a Linux launch (pending-ramlog.flag),
     * deleting the flag FIRST and bounding the wait to 2.5s so Installer NEVER freezes on open. */
    if (file_exists(P_LINUX_PEND_DUMP)) {
        const W* cl = pick_chainloader();
        U32 dumped = 0u;
        DeleteFileW(P_LINUX_PEND_DUMP);
        if (cl && run_tool_wait_ms(cl, u"/dump", 2500u, &dumped) && dumped > 0u && dumped < 0x100000u) {
            W msg_buf[140];
            wcopy(msg_buf, 140, u"CAPTURED Linux crash log -> \\DiskB\\AzeraLinuxPanic.log (");
            wcat_u32(msg_buf, 140, dumped);
            wcat(msg_buf, 140, u" B)!");
            set_status(msg_buf);
            log_usb(msg_buf);
        }
    }

    while (GetMessageW(&msg, (H)0, 0u, 0u) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_font_title) DeleteObject(g_font_title);
    if (g_font_btn)   DeleteObject(g_font_btn);
    if (g_font_sub)   DeleteObject(g_font_sub);
    if (g_font_log)   DeleteObject(g_font_log);
    ExitThread(0u);
}
