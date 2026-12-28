# ppc.library function table (68k side)

Names, order and register use of the public PowerUp interface (ppc.library V46), as documented in the
Phase5 PowerUp developer material. Private slots are kept as reserved entries so the offsets match.

| Offset | Function | Registers | State |
|---:|---|---|---|
| -30 | PPCLoadObject | a0 | loads a relocatable ELF object from a file |
| -36 | PPCUnLoadObject | a0 | frees a loaded object |
| -42 | PPCRunObject | a0/a1 | the object as a task that is waited for (see Tasks); argument in r3, result is what the entry returns |
| -48 | PPCAllocMem | d0/d1 | memory both processors can use (flags as for exec) |
| -54 | PPCFreeMem | a1,d0 | frees it |
| -60 | PPCAllocVec | d0/d1 | as -48 |
| -66 | PPCFreeVec | a1 | frees it |
| -72 | (reserved) |  | returns 0 |
| -78 | (reserved) |  | returns 0 |
| -84 | PPCCreateTask | a0/a1 | starts the object as a task (see Tasks); returns the task, or with PPCTASKTAG_WAITFINISH the task's result |
| -90 | PPCDeleteTask | a0 | frees a task that has ended (TRUE); a running task is not removed (FALSE, reported on the serial port) |
| -96 | PPCSignalTask | a0,d0 | sets signals of the task (those of its 68k process) |
| -102 | PPCFindTask | a0 | task by name; NULL as the name: the calling task, if the caller is a task's 68k process |
| -108 | (reserved) |  | returns 0 |
| -114 | PPCRunKernelObject | a0/a1 | not implemented (reports its offset on the serial port, returns 0) |
| -120 | (reserved) |  | returns 0 |
| -126 | (reserved) |  | returns 0 |
| -132 | PPCGetTaskAttrs | a0/a1 | value of the first known tag: NAME, PRIORITY, STATE (wait while the task is in PPCWait or PPCWaitPort, otherwise ready), ELFOBJECT, MSGPORT, STARTUP_MSG, STARTUP_MSGDATA, STARTUP_MSGLENGTH, STARTUP_MSGID; TASK selects the task; HOOK with ALLTASK calls the hook once per running task (a2 = task) |
| -138 | PPCGetAttrs | a0 | CPU, CPUCOUNT, CPUCLOCK, CPUREV, CPUPLL (see below) |
| -144 | PPCFindTaskObject | a0 | not implemented (reports its offset on the serial port, returns 0) |
| -150 | PPCRunKernelObjectFPU | a0,a1 | not implemented (reports its offset on the serial port, returns 0) |
| -156 | PPCReadLong | a0 | not implemented (reports its offset on the serial port, returns 0) |
| -162 | PPCWriteLong | a0,d0 | not implemented (reports its offset on the serial port, returns 0) |
| -168 | (reserved) |  | returns 0 |
| -174 | (reserved) |  | returns 0 |
| -180 | PPCStartTask | a0/a1 | not implemented (reports its offset on the serial port, returns 0) |
| -186 | PPCStopTask | a0/a1 | not implemented (reports its offset on the serial port, returns 0) |
| -192 | PPCSetTaskAttrs | a0/a1 | not implemented (reports its offset on the serial port, returns 0) |
| -198 | PPCGetObjectAttrs | a0/a1/a2 | not implemented (reports its offset on the serial port, returns 0) |
| -204 | PPCWriteLongFlush | a0,d0 | not implemented (reports its offset on the serial port, returns 0) |
| -210 | PPCReadWord | a0 | not implemented (reports its offset on the serial port, returns 0) |
| -216 | PPCWriteWord | a0,d0 | not implemented (reports its offset on the serial port, returns 0) |
| -222 | PPCReadByte | a0 | not implemented (reports its offset on the serial port, returns 0) |
| -228 | PPCWriteByte | a0,d0 | not implemented (reports its offset on the serial port, returns 0) |
| -234 | PPCCreatePool | d0/d1/d2 | not implemented (reports its offset on the serial port, returns 0) |
| -240 | PPCDeletePool | a0 | not implemented (reports its offset on the serial port, returns 0) |
| -246 | PPCAllocPooled | a0,d0 | not implemented (reports its offset on the serial port, returns 0) |
| -252 | PPCFreePooled | a0/a1,d0 | not implemented (reports its offset on the serial port, returns 0) |
| -258 | PPCAllocVecPooled | a0,d0 | not implemented (reports its offset on the serial port, returns 0) |
| -264 | PPCFreeVecPooled | a0/a1 | not implemented (reports its offset on the serial port, returns 0) |
| -270 | PPCCreatePort | a0 | creates a port (tags NAME, ERROR); a name must be unused |
| -276 | PPCDeletePort | a0 | deletes a port; FALSE while it is obtained |
| -282 | PPCObtainPort | a0 | finds a named port and counts the use (tags NAME, ERROR) |
| -288 | PPCReleasePort | a0 | gives an obtained port back |
| -294 | PPCCreateMessage | a0,d0 | creates a message that is replied to the given port |
| -300 | PPCDeleteMessage | a0 | deletes a message |
| -306 | PPCGetMessageAttr | a0,d0 | PPCMSGTAG_DATA, DATALENGTH or MSGID of a message |
| -312 | PPCGetMessage | a0 | next message of a port, or NULL |
| -318 | (reserved) |  | returns 0 |
| -324 | PPCReplyMessage | a0 | sends a message back to the port it was created for |
| -330 | PPCSendMessage | a0/a1/a2,d0/d1 | sends a message with data pointer, length and id to a port |
| -336 | PPCWaitPort | a0 | waits for a message at a port; only for the task that created the port |
| -342 | PPCCacheClearE | a0,d0/d1 | not implemented (reports its offset on the serial port, returns 0) |
| -348 | PPCCacheInvalidE | a0,d0/d1 | not implemented (reports its offset on the serial port, returns 0) |
| -354 | (reserved) |  | returns 0 |
| -360 | (reserved) |  | returns 0 |
| -366 | PPCCreatePortList | a0,d0 | creates a port list from a NULL-terminated array of ports and a mask of further signals |
| -372 | PPCDeletePortList | a0 | deletes a port list |
| -378 | PPCAddPortList | a0/a1 | adds a port to a port list (at most 32) |
| -384 | PPCRemPortList | a0/a1 | takes a port out of a port list |
| -390 | PPCWaitPortList | a0 | waits for the list: the first port with a message, or NULL when a signal of the further mask came |
| -396 | PPCGetPortListAttr | a0,d0 | PPCPORTLISTTAG_EXTENDEDSIGNALS or RECEIVEDSIGNALS (what the last wait returned) |
| -402 | PPCSetPortListAttr | a0,d0,d1 | sets PPCPORTLISTTAG_EXTENDEDSIGNALS |
| -408 | PPCLoadObjectTagList | a0 | by file name, or from memory with address and length; other tags are refused |
| -414 | PPCSetAttrs | a0 | not implemented (reports its offset on the serial port, returns 0) |
| -420 | (reserved) |  | returns 0 |
| -426 | (reserved) |  | returns 0 |
| -432 | PPCCacheTrashE | a0,d0/d1 | not implemented (reports its offset on the serial port, returns 0) |
| -438 | (reserved) |  | returns 0 |
| -444 | (reserved) |  | returns 0 |
| -450 | (reserved) |  | returns 0 |
| -456 | (reserved) |  | returns 0 |

