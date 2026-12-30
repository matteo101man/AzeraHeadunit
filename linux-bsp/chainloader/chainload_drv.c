/* SPDX-License-Identifier: GPL-2.0-only
 *
 * chainload_drv.c — WinCE 6.0 Kernel-Mode Stream Driver (ACL1:) for AzeraChainload.
 *
 * Why a kernel-mode DLL is mandatory on WinCE 6.0:
 *   Unlike WinCE 5.0, WinCE 6.0 enforces strict user/kernel isolation:
 *   user-mode EXEs cannot call AllocPhysMem (returns NULL / err=87),
 *   VirtualCopy(PAGE_PHYSICAL), SetKMode(1), or CP15 MMU shutdown instructions.
 *   Loading AzeraChainloadDrv.dll via RegisterDevice(L"ACL", 1, ...) runs
 *   ACL_IOControl directly inside NK.EXE in ARM SVC kernel mode with full
 *   physical memory allocation and CP15 privileges.
 */

#include <stdint.h>

#define AZERA_CHAINLOAD_KERNEL_DRV 1
#define IOCTL_AZERA_CHAINLOAD      0x00802000U

/* Re-use the exact validated chainloader implementation & boot_stub.S */
#include "chainload.c"

int32_t DllMain(void *hInst, uint32_t reason, void *reserved)
{
    (void)hInst;
    (void)reason;
    (void)reserved;
    return 1;
}

uint32_t ACL_Init(uint32_t context, const void *bus_context)
{
    (void)context;
    (void)bus_context;
    NKDbgPrintfW(u"[AzeraChainloadDrv] ACL_Init (kernel-mode NK.EXE)\r\n");
    return 0x41434C31U; /* 'ACL1' */
}

int32_t ACL_Deinit(uint32_t hDeviceContext)
{
    (void)hDeviceContext;
    return 1;
}

uint32_t ACL_Open(uint32_t hDeviceContext, uint32_t access, uint32_t share)
{
    (void)access;
    (void)share;
    return hDeviceContext;
}

int32_t ACL_Close(uint32_t hOpenContext)
{
    (void)hOpenContext;
    return 1;
}

uint32_t ACL_Read(uint32_t hOpen, void *buf, uint32_t count)
{
    (void)hOpen; (void)buf; (void)count;
    return 0U;
}

uint32_t ACL_Write(uint32_t hOpen, const void *buf, uint32_t count)
{
    (void)hOpen; (void)buf; (void)count;
    return 0U;
}

uint32_t ACL_Seek(uint32_t hOpen, int32_t amount, uint32_t type)
{
    (void)hOpen; (void)amount; (void)type;
    return 0xFFFFFFFFU;
}

void ACL_PowerUp(uint32_t hDeviceContext)
{
    (void)hDeviceContext;
}

void ACL_PowerDown(uint32_t hDeviceContext)
{
    (void)hDeviceContext;
}

int32_t ACL_IOControl(uint32_t hOpenContext, uint32_t dwCode,
                      const uint8_t *pBufIn, uint32_t dwLenIn,
                      uint8_t *pBufOut, uint32_t dwLenOut,
                      uint32_t *pdwActualOut)
{
    int32_t rc;
    (void)hOpenContext;
    (void)pBufIn;
    (void)dwLenIn;

    if (dwCode == IOCTL_AZERA_CHAINLOAD) {
        rc = azera_chainload_exec_kernel();
    } else if (dwCode == IOCTL_AZERA_DUMP_RAMLOG) {
        rc = azera_dump_ramlog_kernel();
    } else {
        return 0;
    }
    if (pBufOut && dwLenOut >= 4U) {
        pBufOut[0] = (uint8_t)(rc & 0xFF);
        pBufOut[1] = (uint8_t)((rc >> 8) & 0xFF);
        pBufOut[2] = (uint8_t)((rc >> 16) & 0xFF);
        pBufOut[3] = (uint8_t)((rc >> 24) & 0xFF);
        if (pdwActualOut)
            *pdwActualOut = 4U;
    }
    return 1;
}
