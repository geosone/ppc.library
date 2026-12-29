/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 SpeedUP PPC 1200 project */
/* LoadPPCLib [NAME <file>] [CLOSE] [QUIET]
 *
 * Opens ppc.library so that PowerPC ELF programs start from Shell and Workbench like other programs; meant
 * for the start-up sequence, after ENV: is set up. Without CLOSE the library stays open and "Avail FLUSH"
 * cannot remove it; with CLOSE it is closed again at once and stays only until memory is flushed.
 * NAME gives another file than LIBS:ppc.library. Return code 0, or 10 when the library does not open. */
#include <exec/types.h>
#include <exec/libraries.h>
#include <dos/dos.h>
#include <dos/rdargs.h>
#include <proto/exec.h>
#include <proto/dos.h>

static const char version[] __attribute__((used)) = "$VER: LoadPPCLib 1.0 (29.12.2026) SpeedUP PPC 1200 project";

int main(void)
{
    LONG args[3] = { 0, 0, 0 };
    struct RDArgs *rd = ReadArgs((STRPTR)"NAME/K,CLOSE/S,QUIET/S", args, NULL);
    struct Library *base;
    int rc = RETURN_ERROR;

    if (!rd) {
        PrintFault(IoErr(), (STRPTR)"LoadPPCLib");
        return RETURN_ERROR;
    }
    base = OpenLibrary(args[0] ? (STRPTR)args[0] : (STRPTR)"ppc.library", 46);
    if (base) {
        if (!args[2])
            Printf((STRPTR)"ppc.library %ld.%ld is in memory\n", (LONG)base->lib_Version, (LONG)base->lib_Revision);
        if (args[1])
            CloseLibrary(base);
        rc = RETURN_OK;
    } else if (!args[2])
        Printf((STRPTR)"LoadPPCLib: ppc.library does not open\n");
    FreeArgs(rd);
    return rc;
}
