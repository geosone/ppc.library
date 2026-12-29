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

void *PPCAllocVecPooled(void *pool, ULONG size)     /* keeps the size in front of the memory */
{
    ULONG *mem = PPCAllocPooled(pool, size + 8);

    if (!mem)
        return 0;
    mem[0] = size + 8;
    return mem + 2;
}

void PPCFreeVecPooled(void *pool, void *mem)
{
    if (mem)
        PPCFreePooled(pool, (ULONG *)mem - 2, ((ULONG *)mem)[-2]);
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

static void put(char *buf, int *n, int max, int c)
{
    if (*n < max)
        buf[(*n)++] = c;
}

/* formatted text to the output of the 68k process the program was started from; knows
 * %[-][0][width][l]{d,u,x,X,s,c,p} and %% */
unsigned long long __qdivrem(unsigned long long u, unsigned long long v, unsigned long long *rem);
unsigned long long __fixunsdfdi(double d);
double __floatunsdidf(unsigned long long a);

/* knows %[-][0][width][.precision][l|ll|L]{d,u,x,X,s,c,p,f,g,e} and %%; e is written like f, g like f
 * without trailing zeros */
static int format(char *buf, int max, const char *fmt, va_list ap)
{
    char num[64];
    int n = 0, i;

    for (; *fmt; fmt++) {
        int left = 0, zero = 0, width = 0, len = 0, neg = 0, prec = -1, big = 0;
        unsigned long long w, part;
        double d, round;
        ULONG v, base = 10;
        const char *s = num, *digits = "0123456789abcdef";

        if (*fmt != '%') {
            put(buf, &n, max, *fmt);
            continue;
        }
        fmt++;
        if (*fmt == '-') { left = 1; fmt++; }
        if (*fmt == '0') { zero = 1; fmt++; }
        while (*fmt >= '0' && *fmt <= '9')
            width = width * 10 + *fmt++ - '0';
        if (*fmt == '.') {
            prec = 0;
            for (fmt++; *fmt >= '0' && *fmt <= '9'; fmt++)
                prec = prec * 10 + *fmt - '0';
        }
        for (; *fmt == 'l' || *fmt == 'h' || *fmt == 'L'; fmt++)
            if (*fmt == 'L' || (*fmt == 'l' && fmt[1] == 'l'))
                big = 1;                            /* a 64-bit value */
        switch (*fmt) {
        case 0:
            fmt--;
            continue;
        case '%':
            put(buf, &n, max, '%');
            continue;
        case 'c':
            num[0] = (char)__builtin_va_arg(ap, ULONG);
            len = 1;
            break;
        case 's':
            s = __builtin_va_arg(ap, const char *);
            if (!s)
                s = "";
            while (s[len] && (prec < 0 || len < prec))
                len++;
            break;
        case 'f':
        case 'g':
        case 'e':
            d = __builtin_va_arg(ap, double);
            if (d < 0) {
                neg = 1;
                d = -d;
            }
            if (prec < 0)
                prec = 6;
            if (prec > 18)
                prec = 18;
            for (round = 0.5, i = 0; i < prec; i++)
                round /= 10.0;
            d += round;
            w = __fixunsdfdi(d);
            d -= __floatunsdidf(w);
            i = 24;                                 /* whole part to the left of it, fraction to the right */
            do {
                w = __qdivrem(w, 10, &part);
                num[--i] = '0' + (int)part;
            } while (w);
            if (neg)
                num[--i] = '-';
            s = num + i;
            len = 24 - i;
            if (prec) {
                num[24] = '.';
                for (i = 0; i < prec; i++) {
                    d *= 10.0;
                    v = (ULONG)d;
                    if (v > 9)
                        v = 9;
                    d -= (double)v;
                    num[25 + i] = '0' + v;
                }
                len += 1 + prec;
                if (*fmt == 'g') {
                    while (s[len - 1] == '0')
                        len--;
                    if (s[len - 1] == '.')
                        len--;
                }
            }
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
            if (big) {
                w = __builtin_va_arg(ap, unsigned long long);
                if (*fmt == 'd' && (long long)w < 0) {
                    neg = 1;
                    w = -w;
                }
                i = sizeof(num);
                do {
                    w = __qdivrem(w, base, &part);
                    num[--i] = digits[(int)part];
                } while (w);
                if (neg)
                    num[--i] = '-';
                s = num + i;
                len = sizeof(num) - i;
                break;
            }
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
            put(buf, &n, max, *fmt);
            continue;
        }
        if (!left)
            for (i = len; i < width; i++)
                put(buf, &n, max, zero ? '0' : ' ');
        for (i = 0; i < len; i++)
            put(buf, &n, max, s[i]);
        if (left)
            for (i = len; i < width; i++)
                put(buf, &n, max, ' ');
    }
    return n;
}

static ULONG service(ULONG op, ULONG a, ULONG b, ULONG c, ULONG d, ULONG e);

/* formatted text, at most 510 characters a call: to the task's output (file 0), to a file, or to the
 * serial port (file -1) */
static int print_to(ULONG file, const char *fmt, va_list ap)
{
    char buf[512];
    struct PPCArgs pp;
    int n = format(buf, 510, fmt, ap), i;

    if (!n)
        return 1;
    if (file == (ULONG)-1)
        service(29, (ULONG)buf, n, 0, 0, 0);
    else if (file)
        service(23, file, (ULONG)buf, n, 0, 0);
    else if (PPCWrite68k) {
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
    return n + 1;                           /* as the Phase5 library: the characters and the end of the text */
}

int PPCvprintf(const char *fmt, va_list ap)              { return print_to(0, fmt, ap); }
int PPCvfprintf(ULONG file, const char *fmt, va_list ap) { return file ? print_to(file, fmt, ap) : 0; }
int PPCvkprintf(const char *fmt, va_list ap)             { return print_to((ULONG)-1, fmt, ap); }
int PPCvsprintf(char *to, const char *fmt, va_list ap)
{
    int n = format(to, 0x7FFFFFFF, fmt, ap);

    to[n] = 0;
    return n + 1;                           /* as the Phase5 library (measured): counts the ending 0 */
}

int PPCprintf(const char *fmt, ...)
{
    va_list ap;
    int n;

    __builtin_va_start(ap, fmt);
    n = print_to(0, fmt, ap);
    __builtin_va_end(ap);
    return n;
}

int PPCfprintf(ULONG file, const char *fmt, ...)
{
    va_list ap;
    int n;

    __builtin_va_start(ap, fmt);
    n = PPCvfprintf(file, fmt, ap);
    __builtin_va_end(ap);
    return n;
}

int PPCkprintf(const char *fmt, ...)
{
    va_list ap;
    int n;

    __builtin_va_start(ap, fmt);
    n = print_to((ULONG)-1, fmt, ap);
    __builtin_va_end(ap);
    return n;
}

int PPCsprintf(char *to, const char *fmt, ...)
{
    va_list ap;
    int n;

    __builtin_va_start(ap, fmt);
    n = PPCvsprintf(to, fmt, ap);
    __builtin_va_end(ap);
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

/* Where a task starts: block[0] is the program's entry, block[1..8] go to r3-r10. The registers a function
 * must keep are stored behind them (LR 36, r1 40, CR 44, r13-r31 from 48, f14-f31 from 128), so that
 * PPCFinishTask can leave from any depth as if the entry had returned. */
ULONG ppc_task_run(ULONG *block);
void ppc_task_finish(ULONG *block, ULONG result);
__asm__(".text\n.align 2\n.globl ppc_task_run\nppc_task_run:\n"
        "\tmflr 0\n\tstw 0,36(3)\n\tstw 1,40(3)\n\tmfcr 0\n\tstw 0,44(3)\n\tstmw 13,48(3)\n"
        "\tstfd 14,128(3)\n\tstfd 15,136(3)\n\tstfd 16,144(3)\n\tstfd 17,152(3)\n\tstfd 18,160(3)\n\tstfd 19,168(3)\n"
        "\tstfd 20,176(3)\n\tstfd 21,184(3)\n\tstfd 22,192(3)\n\tstfd 23,200(3)\n\tstfd 24,208(3)\n\tstfd 25,216(3)\n"
        "\tstfd 26,224(3)\n\tstfd 27,232(3)\n\tstfd 28,240(3)\n\tstfd 29,248(3)\n\tstfd 30,256(3)\n\tstfd 31,264(3)\n"
        "\tmr 31,3\n\tlwz 0,0(3)\n\tmtctr 0\n\tlwz 4,8(31)\n\tlwz 5,12(31)\n\tlwz 6,16(31)\n\tlwz 7,20(31)\n"
        "\tlwz 8,24(31)\n\tlwz 9,28(31)\n\tlwz 10,32(31)\n\tlwz 3,4(31)\n\tbctrl\n"
        "\tmr 11,31\n\tlwz 0,36(11)\n\tmtlr 0\n\tlwz 31,124(11)\n\tblr\n"
        ".globl ppc_task_finish\nppc_task_finish:\n"
        "\tlwz 0,36(3)\n\tmtlr 0\n\tlwz 1,40(3)\n\tlwz 0,44(3)\n\tmtcr 0\n"
        "\tlfd 14,128(3)\n\tlfd 15,136(3)\n\tlfd 16,144(3)\n\tlfd 17,152(3)\n\tlfd 18,160(3)\n\tlfd 19,168(3)\n"
        "\tlfd 20,176(3)\n\tlfd 21,184(3)\n\tlfd 22,192(3)\n\tlfd 23,200(3)\n\tlfd 24,208(3)\n\tlfd 25,216(3)\n"
        "\tlfd 26,224(3)\n\tlfd 27,232(3)\n\tlfd 28,240(3)\n\tlfd 29,248(3)\n\tlfd 30,256(3)\n\tlfd 31,264(3)\n"
        "\tmr 11,3\n\tmr 3,4\n\tlmw 13,48(11)\n\tblr\n");

#define K_CHANGESTACK    (-556)

ULONG PPCTaskEntry(ULONG *block)
{
    if (block[68])                          /* more stack than the kernel gave was asked for (PPCTASKTAG_STACKSIZE) */
        KERNEL(K_CHANGESTACK, int (*)(void *, ULONG))(PPCKernelBase, block[68]);
    return ppc_task_run(block);
}

/* ends the calling task with the given result, from wherever it is */
void PPCFinishTask(ULONG result)
{
    ULONG *block = (ULONG *)service(28, 0, 0, 0, 0, 0);

    if (block)
        ppc_task_finish(block, result);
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

/* exec's struct Node as PowerUP programs have it: 68k layout, the name at offset 10 */
struct PNode { struct PNode *succ, *pred; unsigned char type; signed char pri; char *name; } __attribute__((packed));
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

void PPCSetTaskAttr(ULONG tag, ULONG data)      { service(30, tag, data, 0, 0, 0); }
void *PPCLoadObject(char *name)                 { return (void *)service(32, (ULONG)name, 0, 0, 0, 0); }
void PPCUnLoadObject(void *object)              { service(33, (ULONG)object, 0, 0, 0, 0); }

/* boopsi: the class dispatcher is 68k code; the class of an object stands in front of it, the superclass
 * at offset 24 of a class */
ULONG PPCCoerceMethodA(void *cl, void *obj, void *msg)  { return service(31, (ULONG)cl, (ULONG)obj, (ULONG)msg, 0, 0); }
ULONG PPCDoMethodA(void *obj, void *msg)        { return obj ? PPCCoerceMethodA(((void **)obj)[-1], obj, msg) : 0; }
ULONG PPCDoSuperMethodA(void *cl, void *obj, void *msg)
{
    return cl ? PPCCoerceMethodA(*(void **)((char *)cl + 24), obj, msg) : 0;
}

/* ---- port lists: on the 68k, as the ports ---- */

void *PPCCreatePortList(void **ports, ULONG ext) { return (void *)service(40, (ULONG)ports, ext, 0, 0, 0); }
ULONG PPCDeletePortList(void *pl)               { return service(41, (ULONG)pl, 0, 0, 0, 0); }
ULONG PPCAddPortList(void *pl, void *port)      { return service(42, (ULONG)pl, (ULONG)port, 0, 0, 0); }
void PPCRemPortList(void *pl, void *port)       { service(43, (ULONG)pl, (ULONG)port, 0, 0, 0); }
void *PPCWaitPortList(void *pl)                 { return (void *)service(44, (ULONG)pl, 0, 0, 0, 0); }
ULONG PPCGetPortListAttr(void *pl, ULONG attr)  { return service(45, (ULONG)pl, attr, 0, 0, 0); }
void PPCSetPortListAttr(void *pl, ULONG attr, ULONG value) { service(46, (ULONG)pl, attr, value, 0, 0); }

/* ---- caches: the kernel's SetCache ---- */

#define K_SETCACHE        (-508)
#define CACHE_DCACHEFLUSH 5
#define CACHE_ICACHEINV   10

void PPCCacheFlush(void *start, ULONG length)
{
    KERNEL(K_SETCACHE, void (*)(void *, ULONG, void *, ULONG))(PPCKernelBase, CACHE_DCACHEFLUSH, start, length);
    KERNEL(K_SETCACHE, void (*)(void *, ULONG, void *, ULONG))(PPCKernelBase, CACHE_ICACHEINV, start, length);
}
void PPCCacheFlushAll(void)                     { PPCCacheFlush(0, 0); }
void PPCCacheInvalid(void *start, ULONG length)     /* drops the lines without writing them back */
{
    KERNEL(K_SETCACHE, void (*)(void *, ULONG, void *, ULONG))(PPCKernelBase, 11, start, length);
    KERNEL(K_SETCACHE, void (*)(void *, ULONG, void *, ULONG))(PPCKernelBase, CACHE_ICACHEINV, start, length);
}

/* ---- semaphores: the kernel's semaphores, entirely on the PowerPC ---- */

#define K_INITSEM       (-352)
#define K_FREESEM       (-358)
#define K_OBTAINSEM     (-376)
#define K_ATTEMPTSEM    (-382)
#define K_RELEASESEM    (-388)
#define K_OBTAINSEMSH   (-784)
#define K_ATTEMPTSEMSH  (-790)
#define SEM_MAGIC       0x50555053u             /* 'PUPS' */
#define PPCSEMAPHORETAG_NAME    0x80025000u
#define PPCSEMAPHORETAG_ERROR   0x80025001u

struct PSem {
    ULONG magic;
    struct PSem *next;                          /* in the list of named ones */
    volatile ULONG use;                         /* locks held or being taken */
    ULONG dead;                                 /* deleted while in use: freed with the last release */
    char name[32];
    unsigned char ks[64];                       /* the kernel's struct SignalSemaphorePPC (52 bytes) */
};

static volatile ULONG locks_state;              /* 0 not there, 1 being made, 2 ready */
static unsigned char name_lock[64], list_lock[64];
static struct PSem *named;

#define KSEM(offset, sem) KERNEL(offset, int (*)(void *, void *))(PPCKernelBase, sem)

static ULONG atomic_add(volatile ULONG *p, int d)
{
    ULONG t;

    __asm__ volatile("1:\tlwarx %0,0,%1\n\tadd %0,%0,%2\n\tstwcx. %0,0,%1\n\tbne- 1b" : "=&r"(t) : "r"(p), "r"(d) : "cr0", "memory");
    return t;
}

static int swap_if(volatile ULONG *p, ULONG old, ULONG new)
{
    ULONG t;

    __asm__ volatile("1:\tlwarx %0,0,%1\n\tcmpw %0,%2\n\tbne- 2f\n\tstwcx. %3,0,%1\n\tbne- 1b\n2:"
                     : "=&r"(t) : "r"(p), "r"(old), "r"(new) : "cr0", "memory");
    return t == old;
}

static void locks(void)
{
    if (locks_state == 2)
        return;
    if (swap_if(&locks_state, 0, 1)) {
        KSEM(K_INITSEM, name_lock);
        KSEM(K_INITSEM, list_lock);
        locks_state = 2;
    } else
        while (locks_state != 2)
            ;
}

static int sem_same(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static struct PSem *sem_find(const char *name)
{
    struct PSem *s;

    for (s = named; s; s = s->next)
        if (sem_same(s->name, name))
            return s;
    return 0;
}

static void sem_unlink(struct PSem *sem)
{
    struct PSem **at;

    for (at = &named; *at; at = &(*at)->next)
        if (*at == sem) {
            *at = sem->next;
            break;
        }
}

static void sem_free(struct PSem *sem)
{
    sem->magic = 0;
    KSEM(K_FREESEM, sem->ks);
    PPCFreeVec(sem);
}

void *PPCCreateSemaphore(struct PTag *tags)
{
    const char *name = (const char *)PPCGetTagData(PPCSEMAPHORETAG_NAME, 0, tags);
    ULONG *error = (ULONG *)PPCGetTagData(PPCSEMAPHORETAG_ERROR, 0, tags), code = 1, i;
    struct PSem *sem;

    locks();
    sem = PPCAllocVec(sizeof(*sem), 0x10001);
    if (sem && KSEM(K_INITSEM, sem->ks)) {
        sem->magic = SEM_MAGIC;
        code = 0;
        if (name) {
            for (i = 0; i < sizeof(sem->name) - 1 && name[i]; i++)
                sem->name[i] = name[i];
            KSEM(K_OBTAINSEM, name_lock);
            if (sem_find(sem->name))
                code = 2;                           /* PPCSEMAPHOREERROR_ALREDYEXISTS */
            else {
                sem->next = named;
                named = sem;
            }
            KSEM(K_RELEASESEM, name_lock);
            if (code)
                KSEM(K_FREESEM, sem->ks);
        }
    }
    if (code && sem) {
        PPCFreeVec(sem);
        sem = 0;
    }
    if (error)
        *error = code;
    return sem;
}

void PPCDeleteSemaphore(struct PSem *sem)
{
    if (!sem || sem->magic != SEM_MAGIC)
        return;
    locks();
    KSEM(K_OBTAINSEM, name_lock);
    if (sem->name[0])
        sem_unlink(sem);
    sem->name[0] = 0;
    sem->dead = 1;
    KSEM(K_RELEASESEM, name_lock);
    if (!sem->use)
        sem_free(sem);
}

void PPCObtainSemaphore(struct PSem *sem)
{
    if (sem && sem->magic == SEM_MAGIC) {
        atomic_add(&sem->use, 1);
        KSEM(K_OBTAINSEM, sem->ks);
    }
}

void PPCObtainSemaphoreShared(struct PSem *sem)
{
    if (sem && sem->magic == SEM_MAGIC) {
        atomic_add(&sem->use, 1);
        KSEM(K_OBTAINSEMSH, sem->ks);
    }
}

int PPCAttemptSemaphore(struct PSem *sem)
{
    if (!sem || sem->magic != SEM_MAGIC)
        return 0;
    atomic_add(&sem->use, 1);
    if (KSEM(K_ATTEMPTSEM, sem->ks))
        return 1;
    atomic_add(&sem->use, -1);
    return 0;
}

int PPCAttemptSemaphoreShared(struct PSem *sem)
{
    if (!sem || sem->magic != SEM_MAGIC)
        return 0;
    atomic_add(&sem->use, 1);
    if (KSEM(K_ATTEMPTSEMSH, sem->ks))
        return 1;
    atomic_add(&sem->use, -1);
    return 0;
}

void PPCReleaseSemaphore(struct PSem *sem)
{
    if (!sem || sem->magic != SEM_MAGIC)
        return;
    KSEM(K_RELEASESEM, sem->ks);
    if (atomic_add(&sem->use, -1) == 0 && sem->dead)
        sem_free(sem);
}

static struct PSem *sem_by_name(const char *name)   /* found and counted as in use, or NULL */
{
    struct PSem *sem;

    locks();
    KSEM(K_OBTAINSEM, name_lock);
    sem = name ? sem_find(name) : 0;
    if (sem)
        atomic_add(&sem->use, 1);
    KSEM(K_RELEASESEM, name_lock);
    return sem;
}

void *PPCObtainSemaphoreByName(char *name)
{
    struct PSem *sem = sem_by_name(name);

    if (sem)
        KSEM(K_OBTAINSEM, sem->ks);
    return sem;
}

void *PPCObtainSemaphoreSharedByName(char *name)
{
    struct PSem *sem = sem_by_name(name);

    if (sem)
        KSEM(K_OBTAINSEMSH, sem->ks);
    return sem;
}

static void *attempt_by_name(char *name, ULONG *error, int offset)
{
    struct PSem *sem = sem_by_name(name);
    ULONG code = 3;                                 /* PPCSEMAPHOREERROR_NOTFOUND */

    if (sem) {
        code = 0;
        if (!KSEM(offset, sem->ks)) {
            atomic_add(&sem->use, -1);
            sem = 0;
            code = 4;                               /* PPCSEMAPHOREERROR_OBTAINED */
        }
    }
    if (error)
        *error = code;
    return sem;
}

void *PPCAttemptSemaphoreByName(char *name, ULONG *error)       { return attempt_by_name(name, error, K_ATTEMPTSEM); }
void *PPCAttemptSemaphoreSharedByName(char *name, ULONG *error) { return attempt_by_name(name, error, K_ATTEMPTSEMSH); }

/* ---- list functions for lists several tasks use: one lock for all of them ---- */

#define SYNC(call) do { locks(); KSEM(K_OBTAINSEM, list_lock); call; KSEM(K_RELEASESEM, list_lock); } while (0)

void PPCInsertSync(struct PList *l, struct PNode *n, struct PNode *after) { SYNC(PPCInsert(l, n, after)); }
void PPCAddHeadSync(struct PList *l, struct PNode *n)   { SYNC(PPCAddHead(l, n)); }
void PPCAddTailSync(struct PList *l, struct PNode *n)   { SYNC(PPCAddTail(l, n)); }
void PPCRemoveSync(struct PNode *n)                     { SYNC(PPCRemove(n)); }
void PPCEnqueueSync(struct PList *l, struct PNode *n)   { SYNC(PPCEnqueue(l, n)); }
struct PNode *PPCRemHeadSync(struct PList *l)           { struct PNode *n; SYNC(n = PPCRemHead(l)); return n; }
struct PNode *PPCRemTailSync(struct PList *l)           { struct PNode *n; SYNC(n = PPCRemTail(l)); return n; }
struct PNode *PPCFindNameSync(struct PList *l, char *name) { struct PNode *n; SYNC(n = PPCFindName(l, name)); return n; }

/* ---- 64-bit arithmetic. Nothing here may use / or % on 64-bit values or convert them to or from
 * floating point with a cast: the compiler would call the very helpers this file has to provide. ---- */

typedef long long S64;
typedef unsigned long long U64;

U64 __qdivrem(U64 u, U64 v, U64 *rem)               /* shift and subtract; division by 0 gives all ones */
{
    U64 q = 0, r = 0;
    int i;

    if (!v) {
        if (rem)
            *rem = u;
        return ~(U64)0;
    }
    for (i = 63; i >= 0; i--) {
        r = (r << 1) | ((u >> i) & 1);
        if (r >= v) {
            r -= v;
            q |= (U64)1 << i;
        }
    }
    if (rem)
        *rem = r;
    return q;
}

U64 __udivdi3(U64 a, U64 b)     { return __qdivrem(a, b, 0); }
U64 __umoddi3(U64 a, U64 b)     { U64 r; __qdivrem(a, b, &r); return r; }
S64 __divdi3(S64 a, S64 b)
{
    U64 q = __qdivrem(a < 0 ? -(U64)a : (U64)a, b < 0 ? -(U64)b : (U64)b, 0);

    return (a < 0) != (b < 0) ? -(S64)q : (S64)q;
}
S64 __moddi3(S64 a, S64 b)
{
    U64 r;

    __qdivrem(a < 0 ? -(U64)a : (U64)a, b < 0 ? -(U64)b : (U64)b, &r);
    return a < 0 ? -(S64)r : (S64)r;
}
S64 __adddi3(S64 a, S64 b)      { return a + b; }
S64 __subdi3(S64 a, S64 b)      { return a - b; }
S64 __negdi2(S64 a)             { return -a; }
S64 __muldi3(S64 a, S64 b)      { return a * b; }
S64 __anddi3(S64 a, S64 b)      { return a & b; }
S64 __iordi3(S64 a, S64 b)      { return a | b; }
S64 __xordi3(S64 a, S64 b)      { return a ^ b; }
S64 __ashldi3(S64 a, unsigned n) { return (S64)((U64)a << n); }
S64 __lshldi3(S64 a, unsigned n) { return (S64)((U64)a << n); }
S64 __ashrdi3(S64 a, unsigned n) { return a >> n; }
S64 __lshrdi3(S64 a, unsigned n) { return (S64)((U64)a >> n); }
int __cmpdi2(S64 a, S64 b)      { return a < b ? 0 : a == b ? 1 : 2; }
int __ucmpdi2(U64 a, U64 b)     { return a < b ? 0 : a == b ? 1 : 2; }

double __floatunsdidf(U64 a)    { return (double)(ULONG)(a >> 32) * 4294967296.0 + (double)(ULONG)a; }
double __floatundidf(U64 a)     { return __floatunsdidf(a); }     /* the name newer compilers use */
float __floatundisf(U64 a)      { return (float)__floatunsdidf(a); }
double __floatdidf(S64 a)       { return a < 0 ? -__floatunsdidf(-(U64)a) : __floatunsdidf((U64)a); }
float __floatdisf(S64 a)        { return (float)__floatdidf(a); }
U64 __fixunsdfdi(double d)
{
    ULONG hi, lo;

    if (!(d >= 1.0))
        return 0;
    if (d >= 18446744073709551616.0)
        return ~(U64)0;
    hi = (ULONG)(d / 4294967296.0);
    lo = (ULONG)(d - (double)hi * 4294967296.0);
    return ((U64)hi << 32) | lo;
}
S64 __fixdfdi(double d)         { return d < 0 ? -(S64)__fixunsdfdi(-d) : (S64)__fixunsdfdi(d); }
U64 __fixunssfdi(float f)       { return __fixunsdfdi(f); }
S64 __fixsfdi(float f)          { return __fixdfdi(f); }

S64 PPCAdd64(S64 a, S64 b)      { return a + b; }
S64 PPCSub64(S64 a, S64 b)      { return a - b; }
S64 PPCNeg64(S64 a)             { return -a; }
int PPCCmp64(S64 a, S64 b)      { return a == b ? 0 : a > b ? 1 : -1; }
S64 PPCMulu64(S64 a, S64 b)     { return (S64)((U64)a * (U64)b); }
S64 PPCMuls64(S64 a, S64 b)     { return a * b; }
S64 PPCDivu64(S64 a, S64 b)     { return (S64)__udivdi3(a, b); }
S64 PPCDivs64(S64 a, S64 b)     { return __divdi3(a, b); }
S64 PPCModu64(S64 a, S64 b)     { return (S64)__umoddi3(a, b); }
S64 PPCMods64(S64 a, S64 b)     { return __moddi3(a, b); }
S64 PPCLsl64(U64 a, unsigned n) { return (S64)(a << n); }
S64 PPCLsr64(U64 a, unsigned n) { return (S64)(a >> n); }
S64 PPCAsl64(S64 a, unsigned n) { return (S64)((U64)a << n); }
S64 PPCAsr64(S64 a, unsigned n) { return a >> n; }
S64 PPCOr64(U64 a, U64 b)       { return (S64)(a | b); }
S64 PPCXor64(U64 a, U64 b)      { return (S64)(a ^ b); }
S64 PPCAnd64(U64 a, U64 b)      { return (S64)(a & b); }
S64 PPCDivRem64(S64 a, S64 b, S64 *rem)
{
    if (rem)
        *rem = __moddi3(a, b);
    return __divdi3(a, b);
}

/* the same with pointers, for compilers without a 64-bit type: the result replaces the first value */
void PPCAdd64p(S64 *a, S64 *b)  { *a += *b; }
void PPCSub64p(S64 *a, S64 *b)  { *a -= *b; }
void PPCNeg64p(S64 *a)          { *a = -*a; }
int PPCCmp64p(S64 *a, S64 *b)   { return PPCCmp64(*a, *b); }
void PPCMulu64p(S64 *a, S64 *b) { *a = PPCMulu64(*a, *b); }
void PPCMuls64p(S64 *a, S64 *b) { *a = *a * *b; }
void PPCDivu64p(S64 *a, S64 *b) { *a = PPCDivu64(*a, *b); }
void PPCDivs64p(S64 *a, S64 *b) { *a = __divdi3(*a, *b); }
void PPCModu64p(S64 *a, S64 *b) { *a = PPCModu64(*a, *b); }
void PPCMods64p(S64 *a, S64 *b) { *a = __moddi3(*a, *b); }
void PPCLsl64p(U64 *a, unsigned n) { *a <<= n; }
void PPCLsr64p(U64 *a, unsigned n) { *a >>= n; }
void PPCAsl64p(S64 *a, unsigned n) { *a = (S64)((U64)*a << n); }
void PPCAsr64p(S64 *a, unsigned n) { *a >>= n; }
void PPCOr64p(U64 *a, U64 *b)   { *a |= *b; }
void PPCXor64p(U64 *a, U64 *b)  { *a ^= *b; }
void PPCAnd64p(U64 *a, U64 *b)  { *a &= *b; }
void PPCDivRem64p(S64 *a, S64 *b, S64 *rem)
{
    S64 q = __divdi3(*a, *b);

    if (rem)
        *rem = __moddi3(*a, *b);
    *a = q;
}

/* ---- timer objects: the measuring kind only. A tick is a microsecond of the kernel's clock. ---- */

#define K_GETSYSTIME    (-682)
#define TIMER_MAGIC     0x50555449u             /* 'PUTI' */
#define PPCTIMERTAG_ERROR        0x80024000u
#define PPCTIMERTAG_CPU          0x80024001u
#define PPCTIMERTAG_50HZ         0x80024002u
#define PPCTIMERTAG_START        0x80024011u
#define PPCTIMERTAG_STOP         0x80024012u
#define PPCTIMERTAG_TICKSPERSEC  0x80024013u
#define PPCTIMERTAG_CURRENTTICKS 0x80024014u
#define PPCTIMERTAG_DIFFTICKS    0x80024015u
#define PPCTIMERTAG_DIFFMICRO    0x80024016u
#define PPCTIMERTAG_DIFFSECS     0x80024017u
#define PPCTIMERTAG_DIFFMINS     0x80024018u
#define PPCTIMERTAG_DIFFHOURS    0x80024019u
#define PPCTIMERTAG_DIFFDAYS     0x8002401Au

struct PTimer {
    ULONG magic;
    U64 start, stop;
};

static U64 now_micros(void)
{
    ULONG tv[2];

    KERNEL(K_GETSYSTIME, void (*)(void *, ULONG *))(PPCKernelBase, tv);
    return (U64)tv[0] * 1000000u + tv[1];
}

void *PPCCreateTimerObject(struct PTag *tags)
{
    ULONG *error = (ULONG *)PPCGetTagData(PPCTIMERTAG_ERROR, 0, tags);
    struct PTimer *t = 0;

    if (!PPCFindTagItem(PPCTIMERTAG_50HZ, tags))        /* the notifying kind is not there */
        t = PPCAllocVec(sizeof(*t), 0x10001);
    if (t) {
        t->magic = TIMER_MAGIC;
        t->start = t->stop = now_micros();
    }
    if (error)
        *error = t ? 0 : 1;
    return t;
}

void PPCDeleteTimerObject(struct PTimer *t)
{
    if (t && t->magic == TIMER_MAGIC) {
        t->magic = 0;
        PPCFreeVec(t);
    }
}

void PPCSetTimerObject(struct PTimer *t, ULONG tag, U64 *value)
{
    (void)value;
    if (!t || t->magic != TIMER_MAGIC)
        return;
    if (tag == PPCTIMERTAG_START)
        t->start = now_micros();
    else if (tag == PPCTIMERTAG_STOP)
        t->stop = now_micros();
}

void PPCGetTimerObject(struct PTimer *t, ULONG tag, U64 *result)
{
    U64 diff;

    if (!t || t->magic != TIMER_MAGIC || !result)
        return;
    diff = t->stop - t->start;
    switch (tag) {
    case PPCTIMERTAG_TICKSPERSEC:  *result = 1000000u; break;
    case PPCTIMERTAG_START:        *result = t->start; break;
    case PPCTIMERTAG_STOP:         *result = t->stop; break;
    case PPCTIMERTAG_CURRENTTICKS: *result = now_micros(); break;
    case PPCTIMERTAG_DIFFTICKS:
    case PPCTIMERTAG_DIFFMICRO:    *result = diff; break;
    case PPCTIMERTAG_DIFFSECS:     *result = __udivdi3(diff, 1000000u); break;
    case PPCTIMERTAG_DIFFMINS:     *result = __udivdi3(diff, 60000000u); break;
    case PPCTIMERTAG_DIFFHOURS:    *result = __udivdi3(diff, 3600000000ULL); break;
    case PPCTIMERTAG_DIFFDAYS:     *result = __udivdi3(diff, 86400000000ULL); break;
    }
}

