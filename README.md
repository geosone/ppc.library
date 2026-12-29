# ppc.library

An open implementation of the PowerUp `ppc.library` interface for AmigaOS 3.x, written for the
SpeedUP PPC 1200 accelerator project. It stands beside the WarpOS-compatible `powerpc.library`
(for this project: https://github.com/geosone/powerpc.library): both libraries are front ends of one
shared PowerPC kernel, neither calls the other, so PowerUp and WarpOS programs can run side by side.

## State (2026-12-29): objects load and run; tasks, ports, messages, signals, semaphores, port lists work

Tried in an emulator only (FS-UAE with a model of the card); nothing has run on hardware.

- The library opens as version 46.44 and has the full V46 function table (`doc/functions.md`).
- `PPCGetAttrs` answers for CPU, CPUCOUNT, CPUCLOCK, CPUREV and CPUPLL (tool `PPCInfos` of the developer kit).
- `PPCLoadObject`, `PPCLoadObjectTagList` (name, or address and length), `PPCRunObject`, `PPCUnLoadObject` and
  the four memory functions work. The loader (`src/elfload.c`) takes relocatable PowerPC ELF objects:
  all sections in one block, common symbols, gates for far calls, eight relocation kinds with and without
  explicit addends, entry at the start of `.text` (four bytes later if a non-instruction word is in front).
- Tasks: `PPCCreateTask` gives each PowerPC task a 68k process of its own, in which all its 68k calls run;
  `PPCRunObject` is a task that is waited for. Ports, messages and signals work from both processors
  (`doc/functions.md`, section Tasks). Shown with an own task test (arguments, names, port, messages both
  ways, signal, named port) and with the developer kit's unchanged examples `Tasks/Startup` +
  `StartupPPC.elf` and `TaskSignalTest.elf` together with its tools `PPCShowTasks` and `PPCSignalTask`.
- The PowerPC side (`src/glue_ppc.c`) offers 169 of the 180 names in the developer kit's list of importable
  names (`doc/functions.md` names the eleven that are missing).
- Semaphores (the kernel's, on the PowerPC only), port lists, the 64-bit helpers a compiler calls, the
  printf family, measuring timer objects, `PPCFinishTask`. Shown with own tests: two tasks raising one
  counter 150000 times each under a semaphore (complete; without the lock steps are lost), a named
  semaphore, deletion while obtained; a port list with two ports and a signal; 64-bit division, remainder
  and conversions against values computed on the host. The developer kit's message examples Msg2 to Msg7
  and its timer example run unchanged.
- Compared with the Phase5 library 46.35 by running the same recording test objects on both (about 240
  questions): see `doc/compared-with-original.md`. Obvious errors of the original are not imitated.
- Slow so far: a call from the PowerPC to the 68k and back takes about 4 ms in our emulator set-up (the
  kit's timer example measures 0.0040 s; on the Phase5 library on an emulated Blizzard PPC it measures
  0.00013 s). A thousand messages with replies take about 28 s. Where the time goes is not found yet.
- Programs from Aminet, run unchanged (not looked into): the PowerUP build of `bzip2` (util/arc/bzip2) packs a
  250 KB file into the same archive, byte for byte, as its WarpOS build on `powerpc.library`, and the host's
  bzip2 unpacks it to the input; `sploiner` (misc/unix/sploinerppc) splits a file; `unlzx.elf` and
  `musicin.elf` start (the latter up to its question for a file name). `dhryPPC` (util/moni/DhrystonePPC)
  opens CONSOLE: and asks there for its run count, so it needs a keyboard: not run to the end.
  `ProfilePPC` (dev/misc) starts and needs `PPCGetObjectAttrs` and stopping/starting of tasks, which are
  not there.
- Shown in the emulator, with `powerpc.library` not in memory: own test objects (data relocations, commons,
  calls into the 68k side, text output) through our probe and through the developer kit's `PPCLoad`; the
  kit's examples `memory.elf` and `callm68ksync.elf`; `PPCCallOS`; loading from memory; twenty runs
  without loss of free memory; under Kickstart 3.2 and 3.1; WarpOS programs in the
  same session; a memory flush while an object runs removes `powerpc.library` only; the library stays in
  memory while an object is loaded.
- It reaches the PowerPC only through `ppccore.library` (https://github.com/geosone/ppccore.library). The
  functions it calls there are the kernel's table at the WarpOS offsets, because that is the only function
  set the kernel has so far.
- Functions that are not there yet say so on the serial port ("function -72 is not implemented").
- Compared with the Phase5 library on an emulated Blizzard PPC: code-only and data objects give the same
  results; the object with PPCprintf and a 68k call gives one check less there and no text in redirected
  output. The missing text is explained by the task model (68k calls run in the task's own process, whose
  handles are NIL:), and our library now does the same. The check that fails there is the return value of
  PPCprintf, which ours gives as the character count: still open.
- Open: stopping, starting and removing a running task, exception hooks, notifying timers, shared ELF libraries (`PPCOpenLibrary`), tags of loaded objects (`PPCGetObjectAttrs`), the other
  imported names, asynchronous 68k calls, cache modes of `struct Caos`, the start of ELF programs from
  Workbench. What `PPCRunObject` hands to the program besides the argument
  in r3 is not documented; the examples do not depend on it. The processor number for a 750 (8) is not in
  the kit's list. A program that crashes on the PowerPC leaves its 68k side waiting.

## ELF programs start like any other program (46.42 to 46.44)

While the library is in memory, a PowerPC ELF program can be typed in the Shell like a 68k command; no
loader program is needed. dos.library's `LoadSeg`, `NewLoadSeg` and `UnLoadSeg` go through the library: a
file the system cannot load and that starts with the ELF mark is loaded with `PPCLoadObject` and handed
back as a segment list of one small 68k hunk, which starts the object as a task when the Shell runs it. The
program's first function gets the argument string (the program name in quotes, a blank, the command line)
and 0, a start-up message with the creator's port and the standard handles, and its result becomes the
command's return code - the interface the developer kit's `ELFLoadSeg` describes.

Since 46.43 the task's 68k process is set up as a Shell command (CLI structure, command name, the
argument line where `ReadArgs` looks for it, the Shell's stack size if that is larger than ours), break
signals reach the task, and a program started from Workbench gets 0 and the Workbench start-up message as
its two arguments, with the current directory set to the one named in the message; the message is
answered when the task is gone.

- `PPCCreateTask` knows `PPCTASKTAG_BREAKSIGNAL`: while the creator waits for the task
  (`PPCTASKTAG_WAITFINISH`), Ctrl-C, -D, -E and -F sent to the creator are passed on to the task. The
  direct start always sets it [decided; the kit's program makes it depend on a `PPCGetObjectAttrs` call
  whose meaning its source does not show].
- Process tags (`NP_...`) the caller gives to `PPCCreateTask` go to the task's 68k process, each tag once;
  the code the process runs and its name stay the library's, the stack is the larger of the two sizes.
- The command name is handed on as a C string [decided: the kit's program passes the BCPL string, which
  would put a length byte in front of the name].

- The library has to be open once for this: `LoadPPCLib` (built with the library, `tools/LoadPPCLib.c`,
  GPL-2.0-only) in the start-up sequence after ENV: is set up; the release installer will add the line.
  `LoadPPCLib CLOSE` leaves the library removable by a memory flush, `NAME <file>` takes another file.
  Nothing else is to be set; WarpOS programs keep working beside it.
- When the library is removed the patch goes with it. If somebody else patched the same functions later,
  a block of three jumps (36 bytes) stays and leads to the old functions.
- The library is not removed while a segment list it handed out is still loaded.
- [tested: emulator, installed AmigaOS 3.9] `hello_world.elf` and `timerobj.elf` of the another ppc.library emulation
  package start from the Shell, before and after WarpOS tools in the same boot. A program of ours
  (`sim/fsuae/pup/t17_args.c` in the main project) confirms what arrives: the argument string begins with
  the quoted program name, has the command line behind it, the second argument is 0, and the value the
  program returns is the Shell's return code. After `LoadPPCLib CLOSE`, ELF starts and a memory flush the
  library is gone, an ELF file is refused like any unknown file, WarpOS tools go on, and after loading
  the library again ELF programs start again. The developer kit's own `ElfLoadSeg` program also works
  when it is installed on top of this library.
- [tested: emulator, installed AmigaOS 3.9, 46.43] Three programs of ours in the main project
  (`sim/fsuae/pup/`): `t18_rdargs.c` calls `ReadArgs` with a template of a word and a number and returns
  what it read - correct for plain and quoted arguments, and the failure code when the required argument
  is missing; its process has a CLI structure. `t19_break.c` waits for a break: `Break <n> C` sent to the
  Shell that started it arrives as Ctrl-C, `Break <n> D` sent to the task's own CLI arrives as Ctrl-D,
  and the script that started the program goes on afterwards. `t20_wb.c`, started by `sim/fsuae/wbstart.c`
  the way Workbench starts a program (process without CLI, start-up message with one argument), gets 0
  and the message, finds its file by the bare name, and the message comes back; twice in a row.
- The Shell's input handle is shared with the started program. The kit's program puts the handle's
  buffer fields back afterwards, and so does this library; in the test above they were unchanged anyway.
- Stack (46.44): the kernel gives a task a PowerPC stack as large as the 68k stack of its process,
  512 KiB at least. `PPCTASKTAG_STACKSIZE` above that is honoured by enlarging the stack on the PowerPC
  side before the program starts, and `PPCGetTaskAttrs` reports the real size. [tested: emulator] The
  WarpOS tool `showtasks` shows 540672 bytes for a program started from a Shell with the default stack,
  924288 after `Stack 400000`, and 3000064 for a task created with a stack size of 3000000. The kernel has
  no guard below the stack; a program that uses more than it has overwrites what lies below.
  If the kernel cannot enlarge the stack (no memory), the task starts on the smaller one and the
  reported size is still the one asked for [known gap]. Only the size was measured, not a program
  using the enlarged stack to its end.
- Not there yet: a start from the real Workbench screen (icon, tool types) is untested - only the
  mechanism is; `PPCGetObjectAttrs`.

## Build

    cmake -S . -B build && cmake --build build

Needs `m68k-amigaos-gcc` (cache variable `M68K_BIN`), a PowerPC ELF GCC for the PowerPC side (any
`ppc-amigaos-gcc`, cache variable `PPC_BIN`; only its object format is used), Python 3 and the include
directory of `ppccore.library` (cache variable `PPCCORE_INCLUDE`, default `../ppccore.library/include`).
Result: `build/out/ppc.library`.

Host test of the loader (compares with the cross linker's output): `python3 -m pytest test`.

## Scope

- 68k side: the `ppc.library` function table (V46 layout), ELF object loading, tasks, memory, ports
  and messages.
- PowerPC side: the PowerUp kernel calls that PowerUp programs make.
- Both sides are meant to use a front-end-neutral interface of the shared kernel; today they call the
  kernel's table at the WarpOS offsets (see State).
- Not in scope: any hardware access. The card is driven by the shared kernel only.

## Sources of the interface

The interface is taken from the published PowerUp developer documentation (function names, offsets,
arguments, described behaviour). No code of the original Phase5 library and no code of other
`ppc.library` emulations is used.

## Licence

LGPL-2.1-only, see `COPYING` (libraries of the project are LGPL so that other software can use them; drivers and programs are GPL-2.0-only). Copyright (C) 2026 SpeedUP PPC 1200 project.
The command `tools/LoadPPCLib.c` is a program and therefore GPL-2.0-only, see `COPYING.GPL-2.0`.
