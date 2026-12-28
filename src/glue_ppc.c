/* SPDX-License-Identifier: LGPL-2.1-only */
/*
 * ppc.library, PowerPC side: the functions PowerUP programs import by name ("PowerUP kernel").
 * Copyright (C) 2026 SpeedUP PPC 1200 project
 *
 * Built as one relocatable ELF object and carried inside ppc.library, which loads it with its own ELF
 * loader; the global functions here are what the imports of loaded programs are bound to. Everything
 * is passed on to the shared kernel (ppccore.library) through its function table.
 * Interface facts: published PowerUP developer documentation (powerup.doc, ppclib/interface.h).
 */
typedef unsigned int ULONG;
typedef __builtin_va_list va_list;

/* both are filled in by the 68k side after loading */
void *PPCKernelBase;                 /* the kernel's function table */
void *PPCWrite68k;                   /* 68k function (a0 text, d0 length): writes to the caller's output */
void *PPCService68k;                 /* 68k function (d0 number, d1-d5 arguments): ports, messages, tasks */

struct PPCArgs {                     /* the kernel's call structure for calls between the processors */
    void *PP_Code;
    int PP_Offset;
    ULONG PP_Flags;
    void *PP_Stack;
    ULONG PP_StackSize;
    ULONG PP_Regs[15];               /* d0-d7, a0-a6 */
    double PP_FRegs[8];
};

struct Caos {                        /* ppclib/interface.h */
    union {
        int Offset;
        void *Function;
    } caos_Un;
    ULONG M68kCacheMode;
    void *M68kStart;
    ULONG M68kLength;
    ULONG PPCCacheMode;
    void *PPCStart;
    ULONG PPCLength;
    ULONG reg[15];                   /* d0-d7, a0-a6 */
};

#define KERNEL(offset, type) ((type)(*(void **)((char *)PPCKernelBase + (offset))))
#define K_RUN68K        (-298)
#define K_ALLOCVECPPC   (-322)
#define K_FREEVECPPC    (-328)
#define K_CREATEPOOLPPC (-814)
#define K_DELETEPOOLPPC (-820)
#define K_ALLOCPOOLEDPPC (-826)
#define K_FREEPOOLEDPPC (-832)

void *PPCAllocVec(ULONG size, ULONG flags)
{
    return KERNEL(K_ALLOCVECPPC, void *(*)(void *, ULONG, ULONG, ULONG))(PPCKernelBase, size, flags, 32);
}

void PPCFreeVec(void *mem)
{
    if (mem)
        KERNEL(K_FREEVECPPC, int (*)(void *, void *))(PPCKernelBase, mem);
}

void *PPCAllocMem(ULONG size, ULONG flags)
{
    return PPCAllocVec(size, flags);
}

void PPCFreeMem(void *mem, ULONG size)
{
    (void)size;
    PPCFreeVec(mem);
}

/* The kernel's pools put 32 bytes in front of every block, so a pool with very small puddles could not
 * hold anything; puddle sizes are a hint, as with exec's pools. */
void *PPCCreatePool(ULONG flags, ULONG puddle, ULONG threshold)
{
    if (puddle < 4096)
        puddle = 4096;
    if (threshold > puddle)
        threshold = puddle;
    return KERNEL(K_CREATEPOOLPPC, void *(*)(void *, ULONG, ULONG, ULONG))(PPCKernelBase, flags, puddle, threshold);
}

void PPCDeletePool(void *pool)
{
    if (pool)
        KERNEL(K_DELETEPOOLPPC, void (*)(void *, void *))(PPCKernelBase, pool);
}

void *PPCAllocPooled(void *pool, ULONG size)
{
    return KERNEL(K_ALLOCPOOLEDPPC, void *(*)(void *, void *, ULONG))(PPCKernelBase, pool, size);
}

void PPCFreePooled(void *pool, void *mem, ULONG size)
{
    KERNEL(K_FREEPOOLEDPPC, void (*)(void *, void *, void *, ULONG))(PPCKernelBase, pool, mem, size);
}

static ULONG call68k(struct Caos *caos, void *code, int offset)
{
    struct PPCArgs pp;
    int i;

    pp.PP_Code = code;
    pp.PP_Offset = offset;
    pp.PP_Flags = 0;
    pp.PP_Stack = 0;
    pp.PP_StackSize = 0;
    for (i = 0; i < 15; i++)
        pp.PP_Regs[i] = caos->reg[i];
    KERNEL(K_RUN68K, ULONG (*)(void *, struct PPCArgs *))(PPCKernelBase, &pp);
    return pp.PP_Regs[0];
}

/* a 68k function at an address; result is its d0. The cache modes are not acted on (open). */
ULONG PPCCallM68k(struct Caos *caos)
{
    return call68k(caos, caos->caos_Un.Function, 0);
}

/* a function of the 68k library in a6, at the given offset */
ULONG PPCCallOS(struct Caos *caos)
{
    return call68k(caos, (void *)caos->reg[14], caos->caos_Un.Offset);
}

static void put(char *buf, int *n, int c)
{
    if (*n < 510)
        buf[(*n)++] = c;
}

/* formatted text to the output of the 68k process the program was started from; knows
 * %[-][0][width][l]{d,u,x,X,s,c,p} and %% */
int PPCprintf(const char *fmt, ...)
{
    char buf[512], num[12];
    struct PPCArgs pp;
    va_list ap;
    int n = 0, i;

    __builtin_va_start(ap, fmt);
    for (; *fmt; fmt++) {
        int left = 0, zero = 0, width = 0, len = 0, neg = 0;
        ULONG v, base = 10;
        const char *s = num, *digits = "0123456789abcdef";

        if (*fmt != '%') {
            put(buf, &n, *fmt);
            continue;
        }
        fmt++;
        if (*fmt == '-') { left = 1; fmt++; }
        if (*fmt == '0') { zero = 1; fmt++; }
        while (*fmt >= '0' && *fmt <= '9')
            width = width * 10 + *fmt++ - '0';
        while (*fmt == 'l' || *fmt == 'h')
            fmt++;
        switch (*fmt) {
        case 0:
            fmt--;
            continue;
        case '%':
            put(buf, &n, '%');
            continue;
        case 'c':
            num[0] = (char)__builtin_va_arg(ap, ULONG);
            len = 1;
            break;
        case 's':
            s = __builtin_va_arg(ap, const char *);
            if (!s)
                s = "";
            while (s[len])
                len++;
            break;
        case 'X':
            digits = "0123456789ABCDEF";
            /* fall through */
        case 'x':
        case 'p':
            base = 16;
            /* fall through */
        case 'u':
        case 'd':
            v = __builtin_va_arg(ap, ULONG);
            if (*fmt == 'd' && (int)v < 0) {
                neg = 1;
                v = -v;
            }
            i = sizeof(num);
            do {
                num[--i] = digits[v % base];
                v /= base;
            } while (v);
            if (neg)
                num[--i] = '-';
            s = num + i;
            len = sizeof(num) - i;
            break;
        default:
            put(buf, &n, *fmt);
            continue;
        }
        if (!left)
            for (i = len; i < width; i++)
                put(buf, &n, zero ? '0' : ' ');
        for (i = 0; i < len; i++)
            put(buf, &n, s[i]);
        if (left)
            for (i = len; i < width; i++)
                put(buf, &n, ' ');
    }
    __builtin_va_end(ap);
    if (n && PPCWrite68k) {
        pp.PP_Code = PPCWrite68k;
        pp.PP_Offset = 0;
        pp.PP_Flags = 0;
        pp.PP_Stack = 0;
        pp.PP_StackSize = 0;
        for (i = 0; i < 15; i++)
            pp.PP_Regs[i] = 0;
        pp.PP_Regs[0] = n;
        pp.PP_Regs[8] = (ULONG)buf;
        KERNEL(K_RUN68K, ULONG (*)(void *, struct PPCArgs *))(PPCKernelBase, &pp);
    }
    return n;
}

/* ---- tasks, ports, messages, signals: done by the 68k side, in the task's own 68k process ---- */

static ULONG service(ULONG op, ULONG a, ULONG b, ULONG c, ULONG d, ULONG e)
{
    struct PPCArgs pp;
    int i;

    if (!PPCService68k)
        return 0;
    pp.PP_Code = PPCService68k;
    pp.PP_Offset = 0;
    pp.PP_Flags = 0;
    pp.PP_Stack = 0;
    pp.PP_StackSize = 0;
    for (i = 0; i < 15; i++)
        pp.PP_Regs[i] = 0;
    pp.PP_Regs[0] = op;
    pp.PP_Regs[1] = a;
    pp.PP_Regs[2] = b;
    pp.PP_Regs[3] = c;
    pp.PP_Regs[4] = d;
    pp.PP_Regs[5] = e;
    KERNEL(K_RUN68K, ULONG (*)(void *, struct PPCArgs *))(PPCKernelBase, &pp);
    return pp.PP_Regs[0];
}

/* where a task starts: block[0] is the program's entry, block[1..8] go to r3-r10 */
ULONG PPCTaskEntry(ULONG *block)
{
    ULONG (*entry)(ULONG, ULONG, ULONG, ULONG, ULONG, ULONG, ULONG, ULONG) = (void *)block[0];

    return entry(block[1], block[2], block[3], block[4], block[5], block[6], block[7], block[8]);
}

void *PPCFindTask(char *name)                   { return (void *)service(1, (ULONG)name, 0, 0, 0, 0); }
ULONG PPCGetTaskAttr(ULONG tag)                 { return service(2, tag, 0, 0, 0, 0); }
void *PPCCreatePort(void *tags)                 { return (void *)service(3, (ULONG)tags, 0, 0, 0, 0); }
ULONG PPCDeletePort(void *port)                 { return service(4, (ULONG)port, 0, 0, 0, 0); }
void *PPCObtainPort(void *tags)                 { return (void *)service(5, (ULONG)tags, 0, 0, 0, 0); }
ULONG PPCReleasePort(void *port)                { return service(6, (ULONG)port, 0, 0, 0, 0); }
void *PPCCreateMessage(void *port, ULONG length) { return (void *)service(7, (ULONG)port, length, 0, 0, 0); }
void PPCDeleteMessage(void *msg)                { service(8, (ULONG)msg, 0, 0, 0, 0); }
ULONG PPCSendMessage(void *port, void *msg, void *data, ULONG length, ULONG id)
{
    return service(9, (ULONG)port, (ULONG)msg, (ULONG)data, length, id);
}
void *PPCGetMessage(void *port)                 { return (void *)service(10, (ULONG)port, 0, 0, 0, 0); }
ULONG PPCGetMessageAttr(void *msg, ULONG attr)  { return service(11, (ULONG)msg, attr, 0, 0, 0); }
ULONG PPCReplyMessage(void *msg)                { return service(12, (ULONG)msg, 0, 0, 0, 0); }
void *PPCWaitPort(void *port)                   { return (void *)service(13, (ULONG)port, 0, 0, 0, 0); }
ULONG PPCAllocSignal(ULONG number)              { return service(14, number, 0, 0, 0, 0); }
void PPCFreeSignal(ULONG number)                { service(15, number, 0, 0, 0, 0); }
ULONG PPCSetSignal(ULONG set, ULONG mask)       { return service(16, set, mask, 0, 0, 0); }
ULONG PPCWait(ULONG mask)                       { return service(17, mask, 0, 0, 0, 0); }
ULONG PPCSignal(void *task, ULONG signals)      { return service(18, (ULONG)task, signals, 0, 0, 0); }
ULONG PPCSignalTask(void *task, ULONG signals)  { return service(18, (ULONG)task, signals, 0, 0, 0); }

/* ---- files: dos.library, in the task's 68k process ---- */

ULONG PPCOpen(char *name, long mode)            { return service(20, (ULONG)name, (ULONG)mode, 0, 0, 0); }
long PPCClose(ULONG file)                       { return (long)service(21, file, 0, 0, 0, 0); }
long PPCRead(ULONG file, void *buffer, long length)  { return (long)service(22, file, (ULONG)buffer, (ULONG)length, 0, 0); }
long PPCWrite(ULONG file, void *buffer, long length) { return (long)service(23, file, (ULONG)buffer, (ULONG)length, 0, 0); }
long PPCSeek(ULONG file, long position, long mode)   { return (long)service(24, file, (ULONG)position, (ULONG)mode, 0, 0); }
ULONG PPCOutput(void)                           { return service(25, 0, 0, 0, 0, 0); }
ULONG PPCInput(void)                            { return service(26, 0, 0, 0, 0, 0); }
ULONG PPCGetAttr(ULONG tag)                     { return service(27, tag, 0, 0, 0, 0); }

/* ---- small things that need no other side ---- */

ULONG PPCVersion(void)                          { return 46; }
ULONG PPCRevision(void)                         { return 41; }
unsigned char PPCReadByte(unsigned char *a)     { return *a; }
unsigned short PPCReadWord(unsigned short *a)   { return *a; }
ULONG PPCReadLong(ULONG *a)                     { return *a; }
void PPCWriteByte(unsigned char *a, unsigned char v)    { *a = v; }
void PPCWriteWord(unsigned short *a, unsigned short v)  { *a = v; }
void PPCWriteLong(ULONG *a, ULONG v)            { *a = v; }

struct PNode { struct PNode *succ, *pred; unsigned char type; signed char pri; char *name; };
struct PList { struct PNode *head, *tail, *tailpred; };

void PPCNewList(struct PList *l)
{
    l->head = (struct PNode *)&l->tail;
    l->tail = 0;
    l->tailpred = (struct PNode *)&l->head;
}
void PPCInsert(struct PList *l, struct PNode *n, struct PNode *after)
{
    if (!after)
        after = (struct PNode *)&l->head;
    n->succ = after->succ;
    n->pred = after;
    after->succ->pred = n;
    after->succ = n;
}
void PPCAddHead(struct PList *l, struct PNode *n)   { PPCInsert(l, n, 0); }
void PPCAddTail(struct PList *l, struct PNode *n)   { PPCInsert(l, n, l->tailpred); }
void PPCRemove(struct PNode *n)
{
    n->pred->succ = n->succ;
    n->succ->pred = n->pred;
}
struct PNode *PPCRemHead(struct PList *l)
{
    struct PNode *n = l->head;

    if (!n->succ)
        return 0;
    PPCRemove(n);
    return n;
}
struct PNode *PPCRemTail(struct PList *l)
{
    struct PNode *n = l->tailpred;

    if (!n->pred)
        return 0;
    PPCRemove(n);
    return n;
}
void PPCEnqueue(struct PList *l, struct PNode *n)
{
    struct PNode *at = l->head;

    while (at->succ && at->pri >= n->pri)
        at = at->succ;
    PPCInsert(l, n, at->pred);
}
struct PNode *PPCFindName(struct PList *l, char *name)
{
    struct PNode *n;
    const char *a, *b;

    for (n = l->head; n->succ; n = n->succ) {
        if (!n->name)
            continue;
        for (a = n->name, b = name; *a && *a == *b; a++, b++)
            ;
        if (*a == *b)
            return n;
    }
    return 0;
}

struct PTag { ULONG tag, data; };

struct PTag *PPCNextTagItem(struct PTag **state)
{
    struct PTag *t = *state;

    while (t) {
        switch (t->tag) {
        case 0:  *state = 0; return 0;                              /* TAG_DONE */
        case 1:  t++; break;                                        /* TAG_IGNORE */
        case 2:  t = (struct PTag *)t->data; break;                 /* TAG_MORE */
        case 3:  t += t->data + 1; break;                           /* TAG_SKIP */
        default: *state = t + 1; return t;
        }
    }
    *state = 0;
    return 0;
}
struct PTag *PPCFindTagItem(ULONG tag, struct PTag *list)
{
    struct PTag *t;

    while ((t = PPCNextTagItem(&list)))
        if (t->tag == tag)
            return t;
    return 0;
}
ULONG PPCGetTagData(ULONG tag, ULONG otherwise, struct PTag *list)
{
    struct PTag *t = PPCFindTagItem(tag, list);

    return t ? t->data : otherwise;
}

unsigned int strlen(const char *s)
{
    unsigned int n = 0;

    while (s[n])
        n++;
    return n;
}
char *strcpy(char *to, const char *from)
{
    char *t = to;

    while ((*t++ = *from++))
        ;
    return to;
}
int strcmp(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}
void *memcpy(void *to, const void *from, unsigned int n)
{
    unsigned char *t = to;
    const unsigned char *f = from;

    while (n--)
        *t++ = *f++;
    return to;
}

