/* Two stackless position-independent fragments.
   commit runs through an uncached P2 alias of the resident D01, then moves
   to ILRAM before overwriting ANY external RAM. r4=source P2,
   r5=word-padded image size, r6=exclusive RAM end P2, r7=ILRAM entry.
   No relocations, global memory, OS calls or stack are allowed here. */
.section .rodata.takeover,"a"
.balign 4
.global _edl_takeover_commit
.global _edl_takeover_commit_end
_edl_takeover_commit:
    mov.l .Lsr, r0
    ldc r0, sr
    mov.l .Ldmaor, r1
    mov #0, r0
    mov.w r0, @r1
    synco
    mov.l .Lccr, r1
    mov.l .Lcache_off, r0
    mov.l r0, @r1
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    mov.l .Lmmucr, r1
    mov #4, r0
    mov.l r0, @r1
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    jmp @r7
    nop
.balign 4
.Lsr: .long 0x500000f0
.Ldmaor: .long 0xfe008060
.Lccr: .long 0xff00001c
.Lcache_off: .long 0x00000808
.Lmmucr: .long 0xff000010
_edl_takeover_commit_end:

.balign 4
.global _edl_takeover_stage
.global _edl_takeover_stage_end
_edl_takeover_stage:
    /* Verify power-of-two boundaries before destroying the image. Save
       both words; reject mirrored/unwritable SDRAM and reboot. */
    mov.l .Lram, r0
    mov.l .Lstep, r1
.Lprobe:
    mov r0, r2
    add r1, r2
    cmp/hs r6, r2
    bt .Lcopy_setup
    mov.l @r0, r3
    mov.l @r2, r8
    not r8, r9
    mov.l r9, @r2
    synco
    mov.l @r0, r10
    cmp/eq r3, r10
    bf .Lprobe_bad
    mov.l @r2, r10
    cmp/eq r9, r10
    bf .Lprobe_bad
    mov.l r8, @r2
    synco
    shll r1
    bra .Lprobe
    nop
.Lprobe_bad:
    mov.l r8, @r2
    mov.l r3, @r0
    synco
    bra .Lreboot
    nop
.Lcopy_setup:
    mov r0, r1
    mov r5, r2
.Lcopy:
    mov.l @r4+, r3
    mov.l r3, @r1
    add #4, r1
    add #-4, r2
    tst r2, r2
    bf .Lcopy
    /* Forward copy is overlap-safe since destination <= source.
       Zero every remaining word, INCLUDING old OS/D01/stack/staging. */
    mov #0, r3
.Lclear:
    cmp/hs r6, r1
    bt .Lenter
    mov.l r3, @r1
    bra .Lclear
    add #4, r1
.Lenter:
    synco
    mov.l .Lp1, r4
    mov r6, r15
    mov.l .Lalias, r0
    xor r0, r15
    mov r15, r5
    sub r4, r5
    /* ABI: r4=SDRAM P1 base; r5=RAM bytes; r6=terminal reboot routine.
       PR is also set to reboot. r15=top of physical SDRAM, caches and
       MMU off; interrupts/exceptions blocked until payload sets vectors. */
    mova .Lreboot, r0
    mov r0, r6
    lds r0, pr
    jmp @r4
    nop
.balign 4
.Lreboot:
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
.Lram: .long 0xac000000
.Lstep: .long 0x00100000
.Lp1: .long 0x8c000000
.Lalias: .long 0x20000000
.Lboot: .long 0x80000000
.Levent: .long 0xff000024
.Lmask: .long 0x100000f0
_edl_takeover_stage_end:
