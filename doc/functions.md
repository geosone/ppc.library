# ppc.library function table (68k side)

Names, order and register use of the public PowerUp interface (ppc.library V46), as documented in the
Phase5 PowerUp developer material. Private slots are kept as reserved entries so the offsets match.

| Offset | Function | Registers | State |
|---:|---|---|---|
| -30 | PPCLoadObject | a0 | not implemented |
| -36 | PPCUnLoadObject | a0 | not implemented |
| -42 | PPCRunObject | a0/a1 | not implemented |
| -48 | PPCAllocMem | d0/d1 | not implemented |
| -54 | PPCFreeMem | a1,d0 | not implemented |
| -60 | PPCAllocVec | d0/d1 | not implemented |
| -66 | PPCFreeVec | a1 | not implemented |
| -72 | (reserved) |  | returns 0 |
| -78 | (reserved) |  | returns 0 |
| -84 | PPCCreateTask | a0/a1 | not implemented |
| -90 | PPCDeleteTask | a0 | not implemented |
| -96 | PPCSignalTask | a0,d0 | not implemented |
| -102 | PPCFindTask | a0 | not implemented |
| -108 | (reserved) |  | returns 0 |
| -114 | PPCRunKernelObject | a0/a1 | not implemented |
| -120 | (reserved) |  | returns 0 |
| -126 | (reserved) |  | returns 0 |
| -132 | PPCGetTaskAttrs | a0/a1 | not implemented |
| -138 | PPCGetAttrs | a0 | CPU, CPUCOUNT, CPUCLOCK, CPUREV, CPUPLL (see below) |
| -144 | PPCFindTaskObject | a0 | not implemented |
| -150 | PPCRunKernelObjectFPU | a0,a1 | not implemented |
| -156 | PPCReadLong | a0 | not implemented |
| -162 | PPCWriteLong | a0,d0 | not implemented |
| -168 | (reserved) |  | returns 0 |
| -174 | (reserved) |  | returns 0 |
| -180 | PPCStartTask | a0/a1 | not implemented |
| -186 | PPCStopTask | a0/a1 | not implemented |
| -192 | PPCSetTaskAttrs | a0/a1 | not implemented |
| -198 | PPCGetObjectAttrs | a0/a1/a2 | not implemented |
| -204 | PPCWriteLongFlush | a0,d0 | not implemented |
| -210 | PPCReadWord | a0 | not implemented |
| -216 | PPCWriteWord | a0,d0 | not implemented |
| -222 | PPCReadByte | a0 | not implemented |
| -228 | PPCWriteByte | a0,d0 | not implemented |
| -234 | PPCCreatePool | d0/d1/d2 | not implemented |
| -240 | PPCDeletePool | a0 | not implemented |
| -246 | PPCAllocPooled | a0,d0 | not implemented |
| -252 | PPCFreePooled | a0/a1,d0 | not implemented |
| -258 | PPCAllocVecPooled | a0,d0 | not implemented |
| -264 | PPCFreeVecPooled | a0/a1 | not implemented |
| -270 | PPCCreatePort | a0 | not implemented |
| -276 | PPCDeletePort | a0 | not implemented |
| -282 | PPCObtainPort | a0 | not implemented |
| -288 | PPCReleasePort | a0 | not implemented |
| -294 | PPCCreateMessage | a0,d0 | not implemented |
| -300 | PPCDeleteMessage | a0 | not implemented |
| -306 | PPCGetMessageAttr | a0,d0 | not implemented |
| -312 | PPCGetMessage | a0 | not implemented |
| -318 | (reserved) |  | returns 0 |
| -324 | PPCReplyMessage | a0 | not implemented |
| -330 | PPCSendMessage | a0/a1/a2,d0/d1 | not implemented |
| -336 | PPCWaitPort | a0 | not implemented |
| -342 | PPCCacheClearE | a0,d0/d1 | not implemented |
| -348 | PPCCacheInvalidE | a0,d0/d1 | not implemented |
| -354 | (reserved) |  | returns 0 |
| -360 | (reserved) |  | returns 0 |
| -366 | PPCCreatePortList | a0,d0 | not implemented |
| -372 | PPCDeletePortList | a0 | not implemented |
| -378 | PPCAddPortList | a0/a1 | not implemented |
| -384 | PPCRemPortList | a0/a1 | not implemented |
| -390 | PPCWaitPortList | a0 | not implemented |
| -396 | PPCGetPortListAttr | a0,d0 | not implemented |
| -402 | PPCSetPortListAttr | a0,d0,d1 | not implemented |
| -408 | PPCLoadObjectTagList | a0 | not implemented |
| -414 | PPCSetAttrs | a0 | not implemented |
| -420 | (reserved) |  | returns 0 |
| -426 | (reserved) |  | returns 0 |
| -432 | PPCCacheTrashE | a0,d0/d1 | not implemented |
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

