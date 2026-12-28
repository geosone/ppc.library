/* SPDX-License-Identifier: LGPL-2.1-only
 * Copyright (C) 2026 SpeedUP PPC 1200 project
 *
 * ppc.library, 68k side: the PowerUP interface (function table of V46, doc/functions.md) on the shared
 * kernel, which it reaches through ppccore.library only. State (see doc/functions.md): PPCGetAttrs,
 * loading, running and unloading ELF objects, the four memory functions. Every other function reports
 * itself on the serial port and returns 0. The PowerPC side is src/glue_ppc.c, loaded on first use.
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
#include <proto/dos.h>
#include <ppccore/ppccore.h>
#include "elfload.h"

#define REG(r, decl) register decl __asm(#r)

int ppclib_not_a_program(void)
{
    return -1;
}

#include "glue_elf.h"                       /* generated: src/glue_ppc.c as a relocatable ELF object */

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

#define PPCELFLOADTAG_ELFNAME    0x80023300UL
#define PPCELFLOADTAG_ELFADDRESS 0x80023301UL
#define PPCELFLOADTAG_ELFLENGTH  0x80023302UL

/* the kernel's 68k functions (offsets of the WarpOS powerpc.library, see ppccore.h) */
#define K_RUNPPC      (-30)
#define K_ALLOCVEC32  (-54)
#define K_FREEVEC32   (-60)
#define K_SETCACHE68K (-96)
#define CACHE_ICACHEINV 10

#define GLUE_SYMBOLS 32
#define OBJECT_MAGIC 0x50555045UL           /* 'PUPE' */

struct PPCObject {                          /* what PPCLoadObject returns */
    ULONG magic;
    APTR image;
    ULONG size;
    ULONG entry;
};

struct PPCArgs {                            /* the kernel's call structure */
    APTR PP_Code;
    LONG PP_Offset;
    ULONG PP_Flags;
    APTR PP_Stack;
    ULONG PP_StackSize;
    ULONG PP_Regs[15];
    ULONG PP_FRegs[16];
};

struct PPCLibBase {
    struct Library lib;
    UWORD pad;
    BPTR segments;
    struct ExecBase *sysbase;
    struct Library *core;
    struct Library *dosbase;
    APTR kernel;                            /* the kernel's function table */
    APTR glue;                              /* the loaded PowerPC side */
    ULONG objects;                          /* loaded and not yet unloaded */
    UWORD nsyms;
    struct {
        const char *name;
        ULONG addr;
    } syms[GLUE_SYMBOLS];                   /* what the PowerPC side offers to loaded programs */
};

static struct PPCLibBase *the_base;         /* for the function the PowerPC side calls back */

/* ULONG lib_call(base, offset, d0, d1, a0, a1): a library function with these registers */
ULONG lib_call(APTR base, LONG offset, ULONG d0, ULONG d1, ULONG a0, ULONG a1);
void raw_putc(struct ExecBase *sysbase, ULONG ch);
extern const UBYTE unimpl_stubs[];
__asm(".text\n.even\n_lib_call:\n\tmovem.l d2/a6,-(sp)\n\tmove.l 12(sp),a6\n\tmove.l 16(sp),d2\n\tmove.l 20(sp),d0\n"
      "\tmove.l 24(sp),d1\n\tmove.l 28(sp),a0\n\tmove.l 32(sp),a1\n\tjsr 0(a6,d2.l)\n\tmovem.l (sp)+,d2/a6\n\trts\n"
      "_raw_putc:\n\tmove.l a6,-(sp)\n\tmove.l 8(sp),a6\n\tmove.l 12(sp),d0\n\tjsr -516(a6)\n\tmove.l (sp)+,a6\n\trts\n"
      /* one small entry for every function that is not there yet: its number, then the common report */
      "\t.set slot,0\n_unimpl_stubs:\n\t.rept 72\n\tmoveq #slot,d0\n\tbra.w unimpl_common\n\t.set slot,slot+1\n\t.endr\n"
      "unimpl_common:\n\tmove.l d0,-(sp)\n\tjsr _unimpl_report\n\taddq.l #4,sp\n\tmoveq #0,d0\n\trts\n");

#define core_info(core, item) lib_call(core, PPCCORE_LVO_INFO, item, 0, 0, 0)

static void say(const char *text)
{
    if (the_base)
        while (*text)
            raw_putc(the_base->sysbase, *text++);
}

