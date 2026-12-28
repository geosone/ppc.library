# ppc.library function table (68k side)

Names, order and register use of the public PowerUp interface (ppc.library V46), as documented in the
Phase5 PowerUp developer material. Private slots are kept as reserved entries so the offsets match.

| Offset | Function | Registers | State |
|---:|---|---|---|
| -30 | PPCLoadObject | a0 | loads a relocatable ELF object from a file |
| -36 | PPCUnLoadObject | a0 | frees a loaded object |
| -42 | PPCRunObject | a0/a1 | runs the object's entry on the PowerPC and waits; argument in r3, result is what the entry returns |
| -48 | PPCAllocMem | d0/d1 | memory both processors can use (flags as for exec) |
| -54 | PPCFreeMem | a1,d0 | frees it |
| -60 | PPCAllocVec | d0/d1 | as -48 |
| -66 | PPCFreeVec | a1 | frees it |
| -72 | (reserved) |  | returns 0 |
| -78 | (reserved) |  | returns 0 |
| -84 | PPCCreateTask | a0/a1 | not implemented (reports its offset on the serial port, returns 0) |
| -90 | PPCDeleteTask | a0 | not implemented (reports its offset on the serial port, returns 0) |
| -96 | PPCSignalTask | a0,d0 | not implemented (reports its offset on the serial port, returns 0) |
| -102 | PPCFindTask | a0 | not implemented (reports its offset on the serial port, returns 0) |
| -108 | (reserved) |  | returns 0 |
| -114 | PPCRunKernelObject | a0/a1 | not implemented (reports its offset on the serial port, returns 0) |
| -120 | (reserved) |  | returns 0 |
| -126 | (reserved) |  | returns 0 |
| -132 | PPCGetTaskAttrs | a0/a1 | not implemented (reports its offset on the serial port, returns 0) |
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
| -270 | PPCCreatePort | a0 | not implemented (reports its offset on the serial port, returns 0) |
| -276 | PPCDeletePort | a0 | not implemented (reports its offset on the serial port, returns 0) |
| -282 | PPCObtainPort | a0 | not implemented (reports its offset on the serial port, returns 0) |
| -288 | PPCReleasePort | a0 | not implemented (reports its offset on the serial port, returns 0) |
| -294 | PPCCreateMessage | a0,d0 | not implemented (reports its offset on the serial port, returns 0) |
| -300 | PPCDeleteMessage | a0 | not implemented (reports its offset on the serial port, returns 0) |
| -306 | PPCGetMessageAttr | a0,d0 | not implemented (reports its offset on the serial port, returns 0) |
| -312 | PPCGetMessage | a0 | not implemented (reports its offset on the serial port, returns 0) |
| -318 | (reserved) |  | returns 0 |
| -324 | PPCReplyMessage | a0 | not implemented (reports its offset on the serial port, returns 0) |
| -330 | PPCSendMessage | a0/a1/a2,d0/d1 | not implemented (reports its offset on the serial port, returns 0) |
| -336 | PPCWaitPort | a0 | not implemented (reports its offset on the serial port, returns 0) |
| -342 | PPCCacheClearE | a0,d0/d1 | not implemented (reports its offset on the serial port, returns 0) |
| -348 | PPCCacheInvalidE | a0,d0/d1 | not implemented (reports its offset on the serial port, returns 0) |
| -354 | (reserved) |  | returns 0 |
| -360 | (reserved) |  | returns 0 |
| -366 | PPCCreatePortList | a0,d0 | not implemented (reports its offset on the serial port, returns 0) |
| -372 | PPCDeletePortList | a0 | not implemented (reports its offset on the serial port, returns 0) |
| -378 | PPCAddPortList | a0/a1 | not implemented (reports its offset on the serial port, returns 0) |
| -384 | PPCRemPortList | a0/a1 | not implemented (reports its offset on the serial port, returns 0) |
| -390 | PPCWaitPortList | a0 | not implemented (reports its offset on the serial port, returns 0) |
| -396 | PPCGetPortListAttr | a0,d0 | not implemented (reports its offset on the serial port, returns 0) |
| -402 | PPCSetPortListAttr | a0,d0,d1 | not implemented (reports its offset on the serial port, returns 0) |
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


## PowerPC side (functions programs import by name)

Carried inside the library as a relocatable ELF object (`src/glue_ppc.c`) and loaded on first use.

| Name | State |
|---|---|
| PPCAllocVec, PPCFreeVec, PPCAllocMem, PPCFreeMem | memory from the kernel, aligned to 32 bytes |
| PPCCreatePool, PPCDeletePool, PPCAllocPooled, PPCFreePooled | the kernel's pools; puddles are at least 4096 bytes |
| PPCCallM68k, PPCCallOS | synchronous call of a 68k function or library function with the registers of `struct Caos`; result d0. The cache modes and `IF_ASYNC` are not acted on |
| PPCprintf | `%d %u %x %X %s %c %p %%` with width, `-`, `0`, `l`; arguments as in the System V calling convention; text goes to the output of the 68k process that started the program |
| every other name of the developer kit (about 170) | not there; loading an object that uses one fails and names the symbol on the serial port |
