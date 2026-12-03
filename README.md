# Edelweiss for EX-word

Edelweiss is an embeddable EXWord addin (d01) loader for elf (`.edl`).
This codebase is adapted from [MPM](https://git.planet-casio.com/PlaneteCasio/mpm) and [hollyhock](https://github.com/ClasspadDev/hollyhock-3), and adds a sample EBrew launcher

![EBrew host preview](docs/ebrew-preview.png)

**Experimental hardware build:** The generic `syscall_ae` scratch
execution path has been **disabled**. The A8500 ROM demonstrably writes to
that shared scratch during native work. Executing from it is unsafe. This
branch uses the established A8500/D6600 P1 borrowed arenas by RAM size,
not ROM identity; contents need not be zero and no bulk wipe is performed.
These are not native allocations. Cross-build success is not proof of
device safety.


## Hardware compatibility smoke test

**XD-D6600 launch regression (2026-11-21):** A formerly bounded
input-release check read the touch driver's cached pen-down state without
forcing a new scan. On actual D6600 hardware this produced `Result -21`
before *any* ELF entrypoint was called. Input release is no longer a
precondition for launching an EDL: only queued gestures are cleared.


Use the **Edelweiss-ja/cn** packages from the successful workflow run for
this feature branch, **not** the older `edelweiss` release branch.
Install the single `EDELW` folder and launch its EBrew menu. Then try
`large-demo.edl`, then exit the launcher to soft-reboot to ROM. On the separate
example-template test branch, install its `EXMPL` folder to test
`main.edl` (standard gint drawing, timer, heap, and input).

Start with a device that can be recovered and backed up. A generic
`syscall_ae` result only proves a plausible RAM span, not its lifetime
or exclusive use. If the screen freezes, the program crashes, content is
corrupted, or the device does not reboot cleanly, stop testing and report
the model/ROM version and the behavior.

## Install and try

Download **Edelweiss-ja** or **Edelweiss-cn** from the
[EX-word workflow](https://github.com/TheRainbowPhoenix/Edelweiss/actions/workflows/exword.yml).
Each artifact contains two installation folders:

```text
EDELW/
  edelweiss.d01       resident loader, below the native 128 KiB limit
  EBrew.edl          ELF home screen, larger than 128 KiB
  large-demo.edl     independent large ELF example
  diction.htm, ...   locale-specific install metadata
  fileinfo.cji
EXMPL/
  example.d01        identical stage 0 under a different filename
  main.edl           launches directly without the EBrew menu
  diction.htm, ...
  fileinfo.cji
```

Install these folders with the [usual EX-word add-in transfer tool](https://github.com/TheRainbowPhoenix/libexword-re), that will places
program content under `_CONTENT`. When adding files to already-installed
content, keep the EDL adjacent to the D01:

```text
\\drv0\EDELW\_CONTENT\edelweiss.d01
\\drv0\EDELW\_CONTENT\EBrew.edl
\\drv0\EDELW\_CONTENT\large-demo.edl
\\crd0\CASIO\EXMPL\_CONTENT\example.d01
\\crd0\CASIO\EXMPL\_CONTENT\main.edl
```

EBrew discovers `*.edl` in each application's `_CONTENT` folder under
`\\drv0`, `\\drv0\CASIO`, `\\crd0\CASIO`, and `\\crd1\CASIO`.

## Experimental takeover branch

See [the full SDRAM takeover contract](docs/TAKEOVER.md). Normal OS-backed
EDLs use the established borrowed arenas by SDRAM size, regardless of ROM fingerprint;
the separate, opt-in standalone D01
abandons the OS and can use all verified SDRAM. Normal session completion
uses the ROM soft reboot entry rather than returning to the menu.
