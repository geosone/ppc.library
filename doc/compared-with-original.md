# Compared with the Phase5 library

State 2026-12-28. Emulator only: this library on the SUP1200 model, the Phase5 ppc.library 46.35 on an
emulated Blizzard PPC with its firmware. Nothing here was seen on hardware.

## Method

Test objects that do not judge but record what the library answers, one word per question
(`t13_probe`, `t14_probe2`, `t15_probe3` in the SpeedUP tree under `sim/fsuae/pup/`, labels beside them).
The same object file runs on both libraries and the two tables are compared. About 280 questions on the
PowerPC side (four objects); 66 on the 68k side with a 68k tool of the same kind (`sim/fsuae/pupprobe68k.c`).

Covered: formatted output, memory, pools, 64-bit arithmetic, lists, tag lists, strings, memory access,
files, ports, messages, signals, semaphores, timer ticks, task attributes, system attributes.
Also covered (object 4, all answers equal except two noted below): the `Sync` list functions, port
lists from the PowerPC, timer objects of the measuring kind, semaphores within one task (shared twice,
exclusive beside the own shared lock, shared beside the own exclusive lock), pool memory with size, the
task's user data, the cache functions coming back, loading a missing object.
Not yet covered by questions: task creation from the PowerPC, boopsi calls, exception hooks, the task
functions of the 68k side one by one (compared through the judging task object only).

## What the original does (measured)

| Subject | Phase5 46.35 | This library |
|---|---|---|
| Object importing an unknown name | stops while loading, no return | load fails, names every missing symbol on the serial port |
| Names of the kit's list | 174 of 180; not there: PPCAttemptSemaphoreSharedByName, PPCObtainSemaphoreSharedByName, PPCCmp64, PPCLsl64, PPCModu64p, PPCSignalTask | 169 of 180 (see functions.md), these six included |
| PPCprintf / PPCsprintf return | characters + 1 | the same (changed to match) |
| PPCMSGTAG_MSGTYPE | 6 fresh, 5 sent and taken, 7 replied | the same (changed to match) |
| PPCTASKTAG_STACKSIZE | 0x4000 | 0x80000 (what the kernel gives) |
| PPCGetTaskAttr NAME, ARG1 | 0 (not in its documented list) | the name, the argument |
| First free signal | 31 | 30 |
| Signals pending at task start | none | 0x100 seen |
| Pool memory alignment | 4 | 8 or better |
| Two semaphores with one name | both created, no error | second refused, error 2 |
| PPCObtainPort, unknown name | NULL, error word set to 0 | NULL, error word 4 |
| PPCClose return | no stable value (0, 5, 0x1C03DB15 seen) | dos: -1 |
| Timer ticks per second | 7,500,000 | 1,000,000 |
| 50 Hz notifying timer | works | not there |
| PPCDeleteTask after the task ended | did not come back in our test | returns 1 |
| 68k PPCFindTask, unknown name | did not come back in our test | NULL |
| 68k port list functions Add/Rem/Delete | no stable return value | 1 / 2 / 1 |
| PPCGetAttr CPUPLL, unknown tag | 0xC0000000, 0xFE | 10, 0 |

## Where the original computes differently (measured)

**Decided (2026-12-28): obvious errors of the original are not imitated; this library computes
correctly.** The ppc.library emulation another ppc.library emulation went the same way for part of them: its history notes
that subtraction, negation and multiplication were corrected and that they "are still incorrect in
original" (its arithmetic shift kept the original's behaviour).

| Function | Phase5 46.35 | This library |
|---|---|---|
| PPCSub64(a, b), PPCSub64p | b - a | a - b |
| PPCDivRem64 | unsigned (-100 / 7 gives 0x...92492484, remainder 0) | signed |
| PPCMods64(100, -7) | -2 | 2 (sign of the dividend) |
| PPCAsr64(x, n) | upper half unchanged for n = 4 and n = 32 | arithmetic shift |
| PPCLsr64(x, 40) low half | 0xFF000000 for x = 0xFFFF000080000000 | 0x00FFFF00 |
| PPCNeg64p, PPCAsr64p, PPCLsr64p, PPCLsl64p | results that fit no plain 64-bit operation (Neg64p of 5 gives hi 0xFFFFFFFB, lo 0xFFFFFFFF) | plain operation at the pointer |
| PPCDivRem64p | first value not the quotient | quotient at the first pointer |
| strcmp | 0 when equal, -1 otherwise | difference of the first differing characters |

Equal on both on the 68k side: memory, pools (also the Vec forms), memory access functions including
PPCWriteLongFlush, loading a missing file, named and unnamed ports, obtain and release, messages (type,
length, id, data, reply), port lists (wait on a message and on a further signal, received signals).

Equal on both on the PowerPC side, among others: Add, Neg, Mul, Div, Mod (positive divisor), And, Or, Xor, Asl, Lsr by 4 and
32, Cmp64p, all list functions except FindName, tag functions including TAG_MORE and TAG_IGNORE, memory
access functions, file read/write/seek, message data/length/id, signal allocation, Wait and SetSignal,
semaphore attempt and lookup by name.

## What another ppc.library emulation does at these points

Read in its source for comparison (nothing taken over; its licence is unanswered). another ppc.library emulation is a
ppc.library emulation on top of WarpOS and was used with real PowerUP programs for years, so where it
differs from the original without harm, that difference is unlikely to matter to programs.

| Subject | Phase5 46.35 | another ppc.library emulation | This library |
|---|---|---|---|
| PPCprintf return | characters + 1 | characters | characters + 1 |
| Fresh message type | NT_FREEMSG | NT_FREEMSG | NT_FREEMSG |
| Second semaphore of one name | created | refused, ALREADYEXISTS | refused, ALREADYEXISTS |
| PPCObtainPort, unknown name | error word 0 | NOTFOUND | NOTFOUND |
| PPCGetTaskAttr NAME, STACKSIZE | 0, 0x4000 | the name, the real stack size | the name, 0x80000 |
| Timer ticks per second | 7,500,000 | 1,000,000 | 1,000,000 |
| strcmp, strings differ | -1 | -1 | difference of the characters |
| PPCSub64 | b - a | a - b (its history: "still incorrect in original") | a - b |
| PPCDivRem64 | unsigned | unsigned | signed |
| PPCAsr64, small counts | upper half unchanged | upper half unchanged | arithmetic shift |
| PPCDeleteTask | - | since its 0.9 the task is not removed but left waiting; an option restores removal | removes an ended task |

So this library agrees with another ppc.library emulation wherever another ppc.library emulation left the original's behaviour for something
sensible, and differs from both in three places where both compute oddly (strcmp, DivRem64, Asr64).

## Correction 2026-12-28: PPCFindName

An earlier state of this file said the original's PPCFindName finds nothing. That was wrong. The test
objects had exec's `struct Node` in PowerPC alignment (name at offset 12); PowerUP programs have it in
68k layout (name at offset 10), and so does the original. This library had the same wrong layout and
therefore "found" the names of the wrong test. Both are corrected: with the right layout PPCFindName
answers the same on both libraries, and a program built with the Amiga headers now finds its names here.

