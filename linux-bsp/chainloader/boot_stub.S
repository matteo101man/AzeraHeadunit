/* SPDX-License-Identifier: GPL-2.0-only
 *
 * boot_stub.S — Position-Independent ARMv7-A (Cortex-A8 / OMAP3530)
 * Physical-Mode Linux Kernel Boot Trampoline for AzeraChainload.exe / AzeraChainloadDrv.dll.
 *
 * Entry:
 *   r0 = pointer to azera_boot_params_t (readable before MMU disable):
 *     +0x00: uint32_t zimage_src_pa
 *     +0x04: uint32_t zimage_dst_pa   (0x80008000)
 *     +0x08: uint32_t zimage_size
 *     +0x0C: uint32_t dtb_src_pa
 *     +0x10: uint32_t dtb_dst_pa      (0x86000000)
 *     +0x14: uint32_t dtb_size
 *     +0x18: uint32_t stub_pa         (physical base of azera_boot_stub_start)
 *     +0x1C: uint32_t mach_type       (0xFFFFFFFF for DT boot)
 *
 * Hardware Safety Guarantees on TI OMAP3530 (WinCE 6.0 -> Mainline Linux 6.6):
 *   - ZERO relocations inside bootstub (all offsets are assembler-resolved constants).
 *   - Masks IRQ/FIQ immediately (CPSR I+F).
 *   - Full ARMv7 L1+L2 D-cache clean+invalidate by Set/Way AFTER IRQ/FIQ mask so no
 *     dirty WinCE cache line can ever corrupt zImage/DTB when Linux enables caches.
 *   - Installs 1:1 L1 identity section for stub_pa in active WinCE TTBR + Manager DACR.
 *   - Disables MMU (SCTLR.M), D-cache (C), Branch Pred (Z), I-cache (I) at VA == PA.
 *   - Checks OMAP3530 PRCM CM_IDLEST / CM_ICLKEN BEFORE touching any clock-gated L4
 *     peripheral (McBSP1, McBSP2, DISPC, MUSB, WDT2) so an idle/gated peripheral can
 *     NEVER trigger an L4 interconnect external data abort!
 *   - Locks DISPC LOADMODE=2 (frame data only, stops reloading overwritten gamma table),
 *     switches DISPC GFX to linear 800x480 RGB565 (stride 1600) at 0x84000000 for Linux
 *     simple-framebuffer, waits for GOLCD commit BEFORE overwriting 0x80008000, and paints
 *     Blue / Cyan / Green visual milestone bars along the top edge (y=0..23).
 *   - Stops all 32 SDMA channels and masks all 96 INTC IRQs unconditionally.
 *   - Copies zImage -> 0x80008000 and DTB -> 0x86000000 (clear of 23 MiB Image & VRAM).
 *   - Jumps to Linux zImage with exact ARM boot ABI:
 *       r0 = 0, r1 = 0xFFFFFFFF (DT), r2 = 0x86000000 (DTB PA).
 */

.syntax unified
.arm
.section .text.bootstub, "ax", %progbits
.balign 4

.global azera_boot_stub_start
.global azera_boot_stub_end
.type azera_boot_stub_start, %function

azera_boot_stub_start:
.Lstub_start:
    /* 1. Mask all IRQ/FIQ interrupts and enter ARM SVC mode (0x13) per ARM Linux boot ABI
     *    (WinCE 6.0 kernel threads run in SYS mode 0x1F; Linux requires SVC mode 0x13!) */
    mrs     r3, cpsr
    bic     r3, r3, #0x1F
    orr     r3, r3, #0xD3               /* SVC (0x13) | I (0x80) | F (0x40) */
    msr     cpsr_c, r3

    /* 2. Detect real WinCE OMAP3530 MMU vs flat Unicorn unit test via TTBR */
    mrc     p15, 0, r2, c2, c0, 2       /* Read TTBCR */
    tst     r2, #7
    mrceq   p15, 0, r1, c2, c0, 0       /* N == 0 -> TTBR0 */
    mrcne   p15, 0, r1, c2, c0, 1       /* N != 0 -> TTBR1 */
    bic     r1, r1, #0x3F00
    bic     r1, r1, #0x00FF             /* 16 KiB aligned L1 table PA */
    cmp     r1, #0x80000000
    blo     .Lskip_dcache_sw

    /* 2a. On real Cortex-A8 hardware: full ARMv7 L1+L2 D-cache clean & invalidate
     *     by Set/Way (arch/arm/mm/cache-v7.S v7_flush_dcache_all) using NO stack!
     *     Preserves r0 (params ptr) in r11 and r1 (TTBR PA) in r12. */
    mov     r11, r0
    mov     r12, r1
    mrc     p15, 1, r0, c0, c0, 1       /* Read CLIDR */
    ands    r3, r0, #0x07000000         /* Extract LoC */
    mov     r3, r3, lsr #23             /* Cache level value * 2 */
    beq     .Ldc_finished
    mov     r10, #0                     /* Current cache level * 2 */
.Ldc_loop1:
    add     r2, r10, r10, lsr #1        /* Work out 3x current cache level */
    mov     r1, r0, lsr r2              /* Bottom 3 bits = cache type for level */
    and     r1, r1, #7
    cmp     r1, #2
    blt     .Ldc_skip                   /* No data/unified cache at this level */
    mcr     p15, 2, r10, c0, c0, 0      /* Write CSSELR */
    mov     r1, #0
    mcr     p15, 0, r1, c7, c5, 4       /* ISB */
    mrc     p15, 1, r1, c0, c0, 0       /* Read CCSIDR */
    and     r2, r1, #7                  /* Line length field (log2(words)-2) */
    add     r2, r2, #4                  /* Add 4 for byte offset shift */
    ldr     r4, .Lmask_3ff
    ands    r4, r4, r1, lsr #3          /* r4 = max way number */
    clz     r5, r4                      /* r5 = bit position of way increment */
    ldr     r7, .Lmask_7fff
    ands    r7, r7, r1, lsr #13         /* r7 = max set number */
.Ldc_loop2:
    mov     r9, r4                      /* Working copy of max way */
.Ldc_loop3:
    orr     r6, r10, r9, lsl r5         /* Factor in way & cache level */
    orr     r6, r6, r7, lsl r2          /* Factor in set number */
    mcr     p15, 0, r6, c7, c14, 2      /* DCCISW */
    subs    r9, r9, #1
    bge     .Ldc_loop3
    subs    r7, r7, #1
    bge     .Ldc_loop2
.Ldc_skip:
    add     r10, r10, #2
    cmp     r3, r10
    bgt     .Ldc_loop1
.Ldc_finished:
    mov     r10, #0
    mcr     p15, 2, r10, c0, c0, 0      /* Reset CSSELR to 0 */
    mcr     p15, 0, r10, c7, c10, 4     /* DSB */
    mcr     p15, 0, r10, c7, c5, 4      /* ISB */
    mov     r0, r11                     /* Restore params ptr */
    mov     r1, r12                     /* Restore TTBR PA */

.Lskip_dcache_sw:
    /* 3. Load all 8 boot parameters into callee-saved regs before MMU off */
    ldmia   r0, {r4, r5, r6, r7, r8, r9, r10, r11}

    /* 4. Compute exact physical address of .Lmmu_off_cont in r12 (zero relocations!) */
    ldr     r2, .Loff_mmu_off_cont
    add     r12, r10, r2

    /* 5. Clean & invalidate D-cache lines covering this stub using current PC base */
    adr     r0, .Lstub_start
    ldr     r2, .Loff_stub_size
    add     r2, r0, r2
    bic     r0, r0, #63
