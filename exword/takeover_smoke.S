/* Embedded smoke payload, copied to 0x8c000000. No stack accesses:
   verify every byte beyond the loaded program is zero, then reboot.
   A failed check stops here; a physical reset is needed. */
.section .rodata.takeover_image,"a"
.balign 4
.global _edl_takeover_image
.global _edl_takeover_image_end
_edl_takeover_image:
    mova .Lend, r0
    mov r4, r2
    add r5, r2
.Lcheck:
    cmp/hs r2, r0
    bt .Lok
    mov.l @r0+, r1
    tst r1, r1
    bt .Lcheck
.Lbad:
    bra .Lbad
    nop
.Lok:
    rts
    nop
.balign 4
.Lend:
_edl_takeover_image_end:
