/* SPDX-License-Identifier: GPL-2.0-only
 *
 * stage2.ld — Linker Script for Azera Zero-Brick Failsafe Stage-2 Bootloader
 * Linked at exact physical SDRAM address 0x87E00000 (stock XLDR load address).
 * Enforces hard size limit <= 0x3FE00 bytes (261,632 bytes).
 */

ENTRY(_start)

MEMORY
{
    EBOOT_RAM (rwx) : ORIGIN = 0x87E00000, LENGTH = 0x0003FE00
    BSS_RAM   (rw)  : ORIGIN = 0x87E40000, LENGTH = 0x00040000
}

SECTIONS
{
    . = 0x87E00000;
    __image_start = .;

    .text : {
        KEEP(*(.text.entry))
        *(.text.handoff)
        *(.text*)
    } > EBOOT_RAM

    .rodata : ALIGN(4) {
        *(.rodata*)
    } > EBOOT_RAM

    .data : ALIGN(4) {
        *(.data*)
    } > EBOOT_RAM

    . = ALIGN(4);
    __image_end = .;
    __image_size = __image_end - __image_start;

    ASSERT(__image_size <= 0x3FE00, "Stage-2 binary exceeds Azera EBOOT 0x3FE00 byte cap!")

    .bss (NOLOAD) : ALIGN(16) {
        __bss_start = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(16);
        __bss_end = .;
    } > BSS_RAM

    /DISCARD/ : {
        *(.ARM.exidx*)
        *(.ARM.extab*)
        *(.comment*)
        *(.note*)
    }
}
