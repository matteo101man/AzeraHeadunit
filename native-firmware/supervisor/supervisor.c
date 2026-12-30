#include "supervisor_core.h"

/*
 * Azera Native Firmware Boot Supervisor (ROM AutoStartUp.exe / HKLM\Init Launch100)
 *
 * Boot sequence:
 *  1. Parse numeric LaunchID from GetCommandLineW() (default 100) and call SignalStarted().
 *  2. Log [AZERA-NATIVE-BOOT] telemetry to OutputDebugStringW, \DiskB\AzeraNativeBoot.log
 *     (if USB DiskB is mounted), and \DiskA3\AzeraNative\boot.log (if DiskA3 is mounted).
 *  3. Safety Gate 1 (USB Stock Restore): if \DiskB\AZERA-RESTORE\restore.flag exists,
 *     launch AzeraFlasher.exe /restore (USB copy preferred, else \Windows\AzeraFlasher.exe)
 *     and wait. Never launches UI over an active restore!
 *  4. Hybrid Gate 2 (Optional Linux Chainload): if \DiskB\AZERA-LINUX\boot.flag and
 *     \DiskB\AZERA-LINUX\zImage both exist, launch AzeraChainload.exe (\Windows preferred,
 *     else USB copy) and wait.
 *  5. Native Path A Boot: never locks DiskA/DiskA2, never launches any factory HMI apps.
 *     Launches \DiskA3\GMarket\GMarket.exe (when \DiskA3\AzeraNative\override.flag exists)
 *     or \Windows\GMarket.exe, monitors exit status, and automatically falls back to
 *     \Windows\explorer.exe with [AZERA-NATIVE-BOOT] FALLBACK_EXPLORER if the UI exits
 *     abnormally twice within 15 seconds.
 */

static const SUP_U16 PATH_DISKB_DIR[]          = u"\\DiskB";
static const SUP_U16 PATH_DISKB_LOG[]          = u"\\DiskB\\AzeraNativeBoot.log";
static const SUP_U16 PATH_DISKA3_DIR[]         = u"\\DiskA3";
static const SUP_U16 PATH_DISKA3_NATIVE_DIR[]  = u"\\DiskA3\\AzeraNative";
static const SUP_U16 PATH_DISKA3_LOG[]         = u"\\DiskA3\\AzeraNative\\boot.log";

static const SUP_U16 PATH_RESTORE_FLAG[]       = u"\\DiskB\\AZERA-RESTORE\\restore.flag";
static const SUP_U16 PATH_RESTORE_EBOOT_FLAG[] = u"\\DiskB\\AZERA-RESTORE\\restore-eboot.flag";
static const SUP_U16 PATH_FLASH_AUTO_FLAG[]    = u"\\DiskB\\AZERA-FLASH\\flash.flag";
static const SUP_U16 PATH_RESTORE_USB_EXE[]    = u"\\DiskB\\AZERA-RESTORE\\AzeraFlasher.exe";
static const SUP_U16 PATH_BOOTFLASH_USB_EXE[]  = u"\\DiskB\\AZERA-RESTORE\\AzeraBootFlasher.exe";
static const SUP_U16 PATH_BOOTFLASH_ROM_EXE[]  = u"\\Windows\\AzeraBootFlasher.exe";
static const SUP_U16 PATH_FLASH_USB_EXE[]      = u"\\DiskB\\AZERA-FLASH\\AzeraFlasher.exe";
static const SUP_U16 PATH_RESTORE_ROM_EXE[]    = u"\\Windows\\AzeraFlasher.exe";
static const SUP_U16 CMD_RESTORE_ARG[]         = u"/restore";
static const SUP_U16 CMD_RESTORE_EBOOT_ARG[]   = u"/restore-eboot";
static const SUP_U16 CMD_FLASH_AUTO_ARG[]      = u"/auto";

static const SUP_U16 PATH_LINUX_FLAG[]         = u"\\DiskB\\AZERA-LINUX\\boot.flag";
static const SUP_U16 PATH_LINUX_ZIMAGE[]       = u"\\DiskB\\AZERA-LINUX\\zImage";
static const SUP_U16 PATH_LINUX_ROM_EXE[]      = u"\\Windows\\AzeraChainload.exe";
static const SUP_U16 PATH_LINUX_USB_EXE[]      = u"\\DiskB\\AZERA-LINUX\\AzeraChainload.exe";

static const SUP_U16 PATH_OVERRIDE_FLAG[]      = u"\\DiskA3\\AzeraNative\\override.flag";
static const SUP_U16 PATH_OVERRIDE_GMARKET[]   = u"\\DiskA3\\GMarket\\GMarket.exe";
static const SUP_U16 PATH_STAGED_GMARKET_NEW[] = u"\\DiskA3\\GMarket\\GMarket.new";
static const SUP_U16 PATH_ROM_GMARKET[]        = u"\\Windows\\GMarket.exe";
static const SUP_U16 PATH_ROM_SPLASH[]         = u"\\Windows\\AzeraBootSplash.exe";
static const SUP_U16 PATH_ROM_EXPLORER[]       = u"\\Windows\\explorer.exe";

static const SUP_U16 PATH_DISKA3_NO_MIM_FLAG[] = u"\\DiskA3\\AzeraNative\\disable-mim.flag";
static const SUP_U16 PATH_DISKB_NO_MIM_FLAG[]  = u"\\DiskB\\AZERA-NATIVE\\disable-mim.flag";
static const SUP_U16 CMD_NATIVE_MIM_ARG[]      = u"/native-mim";

/* Lightweight vehicle hardware daemons (GPS COM2 + Parrot BT COM4, no HGaMedia/HMA2Navi bloat) */
static const SUP_U16 PATH_DRFISH_EXE[]         = u"\\DiskA\\Application\\Navi\\DrFish.exe";
static const SUP_U16 PATH_PCOMH_EXE[]          = u"\\DiskA\\Application\\Bt\\HGaPcomH.exe";
static const SUP_U16 PATH_BT_FACTORY_EXE[]     = u"\\DiskA\\Application\\BT\\btNeoP.exe";
static const SUP_U16 PATH_BT_BRIDGE_EXE[]      = u"\\DiskA3\\GMarketBT\\btNeoP.exe";
static const SUP_U16 PATH_BT_BRIDGE_DLL[]      = u"\\DiskA3\\GMarketBT\\ABH.dll";
static const SUP_U16 WND_CLASS_PCOMH[]         = u"PComH";

static SUP_I32 sup_dir_exists(const SUP_U16* path) {
    SUP_U32 attr = GetFileAttributesW(path);
    return (attr != SUP_INVALID_ATTRS) && ((attr & SUP_ATTR_DIRECTORY) != 0u);
}

static SUP_I32 sup_file_exists(const SUP_U16* path) {
    SUP_U32 attr = GetFileAttributesW(path);
    return (attr != SUP_INVALID_ATTRS) && ((attr & SUP_ATTR_DIRECTORY) == 0u);
}

static void sup_append_file_line(const SUP_U16* path, const char* line, SUP_U32 len) {
    SUP_HANDLE h = CreateFileW(
        path,
        SUP_GENERIC_WRITE,
        SUP_FILE_SHARE_READ | SUP_FILE_SHARE_WRITE,
        (void*)0,
        SUP_OPEN_ALWAYS,
        SUP_FILE_ATTRIBUTE_NORM,
        (SUP_HANDLE)0
    );
    if (h != SUP_INVALID_HANDLE && h != (SUP_HANDLE)0) {
        SUP_U32 written = 0;
        SetFilePointer(h, 0, (SUP_I32*)0, SUP_FILE_END);
        WriteFile(h, line, len, &written, (void*)0);
        FlushFileBuffers(h);
        CloseHandle(h);
    }
}

static void sup_log(const char* msg) {
    char    abuf[256];
    SUP_U16 wbuf[256];
    SUP_U32 pos = 0;

    pos = sup_append_a(abuf, pos, sizeof(abuf), "[AZERA-NATIVE-BOOT] ");
    pos = sup_append_a(abuf, pos, sizeof(abuf), msg);
    pos = sup_append_a(abuf, pos, sizeof(abuf), "\r\n");

    sup_ascii_to_wide(abuf, wbuf, 256u);
    OutputDebugStringW(wbuf);

    if (sup_dir_exists(PATH_DISKB_DIR)) {
        sup_append_file_line(PATH_DISKB_LOG, abuf, pos);
    }
    if (sup_dir_exists(PATH_DISKA3_DIR)) {
        if (!sup_dir_exists(PATH_DISKA3_NATIVE_DIR)) {
            CreateDirectoryW(PATH_DISKA3_NATIVE_DIR, (void*)0);
        }
        sup_append_file_line(PATH_DISKA3_LOG, abuf, pos);
    }
}

