/* Both supplied ROMs start at 0x80000000 and select warm boot for
   EXPEVT=0x20. Load all literals before blocking exceptions. */
.text
.balign 32
.global _edl_soft_reboot
_edl_soft_reboot:
    mov.l .Lboot, r2
    mov.l .Levent, r3
    mov.l .Lmask, r1
    stc sr, r0
    or r1, r0
    ldc r0, sr
    mov #0x20, r0
    mov.l r0, @r3
    synco
    jmp @r2
    nop
.balign 4
.Lboot: .long 0x80000000
.Levent: .long 0xff000024
.Lmask: .long 0x100000f0
