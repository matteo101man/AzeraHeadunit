/* SPDX-License-Identifier: GPL-2.0-only
 *
 * start.S — Bare-Metal ARMv7-A (Cortex-A8 / TI OMAP3530) Entry & Handoff Stubs
 * for Azera Zero-Brick Failsafe Stage-2 Bootloader (loaded by XLDR @ 0x87E00000).
 *
 * Entry assumptions (verified from stock xldrinand @ 0x40208180..0x4020823C):
 *   - Loaded from moviNAND sector 0x0100 (0x20000), length 0x40000 -> PA 0x87E00000.
 *   - Entered at 0x87E00000 in ARM SVC mode with MMU OFF, D-cache OFF, I-cache ON.
 *   - SDRAM (256 MiB @ 0x80000000..0x90000000), clocks, UART3, and HSMMC1 initialized.
 */

.syntax unified
.arm

.section .text.entry, "ax", %progbits
.balign 4
.global _start
.type _start, %function

_start:
    /* First word MUST be an unconditional ARM branch (0xEA......) just like stock EBOOT */
    b       _reset

    /* Embedded Stage-2 identification header at 0x87E00004..0x87E0001F */
    .word   0x42555A41          /* +0x04: "AZUB" magic */
    .word   0x00010000          /* +0x08: version 1.0 */
    .word   0x87E00000          /* +0x0C: link / load PA */
    .word   0x0003FE00          /* +0x10: max permitted image size */
    .word   __image_size        /* +0x14: actual linked image bytes */
    .word   0x00000000          /* +0x18: reserved */
    .word   0x00000000          /* +0x1C: reserved */

_reset:
    /* 1. Enter SVC mode with IRQ and FIQ masked */
    msr     cpsr_c, #0xD3

    /* 2. Ensure MMU, D-cache, and branch prediction are OFF; invalidate I-cache & TLB */
    mrc     p15, 0, r0, c1, c0, 0       /* Read SCTLR */
    bic     r0, r0, #0x0005             /* Clear M (bit 0) and C (bit 2) */
    bic     r0, r0, #0x0800             /* Clear Z (bit 11) */
    mcr     p15, 0, r0, c1, c0, 0       /* Write SCTLR */

    mov     r0, #0
    mcr     p15, 0, r0, c7, c5, 0       /* ICIALLU */
    mcr     p15, 0, r0, c7, c5, 6       /* BPIALL */
    mcr     p15, 0, r0, c8, c7, 0       /* TLBIALL */
    dsb     sy
    isb     sy

    /* 3. Set 8-byte aligned stack pointer below AZERA_RELOC_SCRATCH_PA (0x87F00000) */
    ldr     sp, =0x87EFE000

    /* 4. Zero .bss */
    ldr     r0, =__bss_start
    ldr     r1, =__bss_end
    mov     r2, #0
.Lbss_loop:
    cmp     r0, r1
    bhs     .Lbss_done
    str     r2, [r0], #4
    b       .Lbss_loop
.Lbss_done:

    /* 5. Enter C bootloader state machine */
    bl      stage2_main

.Lhalt:
    b       .Lhalt

.ltorg

/* ============================================================================
 * void azera_jump_linux(uint32_t zimage_pa, uint32_t dtb_pa)
 *   ARM Linux Kernel Boot ABI (Documentation/arm/booting.rst):
 *     - MMU OFF, D-cache OFF, I-cache invalidated, IRQ/FIQ masked
 *     - r0 = 0
 *     - r1 = 0xFFFFFFFF (Device Tree boot)
 *     - r2 = physical address of DTB (0x81000000)
 *     - PC = physical address of zImage (0x80008000)
 * ============================================================================ */
.section .text.handoff, "ax", %progbits
.balign 4
.global azera_jump_linux
.type azera_jump_linux, %function

azera_jump_linux:
    mov     r4, r0                      /* r4 = zimage_pa */
    mov     r5, r1                      /* r5 = dtb_pa */

    msr     cpsr_c, #0xD3               /* SVC mode, IRQ+FIQ masked */

    mrc     p15, 0, r0, c1, c0, 0
    bic     r0, r0, #0x0005             /* Clear M, C */
    bic     r0, r0, #0x1800             /* Clear Z, I */
    mcr     p15, 0, r0, c1, c0, 0

    mov     r0, #0
    mcr     p15, 0, r0, c7, c5, 0       /* ICIALLU */
    mcr     p15, 0, r0, c7, c5, 6       /* BPIALL */
    mcr     p15, 0, r0, c8, c7, 0       /* TLBIALL */
    dsb     sy
    isb     sy

    mov     r0, #0
    mvn     r1, #0                      /* r1 = 0xFFFFFFFF (DT boot) */
    mov     r2, r5                      /* r2 = DTB PA */
    bx      r4                          /* Jump to zImage */

/* ============================================================================
 * void azera_jump_wince(uint32_t entry_pa)
 *   Clean physical-mode handoff to WinCE 6.0 kernel (StartUp @ 0x8000AADC).
 * ============================================================================ */
.balign 4
.global azera_jump_wince
.type azera_jump_wince, %function

azera_jump_wince:
    mov     r4, r0

    msr     cpsr_c, #0xD3

    mrc     p15, 0, r0, c1, c0, 0
    bic     r0, r0, #0x0005
    bic     r0, r0, #0x1800
    mcr     p15, 0, r0, c1, c0, 0

    mov     r0, #0
    mcr     p15, 0, r0, c7, c5, 0       /* ICIALLU */
    mcr     p15, 0, r0, c7, c5, 6       /* BPIALL */
    mcr     p15, 0, r0, c8, c7, 0       /* TLBIALL */
    dsb     sy
    isb     sy

    mov     r0, #0
    bx      r4

/* ============================================================================
 * void azera_jump_raw(uint32_t entry_pa)
 *   Clean physical-mode jump to chainloaded full mainline U-Boot.
 * ============================================================================ */
.balign 4
.global azera_jump_raw
.type azera_jump_raw, %function

azera_jump_raw:
    b       azera_jump_wince

/* ============================================================================
 * 100% Position-Independent, Stackless Golden Stock EBOOT Bounce Stub
 * Copied to AZERA_RELOC_SCRATCH_PA (0x87F00000) and invoked with:
 *   r0 = dst (0x87E00000)
 *   r1 = src (0x82000000, staged Golden Stock EBOOT)
 *   r2 = len (0x40000 = 256 KiB, multiple of 4)
 * Copies Golden Stock EBOOT over 0x87E00000..0x87E3FFFF, invalidates caches,
 * and branches directly to 0x87E00000!
 * ============================================================================ */
.balign 4
.global azera_golden_bounce_stub
.global azera_golden_bounce_stub_end
.type azera_golden_bounce_stub, %function

azera_golden_bounce_stub:
    msr     cpsr_c, #0xD3               /* Mask IRQ/FIQ */
    mov     r3, r0                      /* Save entry PA (0x87E00000) */
.Lbounce_copy:
    cmp     r2, #0
    beq     .Lbounce_done
    ldr     r4, [r1], #4
    str     r4, [r0], #4
    subs    r2, r2, #4
    bne     .Lbounce_copy
.Lbounce_done:
    mrc     p15, 0, r0, c1, c0, 0
    bic     r0, r0, #0x0005
    bic     r0, r0, #0x1800
    mcr     p15, 0, r0, c1, c0, 0

    mov     r0, #0
    mcr     p15, 0, r0, c7, c5, 0       /* ICIALLU */
    mcr     p15, 0, r0, c7, c5, 6       /* BPIALL */
    mcr     p15, 0, r0, c8, c7, 0       /* TLBIALL */
    dsb     sy
    isb     sy

    bx      r3                          /* Enter untouched stock EBOOT @ 0x87E00000 */
.balign 4
azera_golden_bounce_stub_end:
