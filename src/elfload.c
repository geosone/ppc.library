/* SPDX-License-Identifier: LGPL-2.1-only */
/*
 * Loader for relocatable PowerPC ELF objects (the PowerUP program format).
 * Copyright (C) 2026 SpeedUP PPC 1200 project
 *
 * What it does:
 *  - all sections that take memory go into one block, in the order of the section table, so that
 *    branches between them reach;
 *  - common symbols get their space behind the sections;
 *  - a branch to a symbol outside the object that is further away than a branch reaches goes through a
 *    gate behind the commons (load the address into r12, jump through the count register);
 *  - relocation kinds: NONE, ADDR32, ADDR16, ADDR16_LO, ADDR16_HI, ADDR16_HA, REL24, REL32, in sections
 *    with and without explicit addends;
 *  - entry: start of ".text", or four bytes later when the first word there is not an instruction (its
 *    top six bits are zero) - the PowerUP start files put a word in front of the code.
 * The caller flushes the instruction cache for the block.
 */
#include "elfload.h"

#define RD16(p) (((elf_u32)(p)[0] << 8) | (p)[1])
#define RD32(p) (((elf_u32)(p)[0] << 24) | ((elf_u32)(p)[1] << 16) | ((elf_u32)(p)[2] << 8) | (p)[3])
#define NONE 0xFFFFFFFFU
#define SHN_ABS 0xFFF1
#define SHN_COMMON 0xFFF2
#define GATE_SIZE 16

static void wr16(unsigned char *p, elf_u32 v) { p[0] = v >> 8; p[1] = v; }
static void wr32(unsigned char *p, elf_u32 v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }

static elf_u32 align_up(elf_u32 v, elf_u32 a)
{
    if (a < 4)
        a = 4;
    while (v % a)
        v++;
    return v;
}

struct ctx {
    const unsigned char *f;
    elf_u32 len;
    const struct elf_ops *ops;
    struct elf_object *obj;
    const unsigned char *sh;                  /* section table */
    elf_u32 shnum, shentsize;
    const unsigned char *sym;                 /* symbol table */
    elf_u32 nsym;
    const unsigned char *str;                 /* its names */
    elf_u32 strsize;
    const unsigned char *shstr;
    elf_u32 shstrsize;
    elf_u32 *sec_off;                         /* per section: offset in the image or NONE */
    elf_u32 *sym_val;                         /* per symbol: address */
    elf_u32 *sym_gate;                        /* per symbol: address of its gate or 0 */
    unsigned char *sym_state;                 /* per symbol: 0 not looked at, 1 address known, 2 not known */
    elf_u32 gate_off, gates_used, gates;
};

static const char *name_at(const unsigned char *tab, elf_u32 size, elf_u32 off)
{
    elf_u32 i;

    if (!tab || off >= size)
        return "";
    for (i = off; i < size; i++)
        if (!tab[i])
            return (const char *)tab + off;
    return "";
}

