/* SPDX-License-Identifier: LGPL-2.1-only */
/*
 * Loader for relocatable PowerPC ELF objects (the PowerUP program format).
 * Copyright (C) 2026 SpeedUP PPC 1200 project
 *
 * Plain C without any operating system call, so that the same file runs inside ppc.library and in the
 * host test. Format facts are from the published PowerUP developer documentation and the ELF / PowerPC
 * System V ABI documents.
 */
#ifndef PPCLIB_ELFLOAD_H
#define PPCLIB_ELFLOAD_H

typedef unsigned int elf_u32;                 /* 32 bits with m68k-amigaos-gcc and on the test host */

#define ELF_OK        0
#define ELF_E_FORMAT  1                       /* not a relocatable 32-bit big-endian PowerPC object, or damaged */
#define ELF_E_MEMORY  2
#define ELF_E_SYMBOL  3                       /* a used symbol is not known; its name is in fail_name */
#define ELF_E_RELOC   4                       /* relocation kind not supported; the kind is in fail_info */
#define ELF_E_RANGE   5                       /* a branch does not reach its target */

struct elf_ops {
    void *ctx;
    void *(*tmp_alloc)(void *ctx, elf_u32 size);
    void (*tmp_free)(void *ctx, void *mem, elf_u32 size);
    /* cleared memory the PowerPC can execute: where we write (host) and the address the PowerPC sees (addr) */
    int (*image_alloc)(void *ctx, elf_u32 size, unsigned char **host, elf_u32 *addr);
    elf_u32 (*resolve)(void *ctx, const char *name);                       /* 0 = not known */
    void (*define)(void *ctx, const char *name, elf_u32 addr);             /* optional: every global symbol the object defines */
    void (*placed)(void *ctx, int kind, const char *name, elf_u32 addr, elf_u32 size);  /* optional: 's' section, 'c' common, 'g' gate */
    void (*missing)(void *ctx, const char *name);                          /* optional: after ELF_E_SYMBOL, every symbol nothing knows */
};

struct elf_object {
    unsigned char *image;
    elf_u32 addr;                             /* address of the image as the PowerPC sees it */
    elf_u32 size;
    elf_u32 entry;
    elf_u32 fail_info;
    char fail_name[40];
};

int elf_load(const unsigned char *file, elf_u32 len, const struct elf_ops *ops, struct elf_object *obj);

#endif
