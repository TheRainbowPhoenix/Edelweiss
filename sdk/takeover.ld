/* Minimal standalone big-endian SH image; use objcopy -O binary.
   The loader places byte zero at 0x8c000000 and zeros all remaining SDRAM.
   The initial stack top is supplied at runtime. */
OUTPUT_ARCH(sh4)
OUTPUT_FORMAT(elf32-sh)
ENTRY(_edl_takeover_main)
SECTIONS
{
    . = 0x8c000000;
    .text : {
        KEEP(*(.text.takeover_entry))
        *(.text .text.*)
        *(.rodata .rodata.*)
        . = ALIGN(4);
    }
    .data : {
        *(.data .data.*)
        . = ALIGN(4);
    }
    .bss (NOLOAD) : {
        *(.bss .bss.* COMMON)
        . = ALIGN(4);
    }
    _edl_takeover_free_start = .;
    /DISCARD/ : { *(.comment .note* .eh_frame* .gnu.attributes) }
    ASSERT(_edl_takeover_main == 0x8c000000, "Takeover entry must be at byte zero")
    ASSERT(_edl_takeover_free_start <= 0x8c3ff000, "Static image exceeds minimum RAM minus stack")
}