static int same(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static const unsigned char *section(struct ctx *c, elf_u32 i) { return c->sh + i * c->shentsize; }

static int fail_symbol(struct ctx *c, const char *name)
{
    int i;

    for (i = 0; i < (int)sizeof(c->obj->fail_name) - 1 && name[i]; i++)
        c->obj->fail_name[i] = name[i];
    c->obj->fail_name[i] = 0;
    return ELF_E_SYMBOL;
}

/* address of symbol n; ELF_E_SYMBOL when nothing knows it */
static int symbol(struct ctx *c, elf_u32 n, elf_u32 *value)
{
    const unsigned char *s;
    elf_u32 shndx;
    const char *name;

    if (n >= c->nsym)
        return ELF_E_FORMAT;
    s = c->sym + n * 16;
    name = name_at(c->str, c->strsize, RD32(s));
    if (!c->sym_state[n]) {
        shndx = RD16(s + 14);
        c->sym_state[n] = 1;
        if (n == 0)
            c->sym_val[n] = 0;
        else if (shndx == 0) {
            c->sym_val[n] = c->ops->resolve(c->ops->ctx, name);
            if (!c->sym_val[n] && (s[12] >> 4) != 2)        /* a weak symbol may stay 0 */
                c->sym_state[n] = 2;
        } else if (shndx == SHN_ABS)
            c->sym_val[n] = RD32(s + 4);
        else if (shndx == SHN_COMMON)
            ;                                               /* placed before */
        else if (shndx < c->shnum && c->sec_off[shndx] != NONE)
            c->sym_val[n] = c->obj->addr + c->sec_off[shndx] + RD32(s + 4);
        else
            c->sym_state[n] = 2;
    }
    if (c->sym_state[n] == 2)
        return fail_symbol(c, name);
    *value = c->sym_val[n];
    return ELF_OK;
}

static int gate(struct ctx *c, elf_u32 n, elf_u32 target, elf_u32 *addr)
{
    unsigned char *g;

    if (RD16(c->sym + n * 16 + 14) != 0)
        return ELF_E_RANGE;                                 /* only symbols from outside have a gate */
    if (!c->sym_gate[n]) {
        if (c->gates_used >= c->gates)
            return ELF_E_RANGE;
        g = c->obj->image + c->gate_off + c->gates_used * GATE_SIZE;
        wr32(g, 0x3D800000 | (target >> 16));               /* lis r12,hi */
        wr32(g + 4, 0x618C0000 | (target & 0xFFFF));        /* ori r12,r12,lo */
        wr32(g + 8, 0x7D8903A6);                            /* mtctr r12 */
        wr32(g + 12, 0x4E800420);                           /* bctr */
        c->sym_gate[n] = c->obj->addr + c->gate_off + c->gates_used * GATE_SIZE;
        if (c->ops->placed)
            c->ops->placed(c->ops->ctx, 'g', name_at(c->str, c->strsize, RD32(c->sym + n * 16)), c->sym_gate[n], GATE_SIZE);
        c->gates_used++;
    }
    *addr = c->sym_gate[n];
    return ELF_OK;
}

static int relocate(struct ctx *c, const unsigned char *rs)
{
    elf_u32 type = RD32(rs + 4), off = RD32(rs + 16), size = RD32(rs + 20), target = RD32(rs + 28);
    elf_u32 entsize = type == 4 ? 12 : 8, n, i, tsize, toff;
    int rc;

    if (target >= c->shnum || c->sec_off[target] == NONE)
        return ELF_OK;                                      /* for a section that is not loaded */
    if (off > c->len || size > c->len - off)
        return ELF_E_FORMAT;
    tsize = RD32(section(c, target) + 20);
    toff = c->sec_off[target];
    n = size / entsize;
    for (i = 0; i < n; i++) {
        const unsigned char *r = c->f + off + i * entsize;
        elf_u32 r_off = RD32(r), info = RD32(r + 4), kind = info & 0xFF, s, a, p, v, width;
        unsigned char *place;

        if (kind == 0)
            continue;
        width = (kind == 1 || kind == 10 || kind == 26) ? 4 : 2;
        if (r_off > tsize || width > tsize - r_off)
            return ELF_E_FORMAT;
        place = c->obj->image + toff + r_off;
        p = c->obj->addr + toff + r_off;
        if (type == 4)
            a = RD32(r + 8);
        else if (kind == 1 || kind == 26)
            a = RD32(place);
        else if (kind == 10) {
            a = RD32(place) & 0x03FFFFFC;
            if (a & 0x02000000)
                a |= 0xFC000000;
        } else {
            a = RD16(place);
            if (a & 0x8000)
                a |= 0xFFFF0000;
        }
        rc = symbol(c, info >> 8, &s);
        if (rc)
            return rc;
        v = s + a;
        switch (kind) {
        case 1: wr32(place, v); break;                      /* ADDR32 */
        case 3: wr16(place, v); break;                      /* ADDR16 */
        case 4: wr16(place, v); break;                      /* ADDR16_LO */
        case 5: wr16(place, v >> 16); break;                /* ADDR16_HI */
        case 6: wr16(place, (v + 0x8000) >> 16); break;     /* ADDR16_HA */
        case 10: {                                          /* REL24 */
            elf_u32 d = v - p;

            if ((d & 0xFE000000) != 0 && (d & 0xFE000000) != 0xFE000000) {
                if (a)
                    return ELF_E_RANGE;
                rc = gate(c, info >> 8, s, &v);
                if (rc)
                    return rc;
                d = v - p;
                if ((d & 0xFE000000) != 0 && (d & 0xFE000000) != 0xFE000000)
                    return ELF_E_RANGE;
            }
            wr32(place, (RD32(place) & 0xFC000003) | (d & 0x03FFFFFC));
            break;
        }
        case 26: wr32(place, v - p); break;                 /* REL32 */
        default:
            c->obj->fail_info = kind;
            return ELF_E_RELOC;
        }
    }
    return ELF_OK;
}

static int load(struct ctx *c)
{
    const unsigned char *f = c->f;
    elf_u32 len = c->len, shoff, shstrndx, i, total = 0, machine, text = NONE, exec = NONE;
    int rc;

    if (len < 52 || f[0] != 0x7F || f[1] != 'E' || f[2] != 'L' || f[3] != 'F' || f[4] != 1 || f[5] != 2)
        return ELF_E_FORMAT;
    machine = RD16(f + 18);
    if (RD16(f + 16) != 1 || (machine != 20 && machine != 17 && machine != 0x9025))
        return ELF_E_FORMAT;
    shoff = RD32(f + 32);
    c->shentsize = RD16(f + 46);
    c->shnum = RD16(f + 48);
    shstrndx = RD16(f + 50);
    if (c->shentsize < 40 || !c->shnum || c->shnum >= 0xFF00 || shoff > len || c->shnum * c->shentsize > len - shoff)
        return ELF_E_FORMAT;
    c->sh = f + shoff;
    if (shstrndx < c->shnum) {
        const unsigned char *s = section(c, shstrndx);

        if (RD32(s + 16) <= len && RD32(s + 20) <= len - RD32(s + 16)) {
            c->shstr = f + RD32(s + 16);
            c->shstrsize = RD32(s + 20);
        }
    }
    c->sec_off = c->ops->tmp_alloc(c->ops->ctx, c->shnum * 4);
    if (!c->sec_off)
        return ELF_E_MEMORY;
    /* where each section goes; find the symbol table */
    for (i = 0; i < c->shnum; i++) {
        const unsigned char *s = section(c, i);
        elf_u32 type = RD32(s + 4), flags = RD32(s + 8), off = RD32(s + 16), size = RD32(s + 20);

        c->sec_off[i] = NONE;
        if (type != 8 && (off > len || size > len - off))
            return ELF_E_FORMAT;
        if ((flags & 2) && (type == 1 || type == 8) && size) {
            total = align_up(total, RD32(s + 32));
            c->sec_off[i] = total;
            total += size;
            if (same(name_at(c->shstr, c->shstrsize, RD32(s)), ".text") && text == NONE)
                text = i;
            if ((flags & 4) && exec == NONE)
                exec = i;
        }
        if (type == 2 && !c->sym) {
            elf_u32 link = RD32(s + 24);

            if (RD32(s + 36) != 16 || link >= c->shnum)
                return ELF_E_FORMAT;
            c->sym = f + off;
            c->nsym = size / 16;
            s = section(c, link);
            if (RD32(s + 16) > len || RD32(s + 20) > len - RD32(s + 16))
                return ELF_E_FORMAT;
            c->str = f + RD32(s + 16);
            c->strsize = RD32(s + 20);
        }
    }
    if (c->nsym) {
        c->sym_val = c->ops->tmp_alloc(c->ops->ctx, c->nsym * 4);
        c->sym_gate = c->ops->tmp_alloc(c->ops->ctx, c->nsym * 4);
        c->sym_state = c->ops->tmp_alloc(c->ops->ctx, c->nsym);
        if (!c->sym_val || !c->sym_gate || !c->sym_state)
            return ELF_E_MEMORY;
    }
    /* commons behind the sections, then one gate for every symbol from outside */
    for (i = 0; i < c->nsym; i++) {
        const unsigned char *s = c->sym + i * 16;
        elf_u32 shndx = RD16(s + 14);

        c->sym_val[i] = 0;
        c->sym_gate[i] = 0;
        c->sym_state[i] = 0;
        if (shndx == SHN_COMMON) {
            total = align_up(total, RD32(s + 4));
            c->sym_val[i] = total;                          /* offset for now */
            total += RD32(s + 8);
        } else if (shndx == 0 && i)
            c->gates++;
    }
    total = align_up(total, 4);
    c->gate_off = total;
    total += c->gates * GATE_SIZE;
    if (!total)
        return ELF_E_FORMAT;
    c->obj->size = total;
    if (c->ops->image_alloc(c->ops->ctx, total, &c->obj->image, &c->obj->addr))
        return ELF_E_MEMORY;
    for (i = 0; i < c->shnum; i++) {
        const unsigned char *s = section(c, i);
        elf_u32 size = RD32(s + 20), j;

        if (c->sec_off[i] == NONE)
            continue;
        if (RD32(s + 4) == 1) {
            const unsigned char *from = f + RD32(s + 16);
            unsigned char *to = c->obj->image + c->sec_off[i];

            for (j = 0; j < size; j++)
                to[j] = from[j];
        }
        if (c->ops->placed)
            c->ops->placed(c->ops->ctx, 's', name_at(c->shstr, c->shstrsize, RD32(s)), c->obj->addr + c->sec_off[i], size);
    }
    for (i = 0; i < c->nsym; i++)
        if (RD16(c->sym + i * 16 + 14) == SHN_COMMON) {
            c->sym_val[i] += c->obj->addr;
            c->sym_state[i] = 1;
            if (c->ops->placed)
                c->ops->placed(c->ops->ctx, 'c', name_at(c->str, c->strsize, RD32(c->sym + i * 16)), c->sym_val[i],
                               RD32(c->sym + i * 16 + 8));
        }
    for (i = 0; i < c->shnum; i++) {
        elf_u32 type = RD32(section(c, i) + 4);

        if (type == 4 || type == 9) {
            if (!c->sym)
                return ELF_E_FORMAT;
            rc = relocate(c, section(c, i));
            if (rc)
                return rc;
        }
    }
    if (text == NONE)
        text = exec;
    if (text == NONE)
        return ELF_E_FORMAT;
    c->obj->entry = c->obj->addr + c->sec_off[text];
    if (RD32(section(c, text) + 20) >= 8 && (RD32(c->obj->image + c->sec_off[text]) >> 26) == 0)
        c->obj->entry += 4;
    if (c->ops->define)
        for (i = 1; i < c->nsym; i++) {
            const unsigned char *s = c->sym + i * 16;
            elf_u32 shndx = RD16(s + 14), v;

            if ((s[12] >> 4) != 1 || (s[12] & 15) > 2 || shndx == 0)
                continue;                                   /* global data, code or untyped, defined here */
            if (symbol(c, i, &v) == ELF_OK)
                c->ops->define(c->ops->ctx, name_at(c->str, c->strsize, RD32(s)), v);
        }
    return ELF_OK;
}

int elf_load(const unsigned char *file, elf_u32 len, const struct elf_ops *ops, struct elf_object *obj)
{
    struct ctx c;
    unsigned char *z = (unsigned char *)&c;
    elf_u32 i;
    int rc;

    for (i = 0; i < sizeof(c); i++)
        z[i] = 0;
    obj->image = 0;
    obj->addr = obj->size = obj->entry = obj->fail_info = 0;
    obj->fail_name[0] = 0;
    c.f = file;
    c.len = len;
    c.ops = ops;
    c.obj = obj;
    rc = load(&c);
    if (rc == ELF_E_SYMBOL && ops->missing && c.sym && c.str)      /* name them all, not only the first one met */
        for (i = 1; i < c.nsym; i++) {
            const unsigned char *s = c.sym + i * 16;
            const char *name = name_at(c.str, c.strsize, RD32(s));

            if (RD16(s + 14) == 0 && (s[12] >> 4) != 2 && name[0] && !ops->resolve(ops->ctx, name))
                ops->missing(ops->ctx, name);
        }
    if (c.sec_off)
        ops->tmp_free(ops->ctx, c.sec_off, c.shnum * 4);
    if (c.sym_val)
        ops->tmp_free(ops->ctx, c.sym_val, c.nsym * 4);
    if (c.sym_gate)
        ops->tmp_free(ops->ctx, c.sym_gate, c.nsym * 4);
    if (c.sym_state)
        ops->tmp_free(ops->ctx, c.sym_state, c.nsym);
    return rc;
}
