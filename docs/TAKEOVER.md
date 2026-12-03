# Experimental one-way SDRAM takeover

This branch has two deliberately separate boot contracts. The existing
Edelweiss EDL loader, Toybox and MQuickJS still use live OS/gint services
and either known firmware arenas or the new experimental generic SDRAM fallback. A normal completed session
soft-reboots instead of returning to the Casio menu. The new
`takeover.d01` is a separate, destructive, opt-in bare-metal
bootloader. It does not call `edl_profile_init` or match ROM fingerprints.
The old EDL ABI cannot run after takeover: its native calls, resident
imports, stack, exception vectors and world-switch buffers are destroyed.

## Hosted compatibility mode (Edelweiss / Toybox / MQuickJS)

The ordinary application D01 no longer rejects unknown ROM fingerprints.
Known profiles retain their original arenas and battery routines. For other
ROMs the loader uses SDRAM controller geometry and tries 1 MiB windows,
top-down in the upper half of RAM. Every candidate must be zero-filled,
outside the resident D01, gint RAM and VRAM, and outside currently valid
ITLB/UTLB physical mappings in both native and gint worlds. A restored
word probe per 4 KiB page rejects sampled power-of-two aliasing and
unwritable memory. No unknown-ROM battery routine is called. No scratch
syscall buffer is reused. A failed geometry or memory check still refuses
execution; no firmware name is a required match. For independently
verified alternate SDRAM sizes, configure `-DEDL_HOSTED_RAM_BYTES=0x...`
in the application build (4–64 MiB power of two, supported CS3 bus type).

This is explicitly an experimental heuristic, not an OS allocation or a
proof that a later native callback will not use those pages. Test with
read-only commands first, preferably in an emulator or on a backed-up
device. Do not write flash or ROM as an experiment; the arena is volatile
SDRAM only. A warm reboot cannot undo a disk or flash write or repair
storage corruption. Normal and handled-error exits reboot to ROM.
The standalone full-SDRAM loader below is still separate.

## Build and test

Configure the usual EX-word fxSDK/gint toolchain, with
`-DEDL_BUILD_TAKEOVER=ON` (default when building the bundled examples).
Build target `edelweiss_takeover` and install the generated
`takeover.d01` as a D01 add-in using the device's ordinary
installation mechanism, or install the generated JP/CN `TAKOV` package
when building with `EDL_BUILD_PACKAGES=ON`. The default embedded smoke program checks that
all SDRAM beyond the program was cleared, then jumps to the ROM reset
entry; on failure it hangs. Run on a backed-up device or emulator first.
EXE confirms takeover; EXIT cancels before any destructive operation.

For a custom program set `-DEDL_TAKEOVER_IMAGE=/absolute/path/program.bin`.
This must be a big-endian SH flat binary linked at 0x8c000000, with entry
at byte zero, no ELF header, no OS imports, no pre-existing RAM
dependencies. It is embedded in the D01; the 128 KiB D01 size limit
includes the bootloader, so the initial image is necessarily small.
The resulting program may use the entire external SDRAM after handoff.
Larger initial images and native storage drivers are future work.
For C programs, `sdk/takeover.ld` and `sdk/takeover.h` provide a minimal
freestanding ABI. Link with the EX-word SH compiler using
`-ffreestanding -fno-pic -fno-pie -nostdlib -Wl,-T,sdk/takeover.ld`, then
`sh-elf-objcopy -O binary program.elf program.bin`. The entry must use
`EDL_TAKEOVER_ENTRY` and return normally or explicitly reboot. There is
no libc, constructors, or gint in this bare-metal ABI. The image's BSS
is already zeroed by the loader. Use the runtime RAM size to place any
large dynamic allocations below the live stack.

The loader derives the initial RAM size from the CS3 SDRAM controller
geometry, not the model name or firmware signature. The supplied ROMs
configure CS3BCR=0x24924400, SDCR=0xa08 (8 MiB) or 0xa09 (16 MiB).
Other SH7305-class devices with the same geometry may be tried; for
independently verified alternate geometry use
`-DEDL_TAKEOVER_RAM_BYTES=0x02000000` (power of two, 4–64 MiB).
The controller must still have the known SDRAM bus type/width.
The ILRAM stage checks power-of-two boundaries for mirroring/readback
before the destructive copy. A matching geometry is not proof of
hardware compatibility.

## One-way handoff

1. While gint still owns the MMU, verify every D01 source page is
   physically contiguous SDRAM, write back cache aliases and compare P2
   data. All file I/O must already be complete.
2. Synchronize gint drivers, mask IRQs, copy/verify the position-independent
   stackless stage into 4 KiB instruction local RAM at 0xe5200000.
3. Enter a P2 alias of a small D01 trampoline. Block exceptions, disable
   DMAC master, invalidate/disable caches and disable/flush MMU. Jump to
   ILRAM before erasing external RAM.
4. Probe SDRAM alias boundaries, forward-copy the embedded program down
   to 0xac000000, then clear every remaining external RAM word. No native
   syscall, stack, external data, or firmware callback is used.
5. Jump to 0x8c000000 (P1), with r4=RAM base, r5=RAM bytes, r6=ILRAM reboot
   routine, r15=RAM end (exclusive), PR=reboot routine. MMU and caches
   disabled, interrupts/exceptions blocked. The payload must install
   vectors and initialize any peripheral it uses before enabling IRQs.
   Return via PR or call r6 to reboot. If reclaiming ILRAM, implement
   your own terminal ROM jump instead. The full SDRAM, including old
   firmware and resident D01 buffers, now belongs to the payload.

Reboot sets EXPEVT=0x20 and jumps to 0x80000000. Both supplied ROMs
start by installing a new boot stack and reinitializing cache/MMU and
hardware; their boot routines clear SDRAM tails of 0x7fc000 and 0xffc000
respectively. This is a software jump, not an electrical reset; exact
peripheral behavior on other ROMs is unverified. No flash programming or
firmware modification is implemented.

## Validation status

`cc -std=c11 -Wall -Wextra -Werror tests/takeover_test.c -o /tmp/takeover-test
&& /tmp/takeover-test` tests the geometry and range arithmetic on host.
The SH assembly, ILRAM execution, cache/DMAC transition and reboot must
be verified on an emulator or backed-up physical device. This is not a
claim that every EX-word model works. Do not run during storage writes.
A failure after the one-way handoff may require a physical reset.

Porting the existing OS-backed applications to full takeover requires
a native filesystem/SD/NAND layer, display/keyboard/touch/USB drivers,
standalone allocator, interrupt vectors/timers and a new EDL host ABI
or adaptation layer. Merely relinking the existing EDLs is insufficient.