72 slots, 56 public functions.

## PPCGetAttrs (-138)

Takes a tag list in a0; the tag's data is the processor number (0). The value for the first known tag is
returned in d0.

| Tag | Value | Returned |
|---|---|---|
| PPCINFOTAG_CPU | 0x8001F001 | upper half of the processor version register (603 = 3 ... 604e = 9; a 750 gives 8, which the developer kit does not list) |
| PPCINFOTAG_CPUCOUNT | 0x8001F002 | 1 |
| PPCINFOTAG_CPUCLOCK | 0x8001F003 | core clock in MHz |
| PPCINFOTAG_CPUREV | 0x8001F004 | lower half of the processor version register |
| PPCINFOTAG_CPUPLL | 0x8001F008 | top four bits of HID1 |

The units are derived, not documented (another ppc.library emulation returns the same kinds of values): they are chosen so that `PPCInfos` prints the same kind of line as with
the Phase5 library on an emulated Blizzard PPC (processor 7, a clock figure in MHz, a one-digit PLL value).
The register columns of -150, -390 and -402 were corrected on 2026-12-28 after the pragma file of the
developer kit.


## Tasks, ports, messages, signals

How it is built (2026-12-28, emulator only):

- `PPCCreateTask` starts a 68k process named `PPC:MsgHandler <name>`; that process calls the kernel and stays
  there until the PowerPC task has ended. Every 68k call of the task runs in this process, as the developer
  kit describes for the original. The task's name is PPCTASKTAG_NAME, otherwise the file name of the object
  (measured on the original for `PPCRunObject`: its task is listed under the object's file name).
- Tags acted on: ARG1 to ARG8 (r3 to r10), NAME, PRIORITY (of the 68k process), ERROR, WAITFINISH, MSGPORT,
  STARTUP_MSG with DATA, LENGTH and ID, INPUTHANDLE, OUTPUTHANDLE, ERRORHANDLE. Without handle tags the
  process has the NIL: handles dos.library gives it, so a program's text is not seen - measured the same
  way on the original (`PPCLoad memory.elf >file` leaves only the result line). The caller's handles are
  not closed. Other tags of the list go on to `CreateNewProc`. Not acted on: STACKSIZE (the kernel takes
  the 68k stack size, at least 512 KiB), CACHEFLUSH, STOPTASK, EXCEPTIONHOOK, BREAKSIGNAL, CPUHINT,
  EXTUSERDATA.
- When the task ends, its own port is deleted, the startup message is replied (that is how a creator learns
  of the end) and a waiting creator gets the result. A task created without WAITFINISH stays known until
  `PPCDeleteTask`; what is left over is freed when the library is unloaded.
- Ports and messages are exec ports and messages with a few fields behind them. All operations on them are
  done on the 68k: a PowerPC task comes over through its 68k process (one 68k service function, arguments
  in d0-d5). No list is shared between the processors, so no locking across them is needed; the price is
  one change of processor per operation.
- A task's signals are the exec signals of its 68k process. `PPCWait` on the PowerPC waits in that process.
- `PPCFindTask` by name finds running tasks only; of two with the same name the older one.
- An ended task holds its PowerPC stack (at least 512 KiB) until the kernel's clean-up task comes by, every
  five seconds; many short tasks in a row take that memory for a moment.
- The library is not removed from memory while an object is loaded, a task's 68k process is still inside
  it or a task has not been deleted and still runs.

- `PPCCreateTask` returns once the task's 68k process is set up, so the task's port can be asked for at once
  (the developer kit's message examples do that).
- Port lists live on the 68k as the ports do. Semaphores are the kernel's own and never leave the PowerPC.

Not there: `PPCStartTask`, `PPCStopTask`, `PPCSetTaskAttrs`, `PPCFindTaskObject`, removing a running task,
exception hooks, the notifying timer objects, PPCPORTTAG_TIMEOUT/MACHINE/LOCAL/GLOBAL, the task attributes
for registers and stack use.

## PowerPC side (functions programs import by name)

Carried inside the library as a relocatable ELF object (`src/glue_ppc.c`) and loaded on first use.

| Name | State |
|---|---|
| PPCAllocVec, PPCFreeVec, PPCAllocMem, PPCFreeMem | memory from the kernel, aligned to 32 bytes |
| PPCCreatePool, PPCDeletePool, PPCAllocPooled, PPCFreePooled | the kernel's pools; puddles are at least 4096 bytes |
| PPCCallM68k, PPCCallOS | synchronous call of a 68k function or library function with the registers of `struct Caos`; result d0. The cache modes and `IF_ASYNC` are not acted on |
| PPCprintf | `%d %u %x %X %s %c %p %%` with width, `-`, `0`, `l`; arguments as in the System V calling convention; text goes to the output of the task's own 68k process (NIL: unless PPCTASKTAG_OUTPUTHANDLE was given) |
| PPCFindTask, PPCGetTaskAttr | the task by name or the calling task; the task attributes listed at -132, and the ARG tags |
| PPCCreatePort, PPCDeletePort, PPCObtainPort, PPCReleasePort | as the 68k functions |
| PPCCreateMessage, PPCDeleteMessage, PPCSendMessage, PPCGetMessage, PPCGetMessageAttr, PPCReplyMessage, PPCWaitPort | as the 68k functions |
| PPCAllocSignal, PPCFreeSignal, PPCSetSignal, PPCWait, PPCSignal | the signals of the task's 68k process |
| PPCSignalTask | as PPCSignal |
| PPCOpen, PPCClose, PPCRead, PPCWrite, PPCSeek, PPCOutput, PPCInput | dos.library, called in the task's 68k process |
| PPCGetAttr | as the 68k PPCGetAttrs with one tag |
| PPCVersion, PPCRevision | 46 and 41 |
| PPCReadByte/Word/Long, PPCWriteByte/Word/Long | plain memory access |
| PPCNewList, PPCAddHead, PPCAddTail, PPCInsert, PPCRemove, PPCRemHead, PPCRemTail, PPCEnqueue, PPCFindName | exec-style lists, done on the PowerPC |
| the same with `Sync` at the end | under one lock (a kernel semaphore) shared by all such lists |
| PPCNextTagItem, PPCFindTagItem, PPCGetTagData | tag lists, done on the PowerPC |
| strlen, strcpy, strcmp, memcpy | plain C |
| PPCCreateSemaphore, PPCDeleteSemaphore, PPCObtainSemaphore, PPCObtainSemaphoreShared, PPCAttemptSemaphore, PPCAttemptSemaphoreShared, PPCReleaseSemaphore, and the four `...ByName` | the kernel's semaphores, entirely on the PowerPC (no change of processor); tags NAME and ERROR; a semaphore deleted while in use goes with its last release |
| PPCCreatePortList ... PPCSetPortListAttr | as the 68k functions |
| PPCFinishTask | ends the task with the result in r3, from any call depth |
| PPCSetTaskAttr | PPCTASKTAG_EXTUSERDATA only |
| PPCLoadObject, PPCUnLoadObject | as the 68k functions |
| PPCDoMethodA, PPCDoSuperMethodA, PPCCoerceMethodA | call the 68k class dispatcher of a boopsi object (not tried with a real object) |
| PPCCacheFlush, PPCCacheFlushAll | the kernel's SetCache: data cache flush, then instruction cache invalidate (not tried beyond being called) |
| PPCsprintf, PPCfprintf, PPCkprintf and the `v` forms | as PPCprintf (all return the characters written + 1, as the Phase5 library does); into a string, a dos file, or the serial port. Also know `.precision`, 64-bit values (`ll`, `L`) and `%f %g %e` (e is written like f) |
| PPCAdd64 ... PPCDivRem64 and the `...64p` forms | 64-bit arithmetic; the `p` forms take pointers and put the result at the first |
| __adddi3, __subdi3, __negdi2, __muldi3, __divdi3, __moddi3, __udivdi3, __umoddi3, __qdivrem, __ashldi3, __ashrdi3, __lshldi3, __lshrdi3, __anddi3, __iordi3, __xordi3, __cmpdi2, __ucmpdi2, __fixdfdi, __fixsfdi, __fixunsdfdi, __fixunssfdi, __floatdidf, __floatdisf, __floatunsdidf (+ __floatundidf, __floatundisf) | what a compiler calls for 64-bit arithmetic; written here, not taken from a compiler library |
| PPCCreateTimerObject, PPCDeleteTimerObject, PPCSetTimerObject, PPCGetTimerObject | the measuring kind (PPCTIMERTAG_CPU): a tick is a microsecond of the kernel's clock. The notifying 50 Hz kind is not there (creation fails) |
| __lmulq, PPCAllocVecPooled, PPCFreeVecPooled, PPCCacheInvalid, PPCOpenLibrary, PPCCloseLibrary, PPCGetLibSymbol, PPCCreateTask, PPCGetObjectAttrs, PPCLoadObjectTagList, PPCRawDoFmt | not there; loading an object that uses one fails and names every missing symbol on the serial port ("missing: PPCOpenLibrary") |
