/* SPDX-License-Identifier: LGPL-2.1-only
 * Copyright (C) 2026 SpeedUP PPC 1200 project
 *
 * ppc.library, 68k side: the PowerUP interface (function table of V46, doc/functions.md) on the shared
 * kernel, which it reaches through ppccore.library only. State (see doc/functions.md): PPCGetAttrs,
 * loading, running and unloading ELF objects, the four memory functions. Every other function reports
 * itself on the serial port and returns 0. The PowerPC side is src/glue_ppc.c, loaded on first use.
 * Version: 46.44 - software that tells this library from the Phase5 one goes by "46, revision 41 or more".
 */
#include <exec/types.h>
#include <exec/execbase.h>
#include <exec/memory.h>
#include <exec/resident.h>
#include <exec/libraries.h>
#include <exec/tasks.h>
#include <utility/tagitem.h>
#include <dos/dos.h>
#include <dos/dosextens.h>
#include <dos/dostags.h>
#include <workbench/startup.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <ppccore/ppccore.h>
#include <stddef.h>
#include "elfload.h"

#define REG(r, decl) register decl __asm(#r)

int ppclib_not_a_program(void)
{
    return -1;
}

#include "glue_elf.h"                       /* generated: src/glue_ppc.c as a relocatable ELF object */

#define LIB_VERSION  46
#define LIB_REVISION 44
static const char lib_name[] = "ppc.library";
static const char lib_id[] = "ppc.library 46.44 (29.12.2026) SpeedUP PPC 1200 project\r\n";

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

#define GLUE_SYMBOLS 320
#define OBJECT_MAGIC 0x50555045UL           /* 'PUPE' */
#define TASK_MAGIC   0x50555054UL           /* 'PUPT' */
#define PORT_MAGIC   0x50555050UL           /* 'PUPP' */
#define PLIST_MAGIC  0x5055504CUL           /* 'PUPL' */
#define PLIST_PORTS  32
#define TASK_BLOCK   288                    /* entry, eight arguments, saved registers for PPCFinishTask, stack size */
#define TASK_STACK   68                     /* index of the stack size asked for (bytes; 0: the kernel's) */
#define PPCTASKTAG_EXTUSERDATA    0x8002001BUL
#define PPCPORTLISTTAG_EXTENDEDSIGNALS 0x80026000UL
#define PPCPORTLISTTAG_RECEIVEDSIGNALS 0x80026001UL
#define MSG_MAGIC    0x5055504DUL           /* 'PUPM' */

/* tags of ppclib/tasks.h and ppclib/message.h */
#define PPCTASKTAG_ELFOBJECT      0x80020001UL
#define PPCTASKTAG_NAME           0x80020002UL
#define PPCTASKTAG_ARG1           0x80020003UL      /* ARG2 to ARG8 follow */
#define PPCTASKTAG_ERROR          0x8002000CUL
#define PPCTASKTAG_PRIORITY       0x8002000EUL
#define PPCTASKTAG_INPUTHANDLE    0x8002000FUL
#define PPCTASKTAG_OUTPUTHANDLE   0x80020010UL
#define PPCTASKTAG_ERRORHANDLE    0x80020011UL
#define PPCTASKTAG_MSGPORT        0x80020014UL
#define PPCTASKTAG_STARTUP_MSG    0x80020015UL
#define PPCTASKTAG_STARTUP_MSGDATA   0x80020016UL
#define PPCTASKTAG_STARTUP_MSGLENGTH 0x80020017UL
#define PPCTASKTAG_STARTUP_MSGID  0x80020018UL
#define PPCTASKTAG_WAITFINISH     0x80020031UL
#define PPCTASKTAG_BREAKSIGNAL    0x80020019UL      /* Ctrl-C/D/E/F of a waiting creator go on to the task */
#define PPCTASKINFOTAG_NAME       0x80021001UL
#define PPCTASKINFOTAG_PRIORITY   0x80021002UL
#define PPCTASKINFOTAG_STATE      0x80021005UL
#define PPCTASKINFOTAG_ALLTASK    0x80021007UL
#define PPCTASKINFOTAG_HOOK       0x80021008UL
#define PPCTASKINFOTAG_TASK       0x80021006UL
#define PPCTASKINFOTAG_ELFOBJECT  0x80021010UL
#define PPCTASKINFOTAG_MSGPORT    0x80021013UL
#define PPCTASKINFOTAG_STARTUP_MSG       0x80021014UL
#define PPCTASKINFOTAG_STARTUP_MSGDATA   0x80021015UL
#define PPCTASKINFOTAG_STARTUP_MSGLENGTH 0x80021016UL
#define PPCTASKINFOTAG_STARTUP_MSGID     0x80021017UL
#define PPCTASK_ERROR_MEMORY      1
#define PPCPORTTAG_NAME           0x80024000UL
#define PPCPORTTAG_ERROR          0x80024001UL
#define PPCPORTERROR_MEMORY       1
#define PPCPORTERROR_PORTEXISTS   3
#define PPCPORTERROR_NOTFOUND     4
#define PPCMSGTAG_DATA            0x80025000UL
#define PPCMSGTAG_DATALENGTH      0x80025001UL
#define PPCMSGTAG_MSGID           0x80025002UL
#define PPCMSGTAG_MSGTYPE         0x80025003UL
#define NP_TAGS         48                  /* room for the process tags of one PPCCreateTask */
#define BREAK_SIGNALS   (SIGBREAKF_CTRL_C | SIGBREAKF_CTRL_D | SIGBREAKF_CTRL_E | SIGBREAKF_CTRL_F)
#ifndef PPCTASKTAG_STACKSIZE
#define PPCTASKTAG_STACKSIZE      0x8002000DUL
#endif
#ifndef PPCTASKINFOTAG_STACKSIZE
#define PPCTASKINFOTAG_STACKSIZE  0x80021004UL
#endif

struct PPCObject {                          /* what PPCLoadObject returns */
    ULONG magic;
    APTR image;
    ULONG size;
    ULONG entry;
    char name[64];                          /* the file it came from: the default name of its tasks */
};

/* Ports and messages are exec ports and messages with our fields behind them; every operation on them
 * runs on the 68k (a PowerPC task comes over through its 68k process), so no list is shared between the
 * processors. */
struct PPCPortObj {
    struct MinNode node;                    /* in the library's list while the port has a name */
    ULONG magic;
    struct MsgPort *mp;
    ULONG obtained;
    char name[32];
};

struct PPCPortList {                        /* several ports and a signal mask to wait for at once */
    ULONG magic;
    ULONG ext, received, count;
    struct PPCPortObj *ports[PLIST_PORTS];
};

struct PPCMsgObj {
    struct Message msg;                     /* the reply port is the port it was created for */
    ULONG magic;
    APTR data;
    ULONG length;
    ULONG id;
};

struct PPCTask {                            /* what PPCCreateTask returns */
    struct Message start;                   /* handed to the task's 68k process, replied to a waiting creator */
    struct Message ready;                   /* replied to the creator once the task's port exists */
    struct MinNode node;
    ULONG magic;
    struct PPCObject *object;
    struct Process *proc;                   /* the 68k process all 68k work of the task runs in */
    ULONG *block;                           /* entry and the eight arguments, for the PowerPC side */
    struct PPCPortObj *port;
    struct PPCMsgObj *startup;
    ULONG result;
    ULONG extuser;
    ULONG stack;                            /* PowerPC stack the kernel gives by the 68k stack size */
    UBYTE want_port, done, waiting;
    BYTE pri;
    char name[15 + 64];                     /* "PPC:MsgHandler " and the task's name */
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
    ULONG handlers;                         /* 68k processes of tasks that still run our code */
    ULONG task_entry;                       /* PowerPC side: start of a task */
    struct MinList tasks;
    struct MinList ports;                   /* the ports that have a name */
    UWORD nsyms;
    struct {
        const char *name;
        ULONG addr;
    } syms[GLUE_SYMBOLS];                   /* what the PowerPC side offers to loaded programs */
    struct ElfPatch *patch;                 /* dos.library's LoadSeg functions go through this while we are there */
    ULONG elfsegs;                          /* segment lists handed out for ELF programs, not yet unloaded */
    ULONG in_patch;                         /* callers inside our LoadSeg code right now */
};

static struct PPCLibBase *the_base;         /* for the function the PowerPC side calls back */

/* ULONG lib_call(base, offset, d0, d1, a0, a1): a library function with these registers */
ULONG lib_call(APTR base, LONG offset, ULONG d0, ULONG d1, ULONG a0, ULONG a1);
void raw_putc(struct ExecBase *sysbase, ULONG ch);
ULONG call_hook(APTR hook, APTR object, APTR message);      /* h_Entry with a0 hook, a2 object, a1 message */
ULONG call_dos(APTR function, ULONG d1, ULONG d2, APTR dosbase);    /* a dos.library function by address */
extern const UBYTE unimpl_stubs[];
__asm(".text\n.even\n_lib_call:\n\tmovem.l d2/a6,-(sp)\n\tmove.l 12(sp),a6\n\tmove.l 16(sp),d2\n\tmove.l 20(sp),d0\n"
      "\tmove.l 24(sp),d1\n\tmove.l 28(sp),a0\n\tmove.l 32(sp),a1\n\tjsr 0(a6,d2.l)\n\tmovem.l (sp)+,d2/a6\n\trts\n"
      "_call_hook:\n\tmovem.l a2/a6,-(sp)\n\tmove.l 12(sp),a0\n\tmove.l 16(sp),a2\n\tmove.l 20(sp),a1\n\tmove.l 8(a0),a6\n"
      "\tjsr (a6)\n\tmovem.l (sp)+,a2/a6\n\trts\n"
      "_call_dos:\n\tmovem.l d2/a6,-(sp)\n\tmove.l 12(sp),a0\n\tmove.l 16(sp),d1\n\tmove.l 20(sp),d2\n\tmove.l 24(sp),a6\n"
      "\tjsr (a0)\n\tmovem.l (sp)+,d2/a6\n\trts\n"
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

static void elf_patch_remove(struct PPCLibBase *base);

static BPTR L_Expunge(REG(a6, struct PPCLibBase *base))
{
    struct ExecBase *SysBase = base->sysbase;
    BPTR segments;

    if (base->lib.lib_OpenCnt) {
        base->lib.lib_Flags |= LIBF_DELEXP;
        return 0;
    }
    while (!base->handlers && base->tasks.mlh_Head->mln_Succ) {     /* ended tasks nobody deleted */
        struct PPCTask *old = (struct PPCTask *)((UBYTE *)base->tasks.mlh_Head - offsetof(struct PPCTask, node));

        if (!old->done)
            break;
        Remove((struct Node *)&old->node);
        old->magic = 0;
        if (old->block)
            lib_call(base->kernel, K_FREEVEC32, 0, 0, 0, (ULONG)old->block);
        FreeMem(old, sizeof(*old));
    }
    if (base->objects || base->handlers || base->tasks.mlh_Head->mln_Succ || base->elfsegs || base->in_patch) {
        base->lib.lib_Flags |= LIBF_DELEXP;     /* our code is in use */
        return 0;
    }
    elf_patch_remove(base);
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

static void say_missing(void *ctx, const char *name)
{
    say("ppc.library: missing: ");
    say(name);
    say("\n");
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

static ULONG P_Service(REG(d0, ULONG op), REG(d1, ULONG a), REG(d2, ULONG b), REG(d3, ULONG c), REG(d4, ULONG d),
                       REG(d5, ULONG e));

static ULONG P_GetAttrs(REG(a0, struct TagItem *tags), REG(a6, struct PPCLibBase *base));
/* kernel table, dos.library and our PowerPC side: on first use, not in the library's start (that runs
 * on the small stack of the system's library loader) */
static int prepare(struct PPCLibBase *base)
{
    struct ExecBase *SysBase = base->sysbase;
    struct elf_ops ops = { base, tmp_alloc, tmp_free, image_alloc, no_symbol, glue_define, 0, 0 };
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
    var = (ULONG *)glue_symbol(base, "PPCService68k");
    if (var)
        *var = (ULONG)P_Service;
    base->task_entry = glue_symbol(base, "PPCTaskEntry");
    lib_call(base->kernel, K_SETCACHE68K, CACHE_ICACHEINV, obj.size, (ULONG)obj.image, 0);
    base->glue = obj.image;
    return 1;
}

static struct PPCObject *load_image(struct PPCLibBase *base, const char *what, const UBYTE *file, ULONG length)
{
    struct ExecBase *SysBase = base->sysbase;
    struct elf_ops ops = { base, tmp_alloc, tmp_free, image_alloc, glue_symbol, 0, 0, say_missing };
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
    for (rc = 0; rc < (int)sizeof(object->name) - 1 && what[rc]; rc++)
        object->name[rc] = what[rc];
    object->name[rc] = 0;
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

/* ---- ports and messages ---- */

static struct TagItem *next_tag(struct TagItem **tags)
{
    struct TagItem *t = *tags;

    for (; t; t++) {
        if (t->ti_Tag == TAG_END)
            break;
        if (t->ti_Tag == TAG_MORE) {
            t = (struct TagItem *)t->ti_Data - 1;
            continue;
        }
        if (t->ti_Tag == TAG_SKIP) {
            t += t->ti_Data;
            continue;
        }
        if (t->ti_Tag == TAG_IGNORE)
            continue;
        *tags = t + 1;
        return t;
    }
    *tags = 0;
    return 0;
}

static ULONG tag_value(struct TagItem *tags, ULONG tag, ULONG otherwise)
{
    struct TagItem *t;

    while ((t = next_tag(&tags)))
        if (t->ti_Tag == tag)
            return t->ti_Data;
    return otherwise;
}

static struct PPCPortObj *find_port(struct PPCLibBase *base, const char *name)
{
    struct PPCPortObj *port;

    for (port = (struct PPCPortObj *)base->ports.mlh_Head; port->node.mln_Succ;
         port = (struct PPCPortObj *)port->node.mln_Succ)
        if (same_name(port->name, name))
            return port;
    return 0;
}

static struct PPCPortObj *port_create(struct PPCLibBase *base, struct TagItem *tags)
{
    struct ExecBase *SysBase = base->sysbase;
    const char *name = (const char *)tag_value(tags, PPCPORTTAG_NAME, 0);
    ULONG *error = (ULONG *)tag_value(tags, PPCPORTTAG_ERROR, 0), code = PPCPORTERROR_MEMORY, i;
    struct PPCPortObj *port = AllocMem(sizeof(*port), MEMF_PUBLIC | MEMF_CLEAR);

    if (port && (port->mp = CreateMsgPort())) {
        port->magic = PORT_MAGIC;
        code = 0;
        if (name) {
            for (i = 0; i < sizeof(port->name) - 1 && name[i]; i++)
                port->name[i] = name[i];
            Forbid();
            if (find_port(base, port->name))
                code = PPCPORTERROR_PORTEXISTS;
            else
                AddTail((struct List *)&base->ports, (struct Node *)&port->node);
            Permit();
        }
    }
    if (code && port) {
        if (port->mp)
            DeleteMsgPort(port->mp);
        FreeMem(port, sizeof(*port));
        port = 0;
    }
    if (error)
        *error = code;
    return port;
}

/* FALSE while somebody else has obtained it. To be called by the task that created the port. */
static ULONG port_delete(struct PPCLibBase *base, struct PPCPortObj *port)
{
    struct ExecBase *SysBase = base->sysbase;

    if (!port || port->magic != PORT_MAGIC)
        return 0;
    Forbid();
    if (port->obtained) {
        Permit();
        return 0;
    }
    port->magic = 0;
    if (port->name[0])
        Remove((struct Node *)&port->node);
    Permit();
    DeleteMsgPort(port->mp);
    FreeMem(port, sizeof(*port));
    return 1;
}

static struct PPCPortObj *port_obtain(struct PPCLibBase *base, struct TagItem *tags)
{
    struct ExecBase *SysBase = base->sysbase;
    const char *name = (const char *)tag_value(tags, PPCPORTTAG_NAME, 0);
    ULONG *error = (ULONG *)tag_value(tags, PPCPORTTAG_ERROR, 0);
    struct PPCPortObj *port = 0;

    if (name) {
        Forbid();
        port = find_port(base, name);
        if (port)
            port->obtained++;
        Permit();
    }
    if (error)
        *error = port ? 0 : PPCPORTERROR_NOTFOUND;
    return port;
}

static ULONG port_release(struct PPCLibBase *base, struct PPCPortObj *port)
{
    struct ExecBase *SysBase = base->sysbase;
    ULONG ok = 0;

    Forbid();
    if (port && port->magic == PORT_MAGIC && port->obtained) {
        port->obtained--;
        ok = 1;
    }
    Permit();
    return ok;
}

static struct PPCMsgObj *msg_create(struct PPCLibBase *base, struct PPCPortObj *port, ULONG length)
{
    struct ExecBase *SysBase = base->sysbase;
    struct PPCMsgObj *msg;

    if (!port || port->magic != PORT_MAGIC)
        return 0;
    msg = AllocMem(sizeof(*msg), MEMF_PUBLIC | MEMF_CLEAR);
    if (msg) {
        msg->magic = MSG_MAGIC;
        msg->msg.mn_Node.ln_Type = NT_FREEMSG;              /* as on the Phase5 library (measured): free until sent */
        msg->msg.mn_ReplyPort = port->mp;
        msg->msg.mn_Length = sizeof(*msg);
    }
    return msg;
}

static void msg_delete(struct PPCLibBase *base, struct PPCMsgObj *msg)
{
    struct ExecBase *SysBase = base->sysbase;

    if (msg && msg->magic == MSG_MAGIC) {
        msg->magic = 0;
        FreeMem(msg, sizeof(*msg));
    }
}

static ULONG msg_send(struct PPCLibBase *base, struct PPCPortObj *port, struct PPCMsgObj *msg, APTR data,
                      ULONG length, ULONG id)
{
    struct ExecBase *SysBase = base->sysbase;

    if (!port || port->magic != PORT_MAGIC || !msg || msg->magic != MSG_MAGIC)
        return 0;
    msg->data = data;
    msg->length = length;
    msg->id = id;
    PutMsg(port->mp, &msg->msg);
    return 1;
}

static ULONG msg_attr(struct PPCMsgObj *msg, ULONG attr)
{
    if (!msg || msg->magic != MSG_MAGIC)
        return 0;
    switch (attr) {
    case PPCMSGTAG_DATA:       return (ULONG)msg->data;
    case PPCMSGTAG_DATALENGTH: return msg->length;
    case PPCMSGTAG_MSGID:      return msg->id;
    case PPCMSGTAG_MSGTYPE:    return msg->msg.mn_Node.ln_Type;     /* NT_MESSAGE, NT_REPLYMSG, NT_FREEMSG */
    }
    return 0;
}

/* -270 PPCCreatePort(tags)(a0) */
static struct PPCPortObj *P_CreatePort(REG(a0, struct TagItem *tags), REG(a6, struct PPCLibBase *base))
{
    return port_create(base, tags);
}

/* -276 PPCDeletePort(port)(a0) */
static ULONG P_DeletePort(REG(a0, struct PPCPortObj *port), REG(a6, struct PPCLibBase *base))
{
    return port_delete(base, port);
}

/* -282 PPCObtainPort(tags)(a0) */
static struct PPCPortObj *P_ObtainPort(REG(a0, struct TagItem *tags), REG(a6, struct PPCLibBase *base))
{
    return port_obtain(base, tags);
}

/* -288 PPCReleasePort(port)(a0) */
static ULONG P_ReleasePort(REG(a0, struct PPCPortObj *port), REG(a6, struct PPCLibBase *base))
{
    return port_release(base, port);
}

/* -294 PPCCreateMessage(port, length)(a0,d0) */
static struct PPCMsgObj *P_CreateMessage(REG(a0, struct PPCPortObj *port), REG(d0, ULONG length),
                                         REG(a6, struct PPCLibBase *base))
{
    return msg_create(base, port, length);
}

/* -300 PPCDeleteMessage(message)(a0) */
static void P_DeleteMessage(REG(a0, struct PPCMsgObj *msg), REG(a6, struct PPCLibBase *base))
{
    msg_delete(base, msg);
}

/* -306 PPCGetMessageAttr(message, attribute)(a0,d0) */
static ULONG P_GetMessageAttr(REG(a0, struct PPCMsgObj *msg), REG(d0, ULONG attr))
{
    return msg_attr(msg, attr);
}

/* -312 PPCGetMessage(port)(a0) */
static struct PPCMsgObj *P_GetMessage(REG(a0, struct PPCPortObj *port), REG(a6, struct PPCLibBase *base))
{
    struct ExecBase *SysBase = base->sysbase;

    return port && port->magic == PORT_MAGIC ? (struct PPCMsgObj *)GetMsg(port->mp) : 0;
}

/* -324 PPCReplyMessage(message)(a0) */
static ULONG P_ReplyMessage(REG(a0, struct PPCMsgObj *msg), REG(a6, struct PPCLibBase *base))
{
    struct ExecBase *SysBase = base->sysbase;

    if (!msg || msg->magic != MSG_MAGIC)
        return 0;
    ReplyMsg(&msg->msg);
    return 1;
}

/* -330 PPCSendMessage(port, message, data, length, id)(a0/a1/a2,d0/d1) */
static ULONG P_SendMessage(REG(a0, struct PPCPortObj *port), REG(a1, struct PPCMsgObj *msg), REG(a2, APTR data),
                           REG(d0, ULONG length), REG(d1, ULONG id), REG(a6, struct PPCLibBase *base))
{
    return msg_send(base, port, msg, data, length, id);
}

/* -336 PPCWaitPort(port)(a0): by the task that created the port */
static struct PPCMsgObj *P_WaitPort(REG(a0, struct PPCPortObj *port), REG(a6, struct PPCLibBase *base))
{
    struct ExecBase *SysBase = base->sysbase;

    return port && port->magic == PORT_MAGIC ? (struct PPCMsgObj *)WaitPort(port->mp) : 0;
}

/* ---- port lists ---- */

static struct PPCPortList *plist_create(struct PPCLibBase *base, struct PPCPortObj **ports, ULONG ext)
{
    struct ExecBase *SysBase = base->sysbase;
    struct PPCPortList *pl = AllocMem(sizeof(*pl), MEMF_PUBLIC | MEMF_CLEAR);

    if (!pl)
        return 0;
    pl->magic = PLIST_MAGIC;
    pl->ext = ext;
    for (; ports && *ports && pl->count < PLIST_PORTS; ports++)
        if ((*ports)->magic == PORT_MAGIC)
            pl->ports[pl->count++] = *ports;
    return pl;
}

static ULONG plist_delete(struct PPCLibBase *base, struct PPCPortList *pl)
{
    struct ExecBase *SysBase = base->sysbase;

    if (!pl || pl->magic != PLIST_MAGIC)
        return 0;
    pl->magic = 0;
    FreeMem(pl, sizeof(*pl));
    return 1;
}

static ULONG plist_add(struct PPCPortList *pl, struct PPCPortObj *port)
{
    if (!pl || pl->magic != PLIST_MAGIC || !port || port->magic != PORT_MAGIC || pl->count >= PLIST_PORTS)
        return 0;
    pl->ports[pl->count++] = port;
    return 1;
}

static void plist_rem(struct PPCPortList *pl, struct PPCPortObj *port)
{
    ULONG i;

    if (!pl || pl->magic != PLIST_MAGIC)
        return;
    for (i = 0; i < pl->count; i++)
        if (pl->ports[i] == port) {
            for (; i + 1 < pl->count; i++)
                pl->ports[i] = pl->ports[i + 1];
            pl->count--;
            return;
        }
}

static struct PPCPortObj *plist_ready(struct PPCPortList *pl)
{
    ULONG i;

    for (i = 0; i < pl->count; i++)
        if (pl->ports[i]->magic == PORT_MAGIC && pl->ports[i]->mp->mp_MsgList.lh_Head->ln_Succ)
            return pl->ports[i];
    return 0;
}

/* The first port with a message, or NULL when a signal of the extended mask came instead. The ports are
 * looked at before and after waiting: a port's signal may have been taken already. To be called by the
 * task that created the ports. */
static struct PPCPortObj *plist_wait(struct PPCLibBase *base, struct PPCPortList *pl)
{
    struct ExecBase *SysBase = base->sysbase;
    struct PPCPortObj *port;
    ULONG mask, i;

    if (!pl || pl->magic != PLIST_MAGIC)
        return 0;
    if ((port = plist_ready(pl))) {
        pl->received = SetSignal(0, pl->ext) & pl->ext;
        return port;
    }
    for (;;) {
        mask = pl->ext;
        for (i = 0; i < pl->count; i++)
            mask |= 1UL << pl->ports[i]->mp->mp_SigBit;
        pl->received = Wait(mask);
        if ((port = plist_ready(pl)) || (pl->received & pl->ext))
            return port;
    }
}

static ULONG plist_get(struct PPCPortList *pl, ULONG attr)
{
    if (!pl || pl->magic != PLIST_MAGIC)
        return 0;
    return attr == PPCPORTLISTTAG_EXTENDEDSIGNALS ? pl->ext : attr == PPCPORTLISTTAG_RECEIVEDSIGNALS ? pl->received : 0;
}

static void plist_set(struct PPCPortList *pl, ULONG attr, ULONG value)
{
    if (pl && pl->magic == PLIST_MAGIC && attr == PPCPORTLISTTAG_EXTENDEDSIGNALS)
        pl->ext = value;
}

/* -366 PPCCreatePortList(ports, signals)(a0,d0) */
static struct PPCPortList *P_CreatePortList(REG(a0, struct PPCPortObj **ports), REG(d0, ULONG ext), REG(a6, struct PPCLibBase *base))
{
    return plist_create(base, ports, ext);
}

/* -372 PPCDeletePortList(list)(a0) */
static ULONG P_DeletePortList(REG(a0, struct PPCPortList *pl), REG(a6, struct PPCLibBase *base))
{
    return plist_delete(base, pl);
}

/* -378 PPCAddPortList(list, port)(a0/a1) */
static ULONG P_AddPortList(REG(a0, struct PPCPortList *pl), REG(a1, struct PPCPortObj *port))
{
    return plist_add(pl, port);
}

/* -384 PPCRemPortList(list, port)(a0/a1) */
static void P_RemPortList(REG(a0, struct PPCPortList *pl), REG(a1, struct PPCPortObj *port))
{
    plist_rem(pl, port);
}

/* -390 PPCWaitPortList(list)(a0) */
static struct PPCPortObj *P_WaitPortList(REG(a0, struct PPCPortList *pl), REG(a1, struct PPCPortList *other),
                                         REG(a6, struct PPCLibBase *base))
{
    /* the published pragma file has the list in a0, the fd file in a1: take the one that is a list */
    if ((!pl || (((ULONG)pl & 1) == 0 && pl->magic != PLIST_MAGIC)) && other && ((ULONG)other & 1) == 0 &&
        other->magic == PLIST_MAGIC)
        pl = other;
    return plist_wait(base, pl);
}

/* -396 PPCGetPortListAttr(list, attribute)(a0,d0) */
static ULONG P_GetPortListAttr(REG(a0, struct PPCPortList *pl), REG(d0, ULONG attr))
{
    return plist_get(pl, attr);
}

/* -402 PPCSetPortListAttr(list, attribute, value)(a0,d0,d1) */
static void P_SetPortListAttr(REG(a0, struct PPCPortList *pl), REG(d0, ULONG attr), REG(d1, ULONG value))
{
    plist_set(pl, attr, value);
}

/* ---- tasks ---- */

static void task_free(struct PPCLibBase *base, struct PPCTask *task)
{
    struct ExecBase *SysBase = base->sysbase;

    Forbid();
    task->magic = 0;
    if (task->node.mln_Succ)
        Remove((struct Node *)&task->node);
    Permit();
    if (task->block)
        lib_call(base->kernel, K_FREEVEC32, 0, 0, 0, (ULONG)task->block);
    FreeMem(task, sizeof(*task));
}

/* The 68k process of a PowerPC task ("PPC:MsgHandler <name>"): it starts the task on the PowerPC and
 * stays in the kernel until the task ends; every 68k call the task makes runs here. */
static void task_handler(void)
{
    struct PPCLibBase *base = the_base;
    struct ExecBase *SysBase = base->sysbase;
    struct Process *me = (struct Process *)FindTask(0);
    struct PPCTask *task;
    struct PPCArgs pp;
    ULONG *z = (ULONG *)&pp, i, rc;

    WaitPort(&me->pr_MsgPort);
    task = (struct PPCTask *)GetMsg(&me->pr_MsgPort);
    if (task->want_port)
        task->port = port_create(base, 0);
    ReplyMsg(&task->ready);                 /* PPCCreateTask returns now: the port can be asked for at once */
    for (i = 0; i < sizeof(pp) / 4; i++)
        z[i] = 0;
    pp.PP_Code = (APTR)base->task_entry;
    pp.PP_Regs[0] = (ULONG)task->block;
    rc = lib_call(base->kernel, K_RUNPPC, 0, 0, (ULONG)&pp, 0);
    if (rc) {
        say("ppc.library: task ");
        say(task->name);
        say(": the kernel answered ");
        say_number(rc, 10);
        say("\n");
    } else
        task->result = pp.PP_Regs[0];
    if (task->port && port_delete(base, task->port))
        task->port = 0;
    if (task->startup)
        ReplyMsg(&task->startup->msg);      /* tells the creator that the task is gone */
    Forbid();                               /* until this process has left our code for good */
    task->done = 1;
    task->proc = 0;
    base->handlers--;
    if (task->start.mn_ReplyPort)
        ReplyMsg(&task->start);
}

/* one process tag, each tag only once: the first value stays */
static void np_add(struct TagItem *np, ULONG *n, ULONG tag, ULONG data)
{
    ULONG i;

    for (i = 0; i < *n; i++)
        if (np[i].ti_Tag == tag)
            return;
    if (*n < NP_TAGS - 1) {
        np[*n].ti_Tag = tag;
        np[(*n)++].ti_Data = data;
    }
}

static ULONG task_create(struct PPCLibBase *base, struct PPCObject *object, struct TagItem *tags)
{
    struct ExecBase *SysBase = base->sysbase;
    struct Library *DOSBase;
    struct TagItem np[NP_TAGS], *scan = tags, *t;
    static const char prefix[] = "PPC:MsgHandler ";
    const char *name = object ? object->name : "";
    ULONG *error = 0, wait = 0, result = 0, i, n = 0, stack = 16384, breaks = 0;
    struct MsgPort *done = 0;
    struct PPCTask *task;
    LONG pri = 0;

    if (!object || object->magic != OBJECT_MAGIC || !prepare(base) || !base->task_entry)
        return 0;
    DOSBase = base->dosbase;
    task = AllocMem(sizeof(*task), MEMF_PUBLIC | MEMF_CLEAR);
    if (task)
        task->block = (ULONG *)lib_call(base->kernel, K_ALLOCVEC32, TASK_BLOCK, MEMF_PUBLIC | MEMF_CLEAR, 0, 0);
    np_add(np, &n, NP_Entry, (ULONG)task_handler);
    while ((t = next_tag(&scan))) {
        if (t->ti_Tag >= PPCTASKTAG_ARG1 && t->ti_Tag < PPCTASKTAG_ARG1 + 8) {
            if (task && task->block)
                task->block[1 + t->ti_Tag - PPCTASKTAG_ARG1] = t->ti_Data;
        } else switch (t->ti_Tag) {
        case PPCTASKTAG_NAME:         if (t->ti_Data) name = (const char *)t->ti_Data; break;
        case PPCTASKTAG_ERROR:        error = (ULONG *)t->ti_Data; break;
        case PPCTASKTAG_PRIORITY:     pri = (LONG)t->ti_Data; break;
        case PPCTASKTAG_WAITFINISH:   wait = t->ti_Data; break;
        case PPCTASKTAG_STACKSIZE:    if (task && task->block) task->block[TASK_STACK] = (t->ti_Data + 127) & ~127UL; break;
        case PPCTASKTAG_BREAKSIGNAL:  breaks = t->ti_Data ? BREAK_SIGNALS : 0; break;
        case NP_StackSize:            if (t->ti_Data > stack) stack = t->ti_Data; break;
        case PPCTASKTAG_MSGPORT:      if (task) task->want_port = t->ti_Data != 0; break;
        case PPCTASKTAG_STARTUP_MSG:  if (task) task->startup = (struct PPCMsgObj *)t->ti_Data; break;
        /* the caller's handles stay the caller's: not closed when the process ends */
        case PPCTASKTAG_INPUTHANDLE:  np_add(np, &n, NP_Input, t->ti_Data);
                                      np_add(np, &n, NP_CloseInput, FALSE); break;
        case PPCTASKTAG_OUTPUTHANDLE: np_add(np, &n, NP_Output, t->ti_Data);
                                      np_add(np, &n, NP_CloseOutput, FALSE); break;
        case PPCTASKTAG_ERRORHANDLE:  np_add(np, &n, NP_Error, t->ti_Data);
                                      np_add(np, &n, NP_CloseError, FALSE); break;
        }
    }
    done = CreateMsgPort();
    if (!task || !task->block || !done) {
        if (task)
            task_free(base, task);
        if (done)
            DeleteMsgPort(done);
        if (error)
            *error = PPCTASK_ERROR_MEMORY;
        return 0;
    }
    if (task->startup && task->startup->magic == MSG_MAGIC) {
        task->startup->data = (APTR)tag_value(tags, PPCTASKTAG_STARTUP_MSGDATA, 0);
        task->startup->length = tag_value(tags, PPCTASKTAG_STARTUP_MSGLENGTH, 0);
        task->startup->id = tag_value(tags, PPCTASKTAG_STARTUP_MSGID, 0);
    } else
        task->startup = 0;
    task->magic = TASK_MAGIC;
    task->object = object;
    task->pri = (BYTE)pri;
    task->block[0] = object->entry;
    task->start.mn_Node.ln_Type = NT_MESSAGE;
    task->start.mn_Length = sizeof(*task);
    task->start.mn_ReplyPort = wait ? done : 0;
    task->ready.mn_Node.ln_Type = NT_MESSAGE;
    task->ready.mn_Length = sizeof(task->ready);
    task->ready.mn_ReplyPort = done;
    for (i = 0; prefix[i]; i++)
        task->name[i] = prefix[i];
    for (; i < sizeof(task->name) - 1 && *name; i++)
        task->name[i] = *name++;
    np_add(np, &n, NP_Name, (ULONG)task->name);
    np_add(np, &n, NP_Priority, (ULONG)pri);
    np_add(np, &n, NP_StackSize, stack);
    /* the kernel sizes the PowerPC stack by the 68k one, 512 KiB at least: more is asked for on the PowerPC side */
    task->stack = (stack | 0x80000) & ~127UL;
    if (task->block[TASK_STACK] <= task->stack)
        task->block[TASK_STACK] = 0;
    scan = tags;                            /* further process tags of the caller, each once; the code stays ours */
    while ((t = next_tag(&scan)))
        if (t->ti_Tag > NP_Dummy && t->ti_Tag <= NP_Dummy + 64 && t->ti_Tag != NP_Seglist &&
            t->ti_Tag != NP_FreeSeglist)
            np_add(np, &n, t->ti_Tag, t->ti_Data);
    np[n].ti_Tag = TAG_END;
    np[n].ti_Data = 0;
    Forbid();
    AddTail((struct List *)&base->tasks, (struct Node *)&task->node);
    base->handlers++;
    task->proc = CreateNewProc(np);
    if (!task->proc)
        base->handlers--;
    Permit();
    if (!task->proc) {
        task_free(base, task);
        if (done)
            DeleteMsgPort(done);
        if (error)
            *error = PPCTASK_ERROR_MEMORY;
        return 0;
    }
    PutMsg(&task->proc->pr_MsgPort, &task->start);
    if (error)
        *error = 0;
    WaitPort(done);                         /* the task's 68k process is set up */
    GetMsg(done);
    if (!wait) {
        DeleteMsgPort(done);
        return (ULONG)task;
    }
    while (!GetMsg(done)) {
        ULONG got = Wait((1UL << done->mp_SigBit) | breaks);

        if (got & breaks) {                 /* the creator's break goes on to the task */
            Forbid();
            if (task->proc)
                Signal((struct Task *)task->proc, got & breaks);
            Permit();
        }
    }
    DeleteMsgPort(done);
    result = task->result;
    task_free(base, task);
    return result;
}

static struct PPCTask *task_find(struct PPCLibBase *base, const char *name)
{
    struct ExecBase *SysBase = base->sysbase;
    struct Task *me = FindTask(0);
    struct PPCTask *task, *found = 0;

    Forbid();
    for (task = (struct PPCTask *)((UBYTE *)base->tasks.mlh_Head - offsetof(struct PPCTask, node));
         task->node.mln_Succ;
         task = (struct PPCTask *)((UBYTE *)task->node.mln_Succ - offsetof(struct PPCTask, node)))
        if (!task->done && (name ? same_name(task->name + 15, name) : (struct Task *)task->proc == me)) {
            found = task;
            break;
        }
    Permit();
    return found;
}

/* the value for the first tag it knows; takes the tags of PPCGetTaskAttrs and those of PPCCreateTask */
static ULONG task_attr(struct PPCLibBase *base, struct PPCTask *task, struct TagItem *tags)
{
    struct TagItem *t;

    struct ExecBase *SysBase = base->sysbase;
    struct TagItem *scan = tags;
    APTR hook = (APTR)tag_value(tags, PPCTASKINFOTAG_HOOK, 0);

    if (hook && tag_value(tags, PPCTASKINFOTAG_ALLTASK, 0)) {       /* the hook once for every task */
        struct PPCTask *each;

        Forbid();
        for (each = (struct PPCTask *)((UBYTE *)base->tasks.mlh_Head - offsetof(struct PPCTask, node));
             each->node.mln_Succ;
             each = (struct PPCTask *)((UBYTE *)each->node.mln_Succ - offsetof(struct PPCTask, node)))
            if (!each->done)
                call_hook(hook, each, 0);
        Permit();
        return 1;
    }
    tags = scan;
    while ((t = next_tag(&tags))) {
        if (t->ti_Tag == PPCTASKINFOTAG_TASK) {
            task = (struct PPCTask *)t->ti_Data;
            continue;
        }
        if (!task || task->magic != TASK_MAGIC)
            return 0;
        switch (t->ti_Tag) {
        case PPCTASKINFOTAG_NAME: case PPCTASKTAG_NAME:               return (ULONG)(task->name + 15);
        case PPCTASKTAG_EXTUSERDATA:                                  return task->extuser;
        case PPCTASKTAG_STACKSIZE: case PPCTASKINFOTAG_STACKSIZE:     /* the kernel gives every task 512 KiB at least */
            return task->block[TASK_STACK] ? task->block[TASK_STACK] : task->stack;
        case PPCTASKINFOTAG_PRIORITY:                                 return (ULONG)(LONG)task->pri;
        case PPCTASKINFOTAG_STATE:                                    return task->done ? TS_REMOVED : task->waiting ? TS_WAIT : TS_READY;
        case PPCTASKINFOTAG_ELFOBJECT: case PPCTASKTAG_ELFOBJECT:     return (ULONG)task->object;
        case PPCTASKINFOTAG_MSGPORT: case PPCTASKTAG_MSGPORT:         return (ULONG)task->port;
        case PPCTASKINFOTAG_STARTUP_MSG: case PPCTASKTAG_STARTUP_MSG: return (ULONG)task->startup;
        case PPCTASKINFOTAG_STARTUP_MSGDATA: case PPCTASKTAG_STARTUP_MSGDATA:
            return task->startup ? (ULONG)task->startup->data : 0;
        case PPCTASKINFOTAG_STARTUP_MSGLENGTH: case PPCTASKTAG_STARTUP_MSGLENGTH:
            return task->startup ? task->startup->length : 0;
        case PPCTASKINFOTAG_STARTUP_MSGID: case PPCTASKTAG_STARTUP_MSGID:
            return task->startup ? task->startup->id : 0;
        }
        if (t->ti_Tag >= PPCTASKTAG_ARG1 && t->ti_Tag < PPCTASKTAG_ARG1 + 8)
            return task->block[1 + t->ti_Tag - PPCTASKTAG_ARG1];
    }
    return 0;
}

/* -42 PPCRunObject(object, argument)(a0/a1): the object as a task, waited for; the result is what its
 * entry returns. The argument is handed over in r3. */
static ULONG P_RunObject(REG(a0, struct PPCObject *object), REG(a1, APTR argument), REG(a6, struct PPCLibBase *base))
{
    struct TagItem tags[3];

    tags[0].ti_Tag = PPCTASKTAG_ARG1;       tags[0].ti_Data = (ULONG)argument;
    tags[1].ti_Tag = PPCTASKTAG_WAITFINISH; tags[1].ti_Data = TRUE;
    tags[2].ti_Tag = TAG_END;
    return task_create(base, object, tags);
}

/* -84 PPCCreateTask(object, tags)(a0/a1) */
static ULONG P_CreateTask(REG(a0, struct PPCObject *object), REG(a1, struct TagItem *tags), REG(a6, struct PPCLibBase *base))
{
    return task_create(base, object, tags);
}

/* -90 PPCDeleteTask(task)(a0): frees a task that has ended. A running task is not removed (FALSE). */
static ULONG P_DeleteTask(REG(a0, struct PPCTask *task), REG(a6, struct PPCLibBase *base))
{
    if (!task || task->magic != TASK_MAGIC)
        return 0;
    if (!task->done) {
        say("ppc.library: PPCDeleteTask: the task still runs; removing a running task is not implemented\n");
        return 0;
    }
    task_free(base, task);
    return 1;
}

/* -96 PPCSignalTask(task, signals)(a0,d0): the task's signals are those of its 68k process */
static void P_SignalTask(REG(a0, struct PPCTask *task), REG(d0, ULONG signals), REG(a6, struct PPCLibBase *base))
{
    struct ExecBase *SysBase = base->sysbase;

    Forbid();
    if (task && task->magic == TASK_MAGIC && task->proc)
        Signal((struct Task *)task->proc, signals);
    Permit();
}

/* -102 PPCFindTask(name)(a0) */
static struct PPCTask *P_FindTask(REG(a0, const char *name), REG(a6, struct PPCLibBase *base))
{
    return task_find(base, name);
}

/* -132 PPCGetTaskAttrs(task, tags)(a0/a1) */
static ULONG P_GetTaskAttrs(REG(a0, struct PPCTask *task), REG(a1, struct TagItem *tags), REG(a6, struct PPCLibBase *base))
{
    return task_attr(base, task, tags);
}

/* What the PowerPC side asks of the 68k (src/glue_ppc.c, same numbers there); runs in the task's 68k
 * process. */
static ULONG P_Service(REG(d0, ULONG op), REG(d1, ULONG a), REG(d2, ULONG b), REG(d3, ULONG c), REG(d4, ULONG d),
                       REG(d5, ULONG e))
{
    struct PPCLibBase *base = the_base;
    struct ExecBase *SysBase;
    struct TagItem one[2];
    struct PPCTask *me;
    ULONG result;

    if (!base)
        return 0;
    SysBase = base->sysbase;
    if (op == 13 || op == 17 || op == 44) { /* the ones that wait: shown as the task's state */
        me = task_find(base, 0);
        if (me)
            me->waiting = 1;
        if (op == 17)
            result = Wait(a);
        else if (op == 44)
            result = (ULONG)plist_wait(base, (struct PPCPortList *)a);
        else
            result = a && ((struct PPCPortObj *)a)->magic == PORT_MAGIC ? (ULONG)WaitPort(((struct PPCPortObj *)a)->mp) : 0;
        if (me)
            me->waiting = 0;
        return result;
    }
    switch (op) {
    case 1:  return (ULONG)task_find(base, (const char *)a);
    case 2:  one[0].ti_Tag = a; one[0].ti_Data = 0; one[1].ti_Tag = TAG_END;
             return task_attr(base, task_find(base, 0), one);
    case 3:  return (ULONG)port_create(base, (struct TagItem *)a);
    case 4:  return port_delete(base, (struct PPCPortObj *)a);
    case 5:  return (ULONG)port_obtain(base, (struct TagItem *)a);
    case 6:  return port_release(base, (struct PPCPortObj *)a);
    case 7:  return (ULONG)msg_create(base, (struct PPCPortObj *)a, b);
    case 8:  msg_delete(base, (struct PPCMsgObj *)a); return 0;
    case 9:  return msg_send(base, (struct PPCPortObj *)a, (struct PPCMsgObj *)b, (APTR)c, d, e);
    case 10: return a && ((struct PPCPortObj *)a)->magic == PORT_MAGIC ? (ULONG)GetMsg(((struct PPCPortObj *)a)->mp) : 0;
    case 11: return msg_attr((struct PPCMsgObj *)a, b);
    case 12: if (!a || ((struct PPCMsgObj *)a)->magic != MSG_MAGIC) return 0;
             ReplyMsg((struct Message *)a); return 1;
    case 20: case 21: case 22: case 23: case 24: case 25: case 26: {    /* files, through dos.library */
        struct Library *DOSBase = base->dosbase;

        switch (op) {
        case 20: return (ULONG)Open((STRPTR)a, (LONG)b);
        case 21: return (ULONG)Close((BPTR)a);
        case 22: return (ULONG)Read((BPTR)a, (APTR)b, (LONG)c);
        case 23: return (ULONG)Write((BPTR)a, (APTR)b, (LONG)c);
        case 24: return (ULONG)Seek((BPTR)a, (LONG)b, (LONG)c);
        case 25: return (ULONG)Output();
        default: return (ULONG)Input();
        }
    }
    case 27: one[0].ti_Tag = a; one[0].ti_Data = 0; one[1].ti_Tag = TAG_END;
             return P_GetAttrs(one, base);
    case 28: me = task_find(base, 0); return me ? (ULONG)me->block : 0;
    case 29: for (result = 0; result < b; result++)                 /* text to the serial port */
                 raw_putc(SysBase, ((const UBYTE *)a)[result]);
             return b;
    case 30: me = task_find(base, 0);
             if (me && a == PPCTASKTAG_EXTUSERDATA)
                 me->extuser = b;
             return 0;
    case 31: return a ? call_hook((APTR)a, (APTR)b, (APTR)c) : 0;   /* class dispatcher of a boopsi object */
    case 32: return (ULONG)P_LoadObject((const char *)a, base);
    case 33: P_UnLoadObject((struct PPCObject *)a, base); return 0;
    case 40: return (ULONG)plist_create(base, (struct PPCPortObj **)a, b);
    case 41: return plist_delete(base, (struct PPCPortList *)a);
    case 42: return plist_add((struct PPCPortList *)a, (struct PPCPortObj *)b);
    case 43: plist_rem((struct PPCPortList *)a, (struct PPCPortObj *)b); return 0;
    case 45: return plist_get((struct PPCPortList *)a, b);
    case 46: plist_set((struct PPCPortList *)a, b, c); return 0;
    case 14: return (ULONG)AllocSignal((LONG)a);
    case 15: FreeSignal((LONG)a); return 0;
    case 16: return SetSignal(a, b);
    case 18: Forbid();
             if (a && ((struct PPCTask *)a)->magic == TASK_MAGIC && ((struct PPCTask *)a)->proc)
                 Signal((struct Task *)((struct PPCTask *)a)->proc, b);
             Permit();
             return 0;
    }
    say("ppc.library: the PowerPC side asked for service ");
    say_number(op, 10);
    say(", which is not known\n");
    return 0;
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

/* -156 to -228: plain memory access; the Flush form has nothing more to do here (one memory, the
 * caches of both processors see the same bytes once the PowerPC reads them: not shown for a cached line) */
static ULONG P_ReadLong(REG(a0, ULONG *address))                        { return *address; }
static void P_WriteLong(REG(a0, ULONG *address), REG(d0, ULONG value))  { *address = value; }
static ULONG P_ReadWord(REG(a0, UWORD *address))                        { return *address; }
static void P_WriteWord(REG(a0, UWORD *address), REG(d0, ULONG value))  { *address = (UWORD)value; }
static ULONG P_ReadByte(REG(a0, UBYTE *address))                        { return *address; }
static void P_WriteByte(REG(a0, UBYTE *address), REG(d0, ULONG value))  { *address = (UBYTE)value; }

/* -234 to -264: pools on the 68k side. A pool is a list of blocks from the kernel's memory, each with
 * a 32-byte header in front, so the memory keeps the alignment of PPCAllocVec. Not the kernel's PowerPC
 * pools: a pool made here is used here. */
#define POOL_MAGIC 0x50555050UL             /* 'PUPP' */
struct PPCPool {
    struct MinList blocks;
    ULONG magic, flags;
};
struct PPCPoolBlock {
    struct MinNode node;
    ULONG magic, size, pad[4];
};

static struct PPCPool *P_CreatePool(REG(d0, ULONG flags), REG(d1, ULONG puddle), REG(d2, ULONG threshold),
                                    REG(a6, struct PPCLibBase *base))
{
    struct PPCPool *pool;

    if (!prepare(base))
        return 0;
    pool = (struct PPCPool *)lib_call(base->kernel, K_ALLOCVEC32, sizeof(*pool), MEMF_PUBLIC | MEMF_CLEAR, 0, 0);
    if (pool) {
        pool->blocks.mlh_Head = (struct MinNode *)&pool->blocks.mlh_Tail;
        pool->blocks.mlh_TailPred = (struct MinNode *)&pool->blocks.mlh_Head;
        pool->magic = POOL_MAGIC;
        pool->flags = flags;
    }
    return pool;
}

static APTR P_AllocPooled(REG(a0, struct PPCPool *pool), REG(d0, ULONG size), REG(a6, struct PPCLibBase *base))
{
    struct ExecBase *SysBase = base->sysbase;
    struct PPCPoolBlock *block;

    if (!pool || pool->magic != POOL_MAGIC || !size)
        return 0;
    block = (struct PPCPoolBlock *)lib_call(base->kernel, K_ALLOCVEC32, size + sizeof(*block), pool->flags, 0, 0);
    if (!block)
        return 0;
    block->magic = POOL_MAGIC;
    block->size = size;
    Forbid();
    AddTail((struct List *)&pool->blocks, (struct Node *)&block->node);
    Permit();
    return block + 1;
}

static void P_FreePooled(REG(a0, struct PPCPool *pool), REG(a1, APTR memory), REG(a6, struct PPCLibBase *base))
{
    struct ExecBase *SysBase = base->sysbase;
    struct PPCPoolBlock *block = (struct PPCPoolBlock *)memory - 1;

    if (!pool || pool->magic != POOL_MAGIC || !memory || block->magic != POOL_MAGIC)
        return;
    Forbid();
    Remove((struct Node *)&block->node);
    Permit();
    block->magic = 0;
    lib_call(base->kernel, K_FREEVEC32, 0, 0, 0, (ULONG)block);
}

static void P_DeletePool(REG(a0, struct PPCPool *pool), REG(a6, struct PPCLibBase *base))
{
    struct ExecBase *SysBase = base->sysbase;
    struct PPCPoolBlock *block;

    if (!pool || pool->magic != POOL_MAGIC)
        return;
    while ((block = (struct PPCPoolBlock *)RemHead((struct List *)&pool->blocks))) {
        block->magic = 0;
        lib_call(base->kernel, K_FREEVEC32, 0, 0, 0, (ULONG)block);
    }
    pool->magic = 0;
    lib_call(base->kernel, K_FREEVEC32, 0, 0, 0, (ULONG)pool);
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

/* ---- ELF programs started like any other program (Shell) ----
 *
 * While the library is there, dos.library's LoadSeg, NewLoadSeg and UnLoadSeg go through it: a file the
 * system cannot load and that is a PowerPC ELF object is loaded with PPCLoadObject and handed back as a
 * segment list of one small 68k hunk. Run by the Shell, that hunk starts the object as a task the way the
 * published ELFLoadSeg of the PowerUP developer kit describes: the first function is called with the
 * argument string ("program name" and the command line) and 0, the task gets a start-up message with the
 * creator's port and standard handles, and its result is the command's return code.
 * The three functions are patched through a block of jumps that is not part of the library: when the
 * library goes while somebody else has patched on top of it, the jumps stay and lead to the old functions.
 * Not there yet: the start from Workbench. */
#define SEG_MAGIC      0x53555045UL         /* 'SUPE' */
#define LVO_LOADSEG    (-150)
#define LVO_UNLOADSEG  (-156)
#define LVO_NEWLOADSEG (-768)
#define ELF_MSGID_EXIT 0x44584954UL         /* id of the start-up message, as the developer kit's ELFLoadSeg sets it */

struct ElfJump {
    UWORD jmp;                              /* 0x4EF9: jmp to */
    UWORD target[2];                        /* our function, or the old one once we are gone */
};

struct ElfPatch {
    struct ElfJump jump[3];                 /* LoadSeg, NewLoadSeg, UnLoadSeg */
    APTR old[3];
};

struct ElfSeg {                             /* looks like a loaded hunk to the Shell */
    ULONG size;
    BPTR next;
    UWORD code[6];                          /* movea.l #this,a1 ; jmp elf_start */
    ULONG magic;
    struct PPCLibBase *base;
    struct PPCObject *object;
};

struct ElfStartup {                         /* data of the start-up message (developer kit: struct StartupData) */
    APTR port;
    BPTR in, out, err;
    LONG result;
    ULONG flags;                            /* 1: started through LoadSeg */
};

static const WORD elf_lvo[3] = { LVO_LOADSEG, LVO_NEWLOADSEG, LVO_UNLOADSEG };

static void put_long(UWORD *at, ULONG value)
{
    at[0] = (UWORD)(value >> 16);
    at[1] = (UWORD)value;
}

static ULONG task_create(struct PPCLibBase *base, struct PPCObject *object, struct TagItem *tags);

/* What the hunk jumps to: a0 command line, d0 its length, a1 the segment. From the Shell the program
 * gets the quoted command name and the line as its first argument and a 68k process set up like a
 * command (CLI structure, command name, argument line for ReadArgs). From Workbench (no CLI) the first
 * argument is 0 and the second the Workbench start-up message, which is answered when the task is gone. */
static LONG elf_start(REG(a0, const char *line), REG(d0, LONG length), REG(a1, struct ElfSeg *seg))
{
    struct PPCLibBase *base = seg->base;
    struct ExecBase *SysBase = base->sysbase;
    struct Library *DOSBase = base->dosbase;
    struct Process *proc = (struct Process *)FindTask(0);
    struct CommandLineInterface *cli = (struct CommandLineInterface *)BADDR(proc->pr_CLI);
    struct WBStartup *wb = 0;
    struct FileHandle *fh = 0;
    struct ElfStartup *data = 0;
    struct PPCPortObj *port = 0;
    struct PPCMsgObj *msg = 0;
    struct TagItem tags[24];
    const UBYTE *name = 0;
    char *argument = 0, *command = 0, *rdargs = 0;
    LONG result = RETURN_FAIL, n = 0, i, buf = 0, pos = 0, end = 0;
    BPTR dir = 0, old = 0;
    ULONG stack, size = 0;

    if (cli) {
        name = (const UBYTE *)BADDR(cli->cli_CommandName);
        if (!line)
            length = 0;
        while (length > 0 && (line[length - 1] == '\n' || line[length - 1] == 0))
            length--;
        size = 2 * (name[0] + length) + 16;         /* the three strings in one block */
        argument = P_AllocVec(size, MEMF_PUBLIC | MEMF_CLEAR, base);
        if (argument) {
            argument[n++] = '"';
            for (i = 0; i < name[0]; i++)
                argument[n++] = name[1 + i];
            argument[n++] = '"';
            argument[n++] = ' ';
            for (i = 0; i < length; i++)
                argument[n++] = line[i];
            argument[n++] = 0;
            command = argument + n;                 /* the name as a C string */
            for (i = 0; i < name[0]; i++)
                argument[n++] = name[1 + i];
            argument[n++] = 0;
            rdargs = argument + n;                  /* the line as ReadArgs wants it: ends with a newline */
            for (i = 0; i < length; i++)
                argument[n++] = line[i];
            argument[n++] = '\n';
            argument[n] = 0;
        }
        stack = cli->cli_DefaultStack * 4;
    } else {
        WaitPort(&proc->pr_MsgPort);
        wb = (struct WBStartup *)GetMsg(&proc->pr_MsgPort);
        if (wb && wb->sm_ArgList) {
            dir = DupLock(wb->sm_ArgList->wa_Lock);
            if (dir)
                old = CurrentDir(dir);
        }
        stack = proc->pr_StackSize;
    }
    if (argument || wb) {
        port = P_CreatePort(0, base);
        if (port)
            msg = P_CreateMessage(port, sizeof(*data), base);
        if (msg)
            data = P_AllocVec(sizeof(*data), MEMF_PUBLIC | MEMF_CLEAR, base);
    }
    if (data) {
        data->port = port;
        data->in = Input();
        data->out = Output();
        data->err = cli ? proc->pr_CES : data->out;
        data->flags = 1;
        n = 0;
        tags[n].ti_Tag = PPCTASKTAG_WAITFINISH;         tags[n++].ti_Data = 1;
        tags[n].ti_Tag = PPCTASKTAG_BREAKSIGNAL;        tags[n++].ti_Data = 1;
        tags[n].ti_Tag = NP_StackSize;                  tags[n++].ti_Data = stack;
        if (stack < 0x10000)
            stack = 0x10000;
        tags[n].ti_Tag = PPCTASKTAG_STACKSIZE;          tags[n++].ti_Data = stack;
        tags[n].ti_Tag = PPCTASKTAG_STARTUP_MSG;        tags[n++].ti_Data = (ULONG)msg;
        tags[n].ti_Tag = PPCTASKTAG_STARTUP_MSGDATA;    tags[n++].ti_Data = (ULONG)data;
        tags[n].ti_Tag = PPCTASKTAG_STARTUP_MSGLENGTH;  tags[n++].ti_Data = sizeof(*data);
        tags[n].ti_Tag = PPCTASKTAG_STARTUP_MSGID;      tags[n++].ti_Data = ELF_MSGID_EXIT;
        if (cli) {
            tags[n].ti_Tag = PPCTASKTAG_ARG1;           tags[n++].ti_Data = (ULONG)argument;
            tags[n].ti_Tag = PPCTASKTAG_INPUTHANDLE;    tags[n++].ti_Data = (ULONG)data->in;
            tags[n].ti_Tag = PPCTASKTAG_OUTPUTHANDLE;   tags[n++].ti_Data = (ULONG)data->out;
            tags[n].ti_Tag = NP_Cli;                    tags[n++].ti_Data = TRUE;
            tags[n].ti_Tag = NP_CommandName;            tags[n++].ti_Data = (ULONG)command;
            if (data->in) {                 /* an argument line needs an input handle to sit in */
                tags[n].ti_Tag = NP_Arguments;          tags[n++].ti_Data = (ULONG)rdargs;
                fh = (struct FileHandle *)BADDR(data->in);
                buf = fh->fh_Buf;           /* the handle is the Shell's too: its buffer comes back afterwards */
                pos = fh->fh_Pos;
                end = fh->fh_End;
            }
        } else {
            tags[n].ti_Tag = PPCTASKTAG_ARG1;           tags[n++].ti_Data = 0;
            tags[n].ti_Tag = PPCTASKTAG_ARG1 + 1;       tags[n++].ti_Data = (ULONG)wb;
        }
        tags[n].ti_Tag = TAG_END;
        result = (LONG)task_create(base, seg->object, tags);
        while (P_GetMessage(port, base))    /* the start-up message, replied when the task ended */
            ;
        if (fh) {
            fh->fh_Buf = buf;
            fh->fh_Pos = pos;
            fh->fh_End = end;
        }
    }
    if (data)
        P_FreeVec(data, base);
    if (msg)
        P_DeleteMessage(msg, base);
    if (port)
        P_DeletePort(port, base);
    if (argument)
        P_FreeVec(argument, base);
    if (dir) {
        CurrentDir(old);
        UnLock(dir);
    }
    if (wb) {                               /* Workbench unloads the segment once it has its message back */
        Forbid();
        ReplyMsg(&wb->sm_Message);
    }
    return result;
}

/* the file is tried as an ELF object after the system could not load it */
static BPTR elf_segment(struct PPCLibBase *base, STRPTR name)
{
    struct ExecBase *SysBase = base->sysbase;
    struct Library *DOSBase = base->dosbase;
    LONG error = IoErr();
    struct PPCObject *object;
    struct ElfSeg *seg;
    ULONG magic = 0;
    BPTR fh;

    fh = name ? Open(name, MODE_OLDFILE) : 0;
    if (fh) {
        if (Read(fh, &magic, 4) != 4)
            magic = 0;
        Close(fh);
    }
    if (magic != 0x7F454C46UL) {            /* not ours: the caller sees the system's own error */
        SetIoErr(error);
        return 0;
    }
    object = P_LoadObject((const char *)name, base);
    seg = object ? AllocMem(sizeof(*seg), MEMF_PUBLIC | MEMF_CLEAR) : 0;
    if (!seg) {
        if (object)
            P_UnLoadObject(object, base);
        SetIoErr(object ? ERROR_NO_FREE_STORE : ERROR_OBJECT_WRONG_TYPE);
        return 0;
    }
    seg->size = sizeof(*seg);
    seg->code[0] = 0x227C;                  /* movea.l #seg,a1 */
    put_long(&seg->code[1], (ULONG)seg);
    seg->code[3] = 0x4EF9;                  /* jmp elf_start */
    put_long(&seg->code[4], (ULONG)elf_start);
    seg->magic = SEG_MAGIC;
    seg->base = base;
    seg->object = object;
    CacheClearU();
    Forbid();
    base->elfsegs++;
    Permit();
    SetIoErr(0);
    return MKBADDR(&seg->next);
}

static BPTR elf_LoadSeg(REG(d1, STRPTR name), REG(a6, struct Library *DOSBase))
{
    struct PPCLibBase *base = the_base;
    struct ExecBase *SysBase = base->sysbase;
    BPTR seg;

    Forbid();
    base->in_patch++;
    Permit();
    seg = (BPTR)call_dos(base->patch->old[0], (ULONG)name, 0, DOSBase);
    if (!seg)
        seg = elf_segment(base, name);
    Forbid();
    base->in_patch--;
    Permit();
    return seg;
}

static BPTR elf_NewLoadSeg(REG(d1, STRPTR name), REG(d2, struct TagItem *tags), REG(a6, struct Library *DOSBase))
{
    struct PPCLibBase *base = the_base;
    struct ExecBase *SysBase = base->sysbase;
    BPTR seg;

    Forbid();
    base->in_patch++;
    Permit();
    seg = (BPTR)call_dos(base->patch->old[1], (ULONG)name, (ULONG)tags, DOSBase);
    if (!seg && !tags)
        seg = elf_segment(base, name);
    Forbid();
    base->in_patch--;
    Permit();
    return seg;
}

static LONG elf_UnLoadSeg(REG(d1, BPTR list), REG(a6, struct Library *DOSBase))
{
    struct PPCLibBase *base = the_base;
    struct ExecBase *SysBase = base->sysbase;
    struct ElfSeg *seg = list ? (struct ElfSeg *)((UBYTE *)BADDR(list) - offsetof(struct ElfSeg, next)) : 0;
    LONG result;

    Forbid();
    base->in_patch++;
    Permit();
    if (seg && seg->size == sizeof(*seg) && seg->code[0] == 0x227C && seg->magic == SEG_MAGIC && seg->base == base) {
        seg->magic = 0;
        P_UnLoadObject(seg->object, base);
        FreeMem(seg, sizeof(*seg));
        Forbid();
        base->elfsegs--;
        Permit();
        result = DOSTRUE;
    } else
        result = (LONG)call_dos(base->patch->old[2], (ULONG)list, 0, DOSBase);
    Forbid();
    base->in_patch--;
    Permit();
    return result;
}

static void elf_patch_install(struct PPCLibBase *base)
{
    static const APTR ours[3] = { (APTR)elf_LoadSeg, (APTR)elf_NewLoadSeg, (APTR)elf_UnLoadSeg };
    struct ExecBase *SysBase = base->sysbase;
    struct ElfPatch *patch;
    int i;

    if (!base->dosbase)
        base->dosbase = OpenLibrary((STRPTR)"dos.library", 37);
    patch = base->dosbase ? AllocMem(sizeof(*patch), MEMF_PUBLIC | MEMF_CLEAR) : 0;
    if (!patch)
        return;
    for (i = 0; i < 3; i++) {
        patch->jump[i].jmp = 0x4EF9;
        put_long(patch->jump[i].target, (ULONG)ours[i]);
    }
    CacheClearU();
    Forbid();
    base->patch = patch;
    for (i = 0; i < 3; i++)
        patch->old[i] = SetFunction(base->dosbase, elf_lvo[i], (ULONG (*)())&patch->jump[i]);
    Permit();
}

/* called with nobody inside our code and no segment list of ours left */
static void elf_patch_remove(struct PPCLibBase *base)
{
    struct ExecBase *SysBase = base->sysbase;
    struct ElfPatch *patch = base->patch;
    int i, left = 0;

    if (!patch)
        return;
    Forbid();
    for (i = 0; i < 3; i++) {
        if (*(APTR *)((UBYTE *)base->dosbase + elf_lvo[i] + 2) == (APTR)&patch->jump[i])
            SetFunction(base->dosbase, elf_lvo[i], (ULONG (*)())patch->old[i]);
        else {                              /* somebody patched after us: the jump stays and leads on */
            put_long(patch->jump[i].target, (ULONG)patch->old[i]);
            left++;
        }
    }
    CacheClearU();
    Permit();
    if (!left)
        FreeMem(patch, sizeof(*patch));
    base->patch = 0;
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
    base->handlers = 0;
    base->task_entry = 0;
    base->tasks.mlh_Head = (struct MinNode *)&base->tasks.mlh_Tail;
    base->tasks.mlh_Tail = 0;
    base->tasks.mlh_TailPred = (struct MinNode *)&base->tasks.mlh_Head;
    base->ports.mlh_Head = (struct MinNode *)&base->ports.mlh_Tail;
    base->ports.mlh_Tail = 0;
    base->ports.mlh_TailPred = (struct MinNode *)&base->ports.mlh_Head;
    base->nsyms = 0;
    base->patch = 0;
    base->elfsegs = 0;
    base->in_patch = 0;
    base->core = OpenLibrary((STRPTR)PPCCORE_NAME, 1);
    if (base->core) {
        the_base = base;
        elf_patch_install(base);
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
    N(72), N(78), (APTR)P_CreateTask, (APTR)P_DeleteTask, (APTR)P_SignalTask, (APTR)P_FindTask,   /* -84 to -102 */
    N(108), N(114), N(120), N(126), (APTR)P_GetTaskAttrs,                           /* -132 */
    (APTR)P_GetAttrs,                                                               /* -138 */
    N(144), N(150), (APTR)P_ReadLong, (APTR)P_WriteLong, N(168), N(174), N(180), N(186), N(192), N(198),
    (APTR)P_WriteLong, (APTR)P_ReadWord, (APTR)P_WriteWord, (APTR)P_ReadByte, (APTR)P_WriteByte,   /* -204 to -228 */
    (APTR)P_CreatePool, (APTR)P_DeletePool, (APTR)P_AllocPooled, (APTR)P_FreePooled,                /* -234 to -252 */
    (APTR)P_AllocPooled, (APTR)P_FreePooled,                                    /* -258 -264: the Vec forms */
    (APTR)P_CreatePort, (APTR)P_DeletePort, (APTR)P_ObtainPort, (APTR)P_ReleasePort,    /* -270 to -288 */
    (APTR)P_CreateMessage, (APTR)P_DeleteMessage, (APTR)P_GetMessageAttr, (APTR)P_GetMessage,   /* -294 to -312 */
    N(318), (APTR)P_ReplyMessage, (APTR)P_SendMessage, (APTR)P_WaitPort, N(342),    /* -324 to -336 */ N(348), N(354), N(360), (APTR)P_CreatePortList, (APTR)P_DeletePortList, (APTR)P_AddPortList,
    (APTR)P_RemPortList, (APTR)P_WaitPortList, (APTR)P_GetPortListAttr, (APTR)P_SetPortListAttr,   /* -384 to -402 */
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
