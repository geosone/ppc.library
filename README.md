# ppc.library

An open implementation of the PowerUp `ppc.library` interface for AmigaOS 3.x, written for the
SpeedUP PPC 1200 accelerator project. It stands beside the WarpOS-compatible `powerpc.library`
(for this project: https://github.com/geosone/powerpc.library): both libraries are front ends of one
shared PowerPC kernel, neither calls the other, so PowerUp and WarpOS programs can run side by side.

## State (2026-12-28): library frame and one function

Tried in an emulator only (FS-UAE with a model of the card); nothing has run on hardware.

- The library opens as version 46.41 and has the full V46 function table (`doc/functions.md`).
- `PPCGetAttrs` answers for CPU, CPUCOUNT, CPUCLOCK, CPUREV and CPUPLL; the tool `PPCInfos` of the PowerUP
  developer kit runs with it. Every other function returns 0.
- It reaches the PowerPC only through `ppccore.library` (https://github.com/geosone/ppccore.library).
- Shown in the emulator: this library and `powerpc.library` open in one session, in either order; this
  library is unloaded by a memory flush while `powerpc.library` goes on, and the other way round.
- Open: no ELF loader, no tasks, no PowerPC side yet. The processor number for a 750 (8) is not in the
  developer kit's list; whether programs that check the number accept it is not known.

## Build

    cmake -S . -B build && cmake --build build

Needs `m68k-amigaos-gcc` (cache variable `M68K_BIN`) and the include directory of `ppccore.library`
(cache variable `PPCCORE_INCLUDE`, default `../ppccore.library/include`). Result: `build/out/ppc.library`.

## Scope

- 68k side: the `ppc.library` function table (V46 layout), ELF object loading, tasks, memory, ports
  and messages.
- PowerPC side: the PowerUp kernel calls that PowerUp programs make.
- Both sides use the internal interface of the shared kernel (tasks, memory, interrupts, messages
  between the processors), not the WarpOS function set.
- Not in scope: any hardware access. The card is driven by the shared kernel only.

## Sources of the interface

The interface is taken from the published PowerUp developer documentation (function names, offsets,
arguments, described behaviour). No code of the original Phase5 library and no code of other
`ppc.library` emulations is used.

## Licence

LGPL-2.1-only, see `COPYING` (libraries of the project are LGPL so that other software can use them; drivers and programs are GPL-2.0-only). Copyright (C) 2026 SpeedUP PPC 1200 project.
