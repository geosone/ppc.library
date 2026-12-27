# ppc.library

An open implementation of the PowerUp `ppc.library` interface for AmigaOS 3.x, written for the
SpeedUP PPC 1200 accelerator project. It stands beside the WarpOS-compatible `powerpc.library`
(for this project: https://github.com/geosone/powerpc.library): both libraries are front ends of one
shared PowerPC kernel, neither calls the other, so PowerUp and WarpOS programs can run side by side.

**State: nothing implemented yet.** This repository currently holds the plan and the function table
(`doc/functions.md`).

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