.Lclean_stub_dcache:
    mcr     p15, 0, r0, c7, c14, 1      /* DCCIMVAC */
    add     r0, r0, #64
    cmp     r0, r2
    blo     .Lclean_stub_dcache
    mov     r0, #0
    mcr     p15, 0, r0, c7, c10, 4      /* CP15DSB */

    /* 6. Check hardware vs flat Unicorn mode using TTBR PA in r1 */
    mov     lr, #0                      /* lr = 0 -> Unicorn flat mode */
    cmp     r1, #0x80000000
    blo     .Lskip_idmap                /* Flat / Unicorn test mode */
    mov     lr, #1                      /* lr = 1 -> Real OMAP3530 WinCE hardware */

    /* 6a. Install 1:1 L1 Section identity mapping for stub_pa in active WinCE L1 table
     *     (Azera OEMAddressTable: SDRAM PA 0x80000000 -> uncached KVA 0xA4000000, +0x24000000). */
    add     r0, r1, #0x24000000
    lsr     r1, r10, #20                /* L1 section index = stub_pa >> 20 */
    lsl     r2, r1, #20                 /* Section PA base = stub_pa & 0xFFF00000 */
    orr     r2, r2, #0x0C00             /* AP = 11 (full RW) */
    orr     r2, r2, #0x0002             /* Section descriptor (uncached, XN=0) */
    str     r2, [r0, r1, lsl #2]        /* Install 1:1 VA==PA section entry */

    /* Set all domains to Manager so 1:1 section jump never faults */
    mvn     r0, #0
    mcr     p15, 0, r0, c3, c0, 0       /* Write DACR */

    mov     r0, #0
    mcr     p15, 0, r0, c7, c10, 4      /* DSB */
    mcr     p15, 0, r0, c7, c5, 0       /* ICIALLU */
    mcr     p15, 0, r0, c7, c5, 6       /* BPIALL */
    mcr     p15, 0, r0, c8, c7, 0       /* TLBIALL */
    mcr     p15, 0, r0, c7, c10, 4      /* DSB */
    mcr     p15, 0, r0, c7, c5, 4       /* ISB */

    /* Jump to exact 1:1 identity-mapped VA == PA of .Lid_mapped_disable_mmu */
    ldr     r1, .Loff_idmap_disable
    add     r1, r10, r1
    bx      r1

.Lskip_idmap:
    mov     r0, #0
    mcr     p15, 0, r0, c7, c5, 0       /* ICIALLU */
    mcr     p15, 0, r0, c7, c5, 6       /* BPIALL */
    mcr     p15, 0, r0, c8, c7, 0       /* TLBIALL */
    mcr     p15, 0, r0, c7, c10, 4      /* DSB */
    mcr     p15, 0, r0, c7, c5, 4       /* ISB */

.Lid_mapped_disable_mmu:
    /* 7. Disable MMU (M=bit0), Align (A=bit1), D-cache (C=bit2), Branch Pred (Z=bit11),
     *    I-cache (I=bit12), Hivecs (V=bit13), Thumb Exceptions (TE=bit30) */
    mrc     p15, 0, r0, c1, c0, 0       /* Read SCTLR */
    bic     r0, r0, #0x0007             /* Clear M (0), A (1), C (2) */
    bic     r0, r0, #0x3800             /* Clear Z (11), I (12), V (13) */
    bic     r0, r0, #0x40000000         /* Clear TE (30) */
    mcr     p15, 0, r0, c1, c0, 0       /* Write SCTLR */
    mov     r0, #0
    mcr     p15, 0, r0, c7, c10, 4      /* DSB */
    mcr     p15, 0, r0, c7, c5, 4       /* ISB */

    /* Jump to physical address of continuation */
    mov     pc, r12

.Lmmu_off_cont:
    /*
     * Now running strictly in physical address space with MMU & caches OFF.
     * 7b. On real OMAP3530 hardware (lr != 0), lock DISPC to linear 800x480 RGB565
     *     at 0x84000000 (stopping palette/gamma table reload!) and quiesce ALL active
     *     WinCE DMA, audio, USB, interrupt controller, and watchdog before copying zImage!
     */
    cmp     lr, #0
    beq     .Lskip_omap3_quiesce

    /* (a) Mask all 96 OMAP3530 INTC interrupts (INTC is always clocked) */
    ldr     r0, .Lpa_intc
    mvn     r1, #0
    str     r1, [r0, #0x8C]             /* INTCPS_MIR_SET0 */
    str     r1, [r0, #0xAC]             /* INTCPS_MIR_SET1 */
    str     r1, [r0, #0xCC]             /* INTCPS_MIR_SET2 */

    /* (b) Halt all 32 OMAP3530 SDMA channels (stops ALL audio/USB/MMC DMA) */
    ldr     r0, .Lpa_sdma
    mov     r1, #0
    str     r1, [r0, #0x18]             /* DMA4_IRQENABLE_L0 = 0 */
    str     r1, [r0, #0x1C]             /* DMA4_IRQENABLE_L1 = 0 */
    str     r1, [r0, #0x20]             /* DMA4_IRQENABLE_L2 = 0 */
    str     r1, [r0, #0x24]             /* DMA4_IRQENABLE_L3 = 0 */
    add     r2, r0, #0x84               /* DMA4_CCR_0 */
    mov     r3, #32
.Lsdma_stop_loop:
    str     r1, [r2]                    /* Clear CCR.ENABLE */
    add     r2, r2, #0x60               /* Next channel stride = 0x60 */
    subs    r3, r3, #1
    bne     .Lsdma_stop_loop

    /* (c) Lock DISPC to clean linear 800x480 RGB565 @ 0x84000000 + LOADMODE=2 (NO gamma reload!)
     *     ONLY if CM_IDLEST_DSS[0] (ST_DSS) == 0 (clock active). */
    ldr     r0, .Lpa_cm_dss
    ldr     r2, [r0, #0x20]             /* CM_IDLEST_DSS @ 0x48004E20 */
    tst     r2, #0x01                   /* Bit 0: 0=active, 1=idle */
    bne     .Lskip_dispc

    /* Clear 800x480x16 VRAM (0x84000000, 768000 B) to clean dark navy (0x08A4) */
    ldr     r0, .Lpa_vram
    ldr     r2, .Lvram_bg_pair          /* 0x08A408A4 */
    ldr     r3, .Lvram_words            /* 800 * 480 / 2 = 192000 words */
.Lvram_clr_loop:
    str     r2, [r0], #4
    subs    r3, r3, #1
    bne     .Lvram_clr_loop

    /* Configure DISPC: mask IRQs, LOADMODE=2 (frame data only), linear stride 1600 @ 0x84000000 */
    ldr     r0, .Lpa_dispc
    str     r1, [r0, #0x1C]             /* DISPC_IRQENABLE = 0 */
    ldr     r2, [r0, #0x44]             /* DISPC_CONFIG */
    bic     r2, r2, #0x06               /* Clear LOADMODE [2:1] */
    orr     r2, r2, #0x04               /* LOADMODE = 2 (frame data only, no gamma reload!) */
    str     r2, [r0, #0x44]
    ldr     r2, .Lpa_vram
    str     r2, [r0, #0x80]             /* DISPC_GFX_BA0 = 0x84000000 */
    str     r2, [r0, #0x84]             /* DISPC_GFX_BA1 = 0x84000000 */
    mov     r2, #1
    str     r2, [r0, #0xAC]             /* DISPC_GFX_ROW_INC = 1 (natural 1600 B stride) */
    str     r2, [r0, #0xB0]             /* DISPC_GFX_PIXEL_INC = 1 */
    ldr     r2, [r0, #0x40]             /* DISPC_CONTROL */
    orr     r2, r2, #0x20               /* Set GOLCD (bit 5) to latch on next VSYNC */
    str     r2, [r0, #0x40]

    /* Wait (bounded) for GOLCD to clear so gamma reload is stopped BEFORE zImage copy! */
    mov     r3, #0x40000
.Lwait_golcd:
    ldr     r2, [r0, #0x40]
    tst     r2, #0x20
    beq     .Lgolcd_done
    subs    r3, r3, #1
    bne     .Lwait_golcd
.Lgolcd_done:

    /* Paint Milestone Bar 1 (x=0..199, y=0..23): BLUE = MMU off + DISPC locked */
    mov     r0, #0
    ldr     r2, .Lbar_blue_pair
    bl      .Lpaint_bar
.Lskip_dispc:

    /* (d) Silence McBSP1 ONLY if CM_IDLEST1_CORE[9] (ST_MCBSP1) == 0 */
    mov     r1, #0
    ldr     r0, .Lpa_cm_core
    ldr     r2, [r0, #0x20]
    tst     r2, #0x200
    bne     .Lskip_mcbsp1
    ldr     r0, .Lpa_mcbsp1
    str     r1, [r0, #0x10]             /* SPCR2 = 0 */
    str     r1, [r0, #0x14]             /* SPCR1 = 0 */
.Lskip_mcbsp1:

    /* (e) Silence McBSP2 ONLY if CM_IDLEST_PER[0] (ST_MCBSP2) == 0 */
    ldr     r0, .Lpa_cm_per
    ldr     r2, [r0, #0x20]
    tst     r2, #0x01
    bne     .Lskip_mcbsp2
    ldr     r0, .Lpa_mcbsp2
    str     r1, [r0, #0x10]
    str     r1, [r0, #0x14]
.Lskip_mcbsp2:

    /* (f) Quiesce MUSBHSFC USB IRQs ONLY if CM_ICLKEN1_CORE[4]==1 and CM_IDLEST1_CORE[4]==0 */
    ldr     r0, .Lpa_cm_core
    ldr     r2, [r0, #0x10]
    tst     r2, #0x10
    beq     .Lskip_musb
    ldr     r2, [r0, #0x20]
    tst     r2, #0x10
    bne     .Lskip_musb
    ldr     r0, .Lpa_musb
    strh    r1, [r0, #0x06]             /* INTRTXE = 0 */
    strh    r1, [r0, #0x08]             /* INTRRXE = 0 */
    strb    r1, [r0, #0x0B]             /* INTRUSBE = 0 */
.Lskip_musb:

    /* (g) Disable OMAP3530 WDT2 ONLY if CM_IDLEST_WKUP[5] (ST_WDT2) == 0 */
    ldr     r0, .Lpa_cm_wkup
    ldr     r2, [r0, #0x20]
    tst     r2, #0x20
    bne     .Lwdt_done
    ldr     r0, .Lpa_wdt2
    ldr     r2, .Lwdt_aaaa
    str     r2, [r0, #0x48]
    mov     r3, #4096
.Lwdt_wait1:
    ldr     r2, [r0, #0x34]
    tst     r2, #0x10
    beq     .Lwdt_step2
    subs    r3, r3, #1
    bne     .Lwdt_wait1
.Lwdt_step2:
    ldr     r2, .Lwdt_5555
    str     r2, [r0, #0x48]
    mov     r3, #4096
.Lwdt_wait2:
    ldr     r2, [r0, #0x34]
    tst     r2, #0x10
    beq     .Lwdt_done
    subs    r3, r3, #1
    bne     .Lwdt_wait2
.Lwdt_done:
    mcr     p15, 0, r1, c7, c10, 4      /* DSB */

    /* Paint Milestone Bar 2 (x=200..399, y=0..23): CYAN = OMAP3530 quiesced */
    ldr     r0, .Lpa_cm_dss
    ldr     r2, [r0, #0x20]
    tst     r2, #0x01
    bne     .Lskip_bar2
    mov     r0, #400                    /* x=200 -> byte offset 400 */
    ldr     r2, .Lbar_cyan_pair
    bl      .Lpaint_bar
.Lskip_bar2:

.Lskip_omap3_quiesce:
    /*
     * 8. Copy zImage: r4 (src) -> r5 (dst = 0x80008000), r6 (size)
     */
    mov     r0, r5
    mov     r1, r4
    mov     r2, r6
    bl      .Lpic_memmove

    /*
     * 9. Copy DTB: r7 (src) -> r8 (dst = 0x86000000), r9 (size)
     */
    mov     r0, r8
    mov     r1, r7
    mov     r2, r9
    bl      .Lpic_memmove

    /* Paint Milestone Bar 3 (x=400..599, y=0..23): GREEN = zImage+DTB copied, jumping to Linux!
     * (Only when real OMAP3530 hardware: check CM_IDLEST_DSS via lr? Note: bl clobbered lr!
     *  Detect real hardware cleanly by checking r5 == 0x80008000 and r8 == 0x86000000 AND
     *  using a safe check? Even cleaner: check TTBCR/TTBR again -> 4 instructions!) */
    mrc     p15, 0, r2, c2, c0, 2
    tst     r2, #7
    mrceq   p15, 0, r1, c2, c0, 0
    mrcne   p15, 0, r1, c2, c0, 1
    cmp     r1, #0x80000000
    blo     .Lskip_bar3
    ldr     r0, .Lpa_cm_dss
    ldr     r2, [r0, #0x20]
    tst     r2, #0x01
    bne     .Lskip_bar3
    mov     r0, #800                    /* x=400 -> byte offset 800 */
    ldr     r2, .Lbar_green_pair
    bl      .Lpaint_bar
.Lskip_bar3:

    /*
     * 10. Reset TTBCR & CONTEXTIDR to 0, then final I-cache / branch-predictor / TLB
     *     invalidation + barriers before handing off to ARM Linux zImage decompressor.
     */
    mov     r0, #0
    mcr     p15, 0, r0, c2, c0, 2       /* TTBCR = 0 (use TTBR0 for full 4 GB) */
    mcr     p15, 0, r0, c13, c0, 1      /* CONTEXTIDR = 0 */
    mcr     p15, 0, r0, c7, c5, 0       /* ICIALLU */
    mcr     p15, 0, r0, c7, c5, 6       /* BPIALL */
    mcr     p15, 0, r0, c8, c7, 0       /* TLBIALL */
    mcr     p15, 0, r0, c7, c10, 4      /* CP15DSB */
    mcr     p15, 0, r0, c7, c5, 4       /* CP15ISB */

    /*
     * 11. ARM Linux Kernel Boot ABI (Documentation/arm/booting.rst):
     *       r0 = 0
     *       r1 = 0xFFFFFFFF (Device Tree boot)
     *       r2 = physical address of DTB (0x86000000)
     *       PC = physical address of zImage (0x80008000)
     */
    mov     r0, #0
    mov     r1, r11
    mov     r2, r8
    bx      r5

/*
 * .Lpaint_bar(r0 = x_byte_off, r2 = rgb565_pair)
 * Paints a 200x24 pixel bar at (x_byte_off/2, 0) on linear 800x480 RGB565 VRAM (0x84000000).
 * Clobbers: r0, r1, r3, ip. Preserves: r2, r4..r11.
 */
.Lpaint_bar:
    ldr     r1, .Lpa_vram
    add     r1, r1, r0                  /* Row 0 start ptr */
    mov     r3, #24                     /* 24 rows */
.Lpb_row:
    mov     ip, #100                    /* 100 words = 200 pixels */
.Lpb_col:
    str     r2, [r1], #4
    subs    ip, ip, #1
    bne     .Lpb_col
    add     r1, r1, #1200               /* 1600 - 400 = next row */
    subs    r3, r3, #1
    bne     .Lpb_row
    bx      lr

/*
 * .Lpic_memmove(r0 = dst, r1 = src, r2 = len)
 * Overlap-safe, stack-free, position-independent memory copy.
 * Clobbers: r0, r1, r2, r3, ip. Preserves: r4..r11.
 */
.Lpic_memmove:
    cmp     r2, #0
    bxeq    lr
    cmp     r0, r1
    bxeq    lr
    blo     .Lcopy_fwd

    add     r3, r1, r2
    cmp     r0, r3
    bhs     .Lcopy_fwd

    add     r0, r0, r2
    add     r1, r1, r2
    orr     r3, r0, r1
    orr     r3, r3, r2
    tst     r3, #3
    bne     .Lcopy_bwd_byte
.Lcopy_bwd_word:
    ldr     r3, [r1, #-4]!
    str     r3, [r0, #-4]!
    subs    r2, r2, #4
    bne     .Lcopy_bwd_word
    bx      lr
.Lcopy_bwd_byte:
    ldrb    r3, [r1, #-1]!
    strb    r3, [r0, #-1]!
    subs    r2, r2, #1
    bne     .Lcopy_bwd_byte
    bx      lr

.Lcopy_fwd:
    orr     r3, r0, r1
    tst     r3, #3
    bne     .Lcopy_fwd_byte
.Lcopy_fwd_word:
    cmp     r2, #4
    blo     .Lcopy_fwd_byte
    ldr     r3, [r1], #4
    str     r3, [r0], #4
    subs    r2, r2, #4
    bne     .Lcopy_fwd_word
    bx      lr
.Lcopy_fwd_byte:
    cmp     r2, #0
    bxeq    lr
.Lcopy_fwd_byte_loop:
    ldrb    r3, [r1], #1
    strb    r3, [r0], #1
    subs    r2, r2, #1
    bne     .Lcopy_fwd_byte_loop
    bx      lr

.balign 4
.Loff_idmap_disable: .word (.Lid_mapped_disable_mmu - .Lstub_start)
.Loff_mmu_off_cont:  .word (.Lmmu_off_cont - .Lstub_start)
.Loff_stub_size:     .word (.Lstub_end - .Lstub_start)
.Lmask_3ff:          .word 0x000003FF
.Lmask_7fff:         .word 0x00007FFF
.Lpa_cm_core:        .word 0x48004A00
.Lpa_cm_wkup:        .word 0x48004C00
.Lpa_cm_dss:         .word 0x48004E00
.Lpa_cm_per:         .word 0x48005000
.Lpa_intc:           .word 0x48200000
.Lpa_sdma:           .word 0x48056000
.Lpa_mcbsp1:         .word 0x48074000
.Lpa_mcbsp2:         .word 0x49022000
.Lpa_dispc:          .word 0x48050400
.Lpa_musb:           .word 0x480AB000
.Lpa_wdt2:           .word 0x48314000
.Lpa_vram:           .word 0x84000000
.Lvram_words:        .word 192000
.Lvram_bg_pair:      .word 0x08A408A4
.Lbar_blue_pair:     .word 0x001F001F
.Lbar_cyan_pair:     .word 0x07FF07FF
.Lbar_green_pair:    .word 0x07E007E0
.Lwdt_aaaa:          .word 0x0000AAAA
.Lwdt_5555:          .word 0x00005555

.balign 4
.Lstub_end:
azera_boot_stub_end:
