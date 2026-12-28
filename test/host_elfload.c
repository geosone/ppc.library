/* SPDX-License-Identifier: LGPL-2.1-only */
/*
 * Host test driver for the ELF loader of ppc.library.
 * Copyright (C) 2026 SpeedUP PPC 1200 project
 *
 * usage: host_elfload <object> <load address, hex> <image output file> [name=address ...]
 * Prints result, entry, and where sections, commons and gates went.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/elfload.h"

static int argc_g;
static char **argv_g;
static elf_u32 load_addr;

static void *t_alloc(void *c, elf_u32 size) { (void)c; return malloc(size); }
static void t_free(void *c, void *m, elf_u32 size) { (void)c; (void)size; free(m); }
static int i_alloc(void *c, elf_u32 size, unsigned char **host, elf_u32 *addr)
{
    (void)c;
    *host = calloc(1, size);
    *addr = load_addr;
    return *host == NULL;
}
static elf_u32 resolve(void *c, const char *name)
{
    int i;
    size_t n = strlen(name);

    (void)c;
    for (i = 4; i < argc_g; i++)
        if (!strncmp(argv_g[i], name, n) && argv_g[i][n] == '=')
            return (elf_u32)strtoul(argv_g[i] + n + 1, NULL, 16);
    return 0;
}
static void define(void *c, const char *name, elf_u32 addr) { (void)c; printf("define %s %08x\n", name, addr); }
static void placed(void *c, int kind, const char *name, elf_u32 addr, elf_u32 size)
{
    (void)c;
    printf("placed %c %s %08x %x\n", kind, name, addr, size);
}

int main(int argc, char **argv)
{
    struct elf_ops ops = { NULL, t_alloc, t_free, i_alloc, resolve, define, placed, 0 };
    struct elf_object obj;
    unsigned char *file;
    long len;
    FILE *f;
    int rc;

    if (argc < 4)
        return 2;
    argc_g = argc;
    argv_g = argv;
    load_addr = (elf_u32)strtoul(argv[2], NULL, 16);
    f = fopen(argv[1], "rb");
    if (!f)
        return 2;
    fseek(f, 0, SEEK_END);
    len = ftell(f);
    fseek(f, 0, SEEK_SET);
    file = malloc(len ? len : 1);
    if (fread(file, 1, len, f) != (size_t)len)
        return 2;
    fclose(f);
    rc = elf_load(file, (elf_u32)len, &ops, &obj);
    printf("result %d info %u name %s\n", rc, obj.fail_info, obj.fail_name);
    if (rc == ELF_OK) {
        printf("entry %08x size %x\n", obj.entry, obj.size);
        f = fopen(argv[3], "wb");
        fwrite(obj.image, 1, obj.size, f);
        fclose(f);
    }
    return rc;
}