static void sup_log_u32(const char* prefix, SUP_U32 val) {
    char buf[160];
    SUP_U32 pos = 0;
    pos = sup_append_a(buf, pos, sizeof(buf), prefix);
    pos = sup_append_u32_a(buf, pos, sizeof(buf), val);
    sup_log(buf);
}

static void sup_log_exit(const char* tag, SUP_U32 code, SUP_U32 tick) {
    char buf[192];
    SUP_U32 pos = 0;
    pos = sup_append_a(buf, pos, sizeof(buf), tag);
    pos = sup_append_a(buf, pos, sizeof(buf), " code=");
    pos = sup_append_hex_a(buf, pos, sizeof(buf), code);
    pos = sup_append_a(buf, pos, sizeof(buf), " tick=");
    pos = sup_append_u32_a(buf, pos, sizeof(buf), tick);
    sup_log(buf);
}

static SUP_I32 sup_launch_and_wait(const SUP_U16* exe_path, const SUP_U16* cmdline, SUP_U32* out_exit) {
    SUP_PROCESS_INFO pi;
    SUP_U32 exit_code = 0xFFFFFFFFu;
    sup_zero(&pi, sizeof(pi));

    if (!CreateProcessW(exe_path, cmdline, (void*)0, (void*)0, 0, 0u, (void*)0, (void*)0, (void*)0, &pi)) {
        if (out_exit) *out_exit = 0xFFFFFFFFu;
        return 0;
    }

    WaitForSingleObject(pi.hProcess, SUP_INFINITE);
    GetExitCodeProcess(pi.hProcess, &exit_code);
    if (pi.hThread)  CloseHandle(pi.hThread);
    if (pi.hProcess) CloseHandle(pi.hProcess);
    if (out_exit) *out_exit = exit_code;
    return 1;
}

static void sup_launch_explorer_fallback(void) {
    SUP_PROCESS_INFO pi;
    sup_zero(&pi, sizeof(pi));
    sup_log("FALLBACK_EXPLORER");
    if (CreateProcessW(PATH_ROM_EXPLORER, (const SUP_U16*)0,
                       (void*)0, (void*)0, 0, 0u, (void*)0, (void*)0, (void*)0, &pi)) {
        if (pi.hThread)  CloseHandle(pi.hThread);
        if (pi.hProcess) CloseHandle(pi.hProcess);
    } else {
        sup_log("FALLBACK_EXPLORER_LAUNCH_FAILED");
    }
}

static SUP_I32 sup_spawn_bg(const SUP_U16* exe_path) {
    SUP_PROCESS_INFO pi;
    sup_zero(&pi, sizeof(pi));
    if (!CreateProcessW(exe_path, (const SUP_U16*)0,
                        (void*)0, (void*)0, 0, 0u, (void*)0, (void*)0, (void*)0, &pi)) {
        return 0;
    }
    if (pi.hThread)  CloseHandle(pi.hThread);
    if (pi.hProcess) CloseHandle(pi.hProcess);
    return 1;
}

static SUP_U32 sup_car_daemons_thread(void* unused) {
    SUP_HANDLE bt_lock = SUP_INVALID_HANDLE;
    SUP_I32 use_bridge = 0;
    SUP_U32 waited;
    (void)unused;

    /* Brief 150 ms yield so AzeraBootSplash opens its window first, then warm up
     * Bluetooth (HGaPcomH + btNeoP) during the 2.75 s boot animation so BT is ready
     * immediately when GMarket appears and never steals foreground 5 s later. */
    Sleep(150u);

    /* Parrot Bluetooth daemon (COM4: HGaPcomH -> GMarketBT bridge or factory btNeoP) */
    if (sup_file_exists(PATH_PCOMH_EXE)) {
        if (sup_file_exists(PATH_BT_BRIDGE_EXE) && sup_file_exists(PATH_BT_BRIDGE_DLL)) {
            /* Hold factory btNeoP.exe exclusively so HGaPcomH cannot launch the stock copy */
            bt_lock = CreateFileW(PATH_BT_FACTORY_EXE, SUP_GENERIC_READ, 0u, (void*)0,
                                  SUP_OPEN_EXISTING, SUP_FILE_ATTRIBUTE_NORM, (SUP_HANDLE)0);
            if (bt_lock != SUP_INVALID_HANDLE && bt_lock != (SUP_HANDLE)0) {
                use_bridge = 1;
            }
        }
        if (sup_spawn_bg(PATH_PCOMH_EXE)) {
            sup_log("DAEMON_PCOMH_STARTED");
            if (use_bridge) {
                for (waited = 0; waited < 6000u; waited += 100u) {
                    if (FindWindowW(WND_CLASS_PCOMH, (const SUP_U16*)0)) break;
                    Sleep(100u);
                }
                if (sup_spawn_bg(PATH_BT_BRIDGE_EXE)) {
                    sup_log("DAEMON_BT_BRIDGE_STARTED");
                } else {
                    sup_log("DAEMON_BT_BRIDGE_FAILED");
                    CloseHandle(bt_lock);
                    bt_lock = SUP_INVALID_HANDLE;
                }
            }
        } else {
            sup_log("DAEMON_PCOMH_FAILED");
            if (bt_lock != SUP_INVALID_HANDLE && bt_lock != (SUP_HANDLE)0) {
                CloseHandle(bt_lock);
                bt_lock = SUP_INVALID_HANDLE;
            }
        }
    }
    /* Keep bt_lock open for supervisor lifetime if bridge is active */
    (void)bt_lock;
    return 0u;
}

void SupervisorEntry(void) {
    SUP_U16* cmd = GetCommandLineW();
    SUP_U32  launch_id = sup_parse_launch_id(cmd);
    SUP_U32  exit_code = 0u;
    SUP_CRASH_TRACKER tracker;
    const SUP_U16* ui_target;
    const SUP_U16* ui_cmdline = (const SUP_U16*)0;
    SUP_U32 launch_fails = 0u;

    /* Step 1: Signal WinCE HKLM\Init completion immediately */
    SignalStarted(launch_id);

    /* Step 2: Emit boot telemetry & disk logs */
    sup_log("START v1.2.3");
    sup_log_u32("SIGNAL_STARTED id=", launch_id);

    /* Step 3a: Safety Gate 1 — USB Stock Restore (highest priority, never launches UI) */
    if (sup_file_exists(PATH_RESTORE_FLAG)) {
        const SUP_U16* flasher = (const SUP_U16*)0;
        sup_log("GATE_USB_RESTORE_TRIGGERED");
        if (sup_file_exists(PATH_RESTORE_USB_EXE)) {
            flasher = PATH_RESTORE_USB_EXE;
            sup_log("GATE_USB_RESTORE_EXE=USB");
        } else if (sup_file_exists(PATH_RESTORE_ROM_EXE)) {
            flasher = PATH_RESTORE_ROM_EXE;
            sup_log("GATE_USB_RESTORE_EXE=ROM");
        }

        if (flasher) {
            if (sup_launch_and_wait(flasher, CMD_RESTORE_ARG, &exit_code)) {
                sup_log_exit("GATE_USB_RESTORE_DONE", exit_code, GetTickCount());
                ExitThread(exit_code);
                return;
            }
            sup_log("GATE_USB_RESTORE_LAUNCH_FAILED");
        } else {
            sup_log("GATE_USB_RESTORE_MISSING_FLASHER");
        }
        /* Safety rule: never launch UI over an active restore flag */
        sup_launch_explorer_fallback();
        ExitThread(2u);
        return;
    }

    /* Step 3b: Safety Gate 1b — USB Stock EBOOT Restore (never launches UI) */
    if (sup_file_exists(PATH_RESTORE_EBOOT_FLAG)) {
        const SUP_U16* flasher = (const SUP_U16*)0;
        sup_log("GATE_RESTORE_EBOOT_TRIGGERED");
        if (sup_file_exists(PATH_BOOTFLASH_USB_EXE)) {
            flasher = PATH_BOOTFLASH_USB_EXE;
            sup_log("GATE_RESTORE_EBOOT_EXE=USB");
        } else if (sup_file_exists(PATH_BOOTFLASH_ROM_EXE)) {
            flasher = PATH_BOOTFLASH_ROM_EXE;
            sup_log("GATE_RESTORE_EBOOT_EXE=ROM");
        } else if (sup_file_exists(PATH_RESTORE_USB_EXE)) {
            flasher = PATH_RESTORE_USB_EXE;
            sup_log("GATE_RESTORE_EBOOT_EXE=USB_LEGACY");
        } else if (sup_file_exists(PATH_RESTORE_ROM_EXE)) {
            flasher = PATH_RESTORE_ROM_EXE;
            sup_log("GATE_RESTORE_EBOOT_EXE=ROM_LEGACY");
        }

        if (flasher) {
            if (sup_launch_and_wait(flasher, CMD_RESTORE_EBOOT_ARG, &exit_code)) {
                sup_log_exit("GATE_RESTORE_EBOOT_DONE", exit_code, GetTickCount());
                ExitThread(exit_code);
                return;
            }
            sup_log("GATE_RESTORE_EBOOT_LAUNCH_FAILED");
        } else {
            sup_log("GATE_RESTORE_EBOOT_MISSING_FLASHER");
        }
        sup_launch_explorer_fallback();
        ExitThread(2u);
        return;
    }

    /* Step 3c: Safety Gate 1c — USB Signed Flasher Auto Mode */
    if (sup_file_exists(PATH_FLASH_AUTO_FLAG)) {
        const SUP_U16* flasher = (const SUP_U16*)0;
        sup_log("GATE_USB_FLASH_TRIGGERED");
        if (sup_file_exists(PATH_FLASH_USB_EXE)) {
            flasher = PATH_FLASH_USB_EXE;
            sup_log("GATE_USB_FLASH_EXE=USB");
        } else if (sup_file_exists(PATH_RESTORE_ROM_EXE)) {
            flasher = PATH_RESTORE_ROM_EXE;
            sup_log("GATE_USB_FLASH_EXE=ROM");
        }

        if (flasher) {
            if (sup_launch_and_wait(flasher, CMD_FLASH_AUTO_ARG, &exit_code)) {
                sup_log_exit("GATE_USB_FLASH_DONE", exit_code, GetTickCount());
                ExitThread(exit_code);
                return;
            }
            sup_log("GATE_USB_FLASH_LAUNCH_FAILED");
        } else {
            sup_log("GATE_USB_FLASH_MISSING_FLASHER");
        }
        sup_launch_explorer_fallback();
        ExitThread(2u);
        return;
    }

    /* Step 4: Hybrid Gate 2 — Optional Linux Chainload */
    if (sup_file_exists(PATH_LINUX_FLAG) && sup_file_exists(PATH_LINUX_ZIMAGE)) {
        const SUP_U16* loader = (const SUP_U16*)0;
        sup_log("GATE_LINUX_CHAINLOAD_TRIGGERED");
        if (sup_file_exists(PATH_LINUX_ROM_EXE)) {
            loader = PATH_LINUX_ROM_EXE;
            sup_log("GATE_LINUX_LOADER=ROM");
        } else if (sup_file_exists(PATH_LINUX_USB_EXE)) {
            loader = PATH_LINUX_USB_EXE;
            sup_log("GATE_LINUX_LOADER=USB");
        }

        if (loader) {
            if (sup_launch_and_wait(loader, (const SUP_U16*)0, &exit_code)) {
                sup_log_exit("GATE_LINUX_CHAINLOAD_DONE", exit_code, GetTickCount());
                ExitThread(exit_code);
                return;
            }
            sup_log("GATE_LINUX_CHAINLOAD_LAUNCH_FAILED");
        } else {
            sup_log("GATE_LINUX_LOADER_MISSING");
        }
    }

    /* Step 5: Native Path A Boot (never locks DiskA/DiskA2, never launches factory apps) */
    if (sup_file_exists(PATH_OVERRIDE_FLAG) && sup_file_exists(PATH_OVERRIDE_GMARKET)) {
        ui_target = PATH_OVERRIDE_GMARKET;
        sup_log("TARGET_OVERRIDE_DISKA3");
    } else {
        ui_target = PATH_ROM_GMARKET;
        sup_log("TARGET_ROM_GMARKET");
    }

    /* Native ROM v1.2: /native-mim is ON by default (no factory UComH/HGAMedia runs).
     * Bench/debug opt-out via disable-mim.flag on DiskA3 or DiskB. */
    if (sup_file_exists(PATH_DISKA3_NO_MIM_FLAG) || sup_file_exists(PATH_DISKB_NO_MIM_FLAG)) {
        ui_cmdline = (const SUP_U16*)0;
        sup_log("NATIVE_MIM_DISABLED_BY_FLAG");
    } else {
        ui_cmdline = CMD_NATIVE_MIM_ARG;
        sup_log("NATIVE_MIM_ENABLED");
    }

    sup_crash_tracker_init(&tracker);

    /* Start GPS + Wheel Speed + Gyro daemon (DrFish.exe on COM2) IMMEDIATELY so the
     * GPS receiver warms up during the Heron splash animation instead of lagging 10-15s. */
    if (sup_file_exists(PATH_DRFISH_EXE)) {
        if (sup_spawn_bg(PATH_DRFISH_EXE)) {
            sup_log("DAEMON_DRFISH_STARTED");
        } else {
            sup_log("DAEMON_DRFISH_FAILED");
        }
    }

    /* Launch lightweight background Bluetooth (HGaPcomH/bridge) thread while splash plays */
    {
        SUP_HANDLE hBg = CreateThread((void*)0, 0u, sup_car_daemons_thread, (void*)0, 0u, (SUP_U32*)0);
        if (hBg) CloseHandle(hBg);
    }

    /* Play the animated G.Market AI halftone heron boot splash + synced Dreamcast chime
     * at full CPU priority (235) for 2.2 s while animation finishes building, then launch
     * GMarket.exe silently underneath the WS_EX_TOPMOST splash so splash holds +0.5 s extra,
     * waits until GMarket + all services are up, and slowly fades out into GMarket! */
    if (sup_file_exists(PATH_ROM_SPLASH)) {
        if (sup_spawn_bg(PATH_ROM_SPLASH)) {
            sup_log("BOOT_SPLASH_STARTED");
            Sleep(2200u);
        }
    }

    for (;;) {
        sup_log("LAUNCH_UI");
        if (!sup_launch_and_wait(ui_target, ui_cmdline, &exit_code)) {
            launch_fails += 1u;
            sup_log_u32("LAUNCH_UI_FAILED attempt=", launch_fails);
            if (launch_fails >= SUP_MAX_LAUNCH_FAILS) {
                sup_launch_explorer_fallback();
                ExitThread(1u);
                return;
            }
            Sleep(SUP_RESTART_DELAY_MS);
            continue;
        }

        if (exit_code == 0u) {
            sup_log("TARGET_CLEAN_EXIT");
            ExitThread(0u);
            return;
        }

        /* GMarket self-update restart code (0x4155 'AU'): swap staged update & relaunch cleanly */
        if (exit_code == SUP_EXIT_SELF_UPDATE) {
            sup_log("TARGET_UPDATE_RESTART");
            sup_crash_tracker_init(&tracker);
            if (sup_file_exists(PATH_STAGED_GMARKET_NEW)) {
                (void)DeleteFileW(PATH_OVERRIDE_GMARKET);
                if (MoveFileW(PATH_STAGED_GMARKET_NEW, PATH_OVERRIDE_GMARKET)) {
                    sup_log("TARGET_UPDATE_APPLIED");
                    if (sup_file_exists(PATH_OVERRIDE_FLAG)) {
                        ui_target = PATH_OVERRIDE_GMARKET;
                    }
                } else {
                    sup_log("TARGET_UPDATE_SWAP_FAILED");
                }
            }
            continue;
        }

        {
            SUP_U32 now = GetTickCount();
            sup_log_exit("TARGET_ABNORMAL_EXIT", exit_code, now);
            if (sup_crash_tracker_record(&tracker, now)) {
                sup_launch_explorer_fallback();
                ExitThread(1u);
                return;
            }
            Sleep(SUP_RESTART_DELAY_MS);
        }
    }
}
