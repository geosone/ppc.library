/* SPDX-License-Identifier: LGPL-2.1-only
 * Copyright (C) 2026 SpeedUP PPC 1200 project
 *
 * ppc.library, 68k side: the PowerUP interface (function table of V46, doc/functions.md) on the shared
 * kernel, which it reaches through ppccore.library only. State: PPCGetAttrs answers; every other function
 * returns 0 (see doc/functions.md).
 * Version: 46.41 - software that tells this library from the Phase5 one goes by "46, revision 41 or more".
 */
#include <exec/types.h>
#include <exec/execbase.h>
#include <exec/memory.h>
#include <exec/resident.h>
#include <exec/libraries.h>
#include <utility/tagitem.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <ppccore/ppccore.h>

#define REG(r, decl) register decl __asm(#r)

int ppclib_not_a_program(void)
{
    return -1;
}

#define LIB_VERSION  46
#define LIB_REVISION 41
static const char lib_name[] = "ppc.library";
static const char lib_id[] = "ppc.library 46.41 (28.12.2026) SpeedUP PPC 1200 project\r\n";

/* PPCGetAttrs tags and processor numbers of the PowerUP interface (ppclib/ppc.h of the developer kit) */
#define PPCINFOTAG_CPU       0x8001F001UL
#define PPCINFOTAG_CPUCOUNT  0x8001F002UL
#define PPCINFOTAG_CPUCLOCK  0x8001F003UL
#define PPCINFOTAG_CPUREV    0x8001F004UL
#define PPCINFOTAG_CPUPLL    0x8001F008UL

struct PPCLibBase {
    struct Library lib;
    UWORD pad;
    BPTR segments;
    struct ExecBase *sysbase;
    struct Library *core;
};

ULONG core_info(struct Library *core, ULONG item);
__asm(".text\n.even\n_core_info:\n\tmove.l a6,-(sp)\n\tmove.l 8(sp),a6\n\tmove.l 12(sp),d0\n\tjsr -36(a6)\n"
      "\tmove.l (sp)+,a6\n\trts\n");

static struct Library *L_Open(REG(a6, struct PPCLibBase *base))
{
    base->lib.lib_OpenCnt++;
    base->lib.lib_Flags &= ~LIBF_DELEXP;
    return &base->lib;
}

static BPTR L_Expunge(REG(a6, struct PPCLibBase *base))
{
    struct ExecBase *SysBase = base->sysbase;
    BPTR segments;

    if (base->lib.lib_OpenCnt) {
        base->lib.lib_Flags |= LIBF_DELEXP;
        return 0;
    }
    /* this front end goes; the kernel (ppccore.library) and the other front end stay */
    segments = base->segments;
    Remove(&base->lib.lib_Node);
    CloseLibrary(base->core);
    FreeMem((UBYTE *)base - base->lib.lib_NegSize, base->lib.lib_NegSize + base->lib.lib_PosSize);
    return segments;
}

static BPTR L_Close(REG(a6, struct PPCLibBase *base))
{
    if (--base->lib.lib_OpenCnt == 0 && (base->lib.lib_Flags & LIBF_DELEXP))
        return L_Expunge(base);
    return 0;
}

static ULONG L_Nothing(void)
{
    return 0;
}

/* -138 PPCGetAttrs(tags)(a0): the value for the first tag it knows; ti_Data is the processor number */
static ULONG P_GetAttrs(REG(a0, struct TagItem *tags), REG(a6, struct PPCLibBase *base))
{
    ULONG pvr = core_info(base->core, PPCCORE_INFO_PVR);

    for (; tags; tags++) {
        switch (tags->ti_Tag) {
        case TAG_END:    return 0;
        case TAG_IGNORE: continue;
        case TAG_MORE:   tags = (struct TagItem *)tags->ti_Data - 1; continue;
        case TAG_SKIP:   tags += tags->ti_Data; continue;
        case PPCINFOTAG_CPU:      return pvr >> 16;     /* the kit's numbers are these: 3 = 603 ... 9 = 604e */
        case PPCINFOTAG_CPUREV:   return pvr & 0xFFFF;
        case PPCINFOTAG_CPUCOUNT: return core_info(base->core, PPCCORE_INFO_CPUS);
        case PPCINFOTAG_CPUCLOCK: return (core_info(base->core, PPCCORE_INFO_CPU_HZ) + 500000) / 1000000;
        case PPCINFOTAG_CPUPLL:   return core_info(base->core, PPCCORE_INFO_HID1) >> 28;
        }
    }
    return 0;
}

static struct Library *L_Init(REG(d0, struct PPCLibBase *base), REG(a0, BPTR segments), REG(a6, struct ExecBase *SysBase))
{
    base->segments = segments;
    base->sysbase = SysBase;
    base->lib.lib_Node.ln_Type = NT_LIBRARY;
    base->lib.lib_Node.ln_Name = (char *)lib_name;
    base->lib.lib_Flags = LIBF_SUMUSED | LIBF_CHANGED;
    base->lib.lib_Version = LIB_VERSION;
    base->lib.lib_Revision = LIB_REVISION;
    base->lib.lib_IdString = (APTR)lib_id;
    base->core = OpenLibrary((STRPTR)PPCCORE_NAME, 1);
    if (base->core)
        return &base->lib;
    FreeMem((UBYTE *)base - base->lib.lib_NegSize, base->lib.lib_NegSize + base->lib.lib_PosSize);
    return 0;
}

#define N (APTR)L_Nothing
static const APTR functions[] = {
    (APTR)L_Open, (APTR)L_Close, (APTR)L_Expunge, (APTR)L_Nothing,
    /* -30 */ N, N, N, N, N, N, N, N, N, N,             /* -30 .. -84 */
    /* -90 */ N, N, N, N, N, N, N, N,                   /* -90 .. -132 */
    /* -138 */ (APTR)P_GetAttrs,
    /* -144 */ N, N, N, N, N, N, N, N, N, N,            /* -144 .. -198 */
    /* -204 */ N, N, N, N, N, N, N, N, N, N,            /* -204 .. -258 */
    /* -264 */ N, N, N, N, N, N, N, N, N, N,            /* -264 .. -318 */
    /* -324 */ N, N, N, N, N, N, N, N, N, N,            /* -324 .. -378 */
    /* -384 */ N, N, N, N, N, N, N, N, N, N,            /* -384 .. -438 */
    /* -444 */ N, N, N,                                 /* -444 .. -456 */
    (APTR)-1
};

static const ULONG init_table[] = {
    sizeof(struct PPCLibBase), (ULONG)functions, 0, (ULONG)L_Init
};

extern const struct Resident ppclib_resident;
const struct Resident ppclib_resident __attribute__((aligned(4))) = {       /* ramlib only finds it on a long boundary */
    RTC_MATCHWORD, (struct Resident *)&ppclib_resident, (APTR)(&ppclib_resident + 1),
    RTF_AUTOINIT, LIB_VERSION, NT_LIBRARY, 0,
    (char *)lib_name, (char *)lib_id, (APTR)init_table
};