static void say_number(ULONG v, ULONG base)
{
    char buf[12];
    int i = sizeof(buf);

    buf[--i] = 0;
    do {
        buf[--i] = "0123456789abcdef"[v % base];
        v /= base;
    } while (v);
    say(buf + i);
}

void unimpl_report(ULONG slot)
{
    say("ppc.library: function -");
    say_number(30 + 6 * slot, 10);
    say(" is not implemented\n");
}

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
    if (base->objects) {                    /* loaded programs use our PowerPC side */
        base->lib.lib_Flags |= LIBF_DELEXP;
        return 0;
    }
    /* this front end goes; the kernel (ppccore.library) and the other front end stay */
    if (base->glue)
        lib_call(base->kernel, K_FREEVEC32, 0, 0, 0, (ULONG)base->glue);
    if (base->dosbase)
        CloseLibrary(base->dosbase);
    the_base = 0;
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

/* ---- loading ---- */

static void *tmp_alloc(void *ctx, elf_u32 size)
{
    struct ExecBase *SysBase = ((struct PPCLibBase *)ctx)->sysbase;

    return AllocMem(size, MEMF_PUBLIC);
}

static void tmp_free(void *ctx, void *mem, elf_u32 size)
{
    struct ExecBase *SysBase = ((struct PPCLibBase *)ctx)->sysbase;

    FreeMem(mem, size);
}

static int image_alloc(void *ctx, elf_u32 size, unsigned char **host, elf_u32 *addr)
{
    struct PPCLibBase *base = ctx;

    *host = (unsigned char *)lib_call(base->kernel, K_ALLOCVEC32, size, MEMF_PUBLIC | MEMF_CLEAR, 0, 0);
    *addr = (elf_u32)*host;                 /* one address map for both processors */
    return *host == 0;
}

static int same_name(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static elf_u32 glue_symbol(void *ctx, const char *name)
{
    struct PPCLibBase *base = ctx;
    int i;

    for (i = 0; i < base->nsyms; i++)
        if (same_name(base->syms[i].name, name))
            return base->syms[i].addr;
    return 0;
}

static elf_u32 no_symbol(void *ctx, const char *name)
{
    return 0;
}

static void glue_define(void *ctx, const char *name, elf_u32 addr)
{
    struct PPCLibBase *base = ctx;

    if (base->nsyms < GLUE_SYMBOLS) {
        base->syms[base->nsyms].name = name;        /* points into glue_elf, which stays */
        base->syms[base->nsyms].addr = addr;
        base->nsyms++;
    } else
        say("ppc.library: symbol table of the PowerPC side is full\n");
}

static void say_failure(const char *what, int rc, struct elf_object *obj)
{
    say("ppc.library: ");
    say(what);
    switch (rc) {
    case ELF_E_FORMAT: say(": not a relocatable PowerPC ELF object\n"); break;
    case ELF_E_MEMORY: say(": no memory\n"); break;
    case ELF_E_SYMBOL: say(": symbol "); say(obj->fail_name); say(" is not known\n"); break;
    case ELF_E_RELOC:  say(": relocation kind "); say_number(obj->fail_info, 10); say(" is not supported\n"); break;
    default:           say(": a branch does not reach its target\n"); break;
    }
}

/* the 68k function the PowerPC side calls for text output (a0 text, d0 length), run by the process that
 * started the program */
static void P_Write68k(REG(a0, char *text), REG(d0, ULONG length))
{
    struct PPCLibBase *base = the_base;

    if (base && base->dosbase) {
        struct Library *DOSBase = base->dosbase;
        BPTR out = Output();

        if (out)
            Write(out, text, length);
    }
}

/* kernel table, dos.library and our PowerPC side: on first use, not in the library's start (that runs
 * on the small stack of the system's library loader) */
static int prepare(struct PPCLibBase *base)
{
    struct ExecBase *SysBase = base->sysbase;
    struct elf_ops ops = { base, tmp_alloc, tmp_free, image_alloc, no_symbol, glue_define, 0 };
    struct elf_object obj;
    ULONG *var;
    int rc;

    if (base->glue)
        return 1;
    if (lib_call(base->core, PPCCORE_LVO_INTERFACE, 0, 0, 0, 0) < 2)
        return 0;
    base->kernel = (APTR)core_info(base->core, PPCCORE_INFO_KERNEL_BASE);
    if (!base->kernel)
        return 0;
    if (!base->dosbase)
        base->dosbase = OpenLibrary((STRPTR)"dos.library", 37);
    if (!base->dosbase)
        return 0;
    base->nsyms = 0;
    rc = elf_load(glue_elf, sizeof(glue_elf), &ops, &obj);
    if (rc) {
        say_failure("PowerPC side", rc, &obj);
        if (obj.image)
            lib_call(base->kernel, K_FREEVEC32, 0, 0, 0, (ULONG)obj.image);
        return 0;
    }
    var = (ULONG *)glue_symbol(base, "PPCKernelBase");
    if (var)
        *var = (ULONG)base->kernel;
    var = (ULONG *)glue_symbol(base, "PPCWrite68k");
    if (var)
        *var = (ULONG)P_Write68k;
    lib_call(base->kernel, K_SETCACHE68K, CACHE_ICACHEINV, obj.size, (ULONG)obj.image, 0);
    base->glue = obj.image;
    return 1;
}

static struct PPCObject *load_image(struct PPCLibBase *base, const char *what, const UBYTE *file, ULONG length)
{
    struct ExecBase *SysBase = base->sysbase;
    struct elf_ops ops = { base, tmp_alloc, tmp_free, image_alloc, glue_symbol, 0, 0 };
    struct elf_object obj;
    struct PPCObject *object;
    int rc;

    rc = elf_load(file, length, &ops, &obj);
    object = rc ? 0 : AllocMem(sizeof(*object), MEMF_PUBLIC);
    if (!object) {
        if (rc)
            say_failure(what, rc, &obj);
        if (obj.image)
            lib_call(base->kernel, K_FREEVEC32, 0, 0, 0, (ULONG)obj.image);
        return 0;
    }
    lib_call(base->kernel, K_SETCACHE68K, CACHE_ICACHEINV, obj.size, (ULONG)obj.image, 0);
    object->magic = OBJECT_MAGIC;
    object->image = obj.image;
    object->size = obj.size;
    object->entry = obj.entry;
    base->objects++;
    return object;
}

/* -30 PPCLoadObject(name)(a0) */
static struct PPCObject *P_LoadObject(REG(a0, const char *name), REG(a6, struct PPCLibBase *base))
{
    struct ExecBase *SysBase = base->sysbase;
    struct Library *DOSBase;
    struct PPCObject *object = 0;
    UBYTE *file;
    LONG length;
    BPTR fh;

    if (!name || !prepare(base))
        return 0;
    DOSBase = base->dosbase;
    fh = Open((STRPTR)name, MODE_OLDFILE);
    if (!fh)
        return 0;
    Seek(fh, 0, OFFSET_END);
    length = Seek(fh, 0, OFFSET_BEGINNING);
    file = length > 0 ? AllocMem(length, MEMF_PUBLIC) : 0;
    if (file) {
        if (Read(fh, file, length) == length)
            object = load_image(base, name, file, length);
        FreeMem(file, length);
    }
    Close(fh);
    return object;
}

/* -408 PPCLoadObjectTagList(tags)(a0): by file name, or from memory (address and length) */
static struct PPCObject *P_LoadObjectTagList(REG(a0, struct TagItem *tags), REG(a6, struct PPCLibBase *base))
{
    const char *name = 0;
    const UBYTE *address = 0;
    ULONG length = 0;

    for (; tags; tags++) {
        if (tags->ti_Tag == TAG_END)
            break;
        if (tags->ti_Tag == TAG_MORE) {
            tags = (struct TagItem *)tags->ti_Data - 1;
            continue;
        }
        if (tags->ti_Tag == TAG_SKIP) {
            tags += tags->ti_Data;
            continue;
        }
        if (tags->ti_Tag == PPCELFLOADTAG_ELFNAME)
            name = (const char *)tags->ti_Data;
        else if (tags->ti_Tag == PPCELFLOADTAG_ELFADDRESS)
            address = (const UBYTE *)tags->ti_Data;
        else if (tags->ti_Tag == PPCELFLOADTAG_ELFLENGTH)
            length = tags->ti_Data;
        else if (tags->ti_Tag != TAG_IGNORE) {
            say("ppc.library: PPCLoadObjectTagList: tag ");
            say_number(tags->ti_Tag, 16);
            say(" is not supported\n");
            return 0;
        }
    }
    if (name)
        return P_LoadObject(name, base);
    if (!address || !length || !prepare(base))      /* the length is optional in the kit; we need it */
        return 0;
    return load_image(base, "object in memory", address, length);
}

/* -36 PPCUnLoadObject(object)(a0) */
static void P_UnLoadObject(REG(a0, struct PPCObject *object), REG(a6, struct PPCLibBase *base))
{
    struct ExecBase *SysBase = base->sysbase;

    if (!object || object->magic != OBJECT_MAGIC)
        return;
    object->magic = 0;
    lib_call(base->kernel, K_FREEVEC32, 0, 0, 0, (ULONG)object->image);
    FreeMem(object, sizeof(*object));
    base->objects--;
}

/* -42 PPCRunObject(object, argument)(a0/a1): runs the object's entry on the PowerPC and waits; the result
 * is what the entry returns. The argument is handed over in r3. */
static ULONG P_RunObject(REG(a0, struct PPCObject *object), REG(a1, APTR argument), REG(a6, struct PPCLibBase *base))
{
    struct PPCArgs pp;
    ULONG *z = (ULONG *)&pp, i, rc;

    if (!object || object->magic != OBJECT_MAGIC)
        return 0;
    for (i = 0; i < sizeof(pp) / 4; i++)
        z[i] = 0;
    pp.PP_Code = (APTR)object->entry;
    pp.PP_Regs[0] = (ULONG)argument;
    rc = lib_call(base->kernel, K_RUNPPC, 0, 0, (ULONG)&pp, 0);
    if (rc) {
        say("ppc.library: PPCRunObject: the kernel answered ");
        say_number(rc, 10);
        say("\n");
        return 0;
    }
    return pp.PP_Regs[0];
}

/* -48 PPCAllocMem(size, flags)(d0/d1), -60 PPCAllocVec: memory both processors can use, cache-line aligned */
static APTR P_AllocVec(REG(d0, ULONG size), REG(d1, ULONG flags), REG(a6, struct PPCLibBase *base))
{
    if (!prepare(base))
        return 0;
    return (APTR)lib_call(base->kernel, K_ALLOCVEC32, size, flags, 0, 0);
}

/* -54 PPCFreeMem(memory, size)(a1,d0), -66 PPCFreeVec(memory)(a1) */
static void P_FreeVec(REG(a1, APTR memory), REG(a6, struct PPCLibBase *base))
{
    if (memory && base->kernel)
        lib_call(base->kernel, K_FREEVEC32, 0, 0, 0, (ULONG)memory);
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
    base->dosbase = 0;
    base->kernel = 0;
    base->glue = 0;
    base->objects = 0;
    base->nsyms = 0;
    base->core = OpenLibrary((STRPTR)PPCCORE_NAME, 1);
    if (base->core) {
        the_base = base;
        return &base->lib;
    }
    FreeMem((UBYTE *)base - base->lib.lib_NegSize, base->lib.lib_NegSize + base->lib.lib_PosSize);
    return 0;
}

#define N(offset) (APTR)(unimpl_stubs + ((offset) - 30))      /* a 6-byte entry for each function */
static const APTR functions[] = {
    (APTR)L_Open, (APTR)L_Close, (APTR)L_Expunge, (APTR)L_Nothing,
    (APTR)P_LoadObject, (APTR)P_UnLoadObject, (APTR)P_RunObject,                    /* -30 -36 -42 */
    (APTR)P_AllocVec, (APTR)P_FreeVec, (APTR)P_AllocVec, (APTR)P_FreeVec,           /* -48 -54 -60 -66 */
    N(72), N(78), N(84), N(90), N(96), N(102), N(108), N(114), N(120), N(126), N(132),
    (APTR)P_GetAttrs,                                                               /* -138 */
    N(144), N(150), N(156), N(162), N(168), N(174), N(180), N(186), N(192), N(198),
    N(204), N(210), N(216), N(222), N(228), N(234), N(240), N(246), N(252), N(258),
    N(264), N(270), N(276), N(282), N(288), N(294), N(300), N(306), N(312), N(318),
    N(324), N(330), N(336), N(342), N(348), N(354), N(360), N(366), N(372), N(378),
    N(384), N(390), N(396), N(402),
    (APTR)P_LoadObjectTagList,                                                      /* -408 */
    N(414), N(420), N(426), N(432), N(438), N(444), N(450), N(456),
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
