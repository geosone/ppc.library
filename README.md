# ppc.library

An open implementation of the PowerUp `ppc.library` interface for AmigaOS 3.x, written for the
SpeedUP PPC 1200 accelerator project. It sits on top of a WarpOS-compatible `powerpc.library`
(for this project: https://github.com/geosone/powerpc.library), so PowerUp and WarpOS programs can
run side by side from one PowerPC kernel.

**State: nothing implemented yet.** This repository currently holds the plan and the function table
(`doc/functions.md`).

## Scope

- 68k side: the `ppc.library` function table (V46 layout), ELF object loading, tasks, memory, ports
  and messages, mapped onto `powerpc.library` calls.
- PowerPC side: the PowerUp kernel calls that PowerUp programs make, provided on top of WarpOS.
- Not in scope: any hardware access. The card is driven by `powerpc.library` only.

## Sources of the interface

The interface is taken from the published PowerUp developer documentation (function names, offsets,
arguments, described behaviour). No code of the original Phase5 library and no code of other
`ppc.library` emulations is used.

## Licence

GPL-2.0-only, see `COPYING`. Copyright (C) 2026 SpeedUP PPC 1200 project.
