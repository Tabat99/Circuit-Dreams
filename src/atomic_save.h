/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Platform-specific finalisation of an atomic file replacement. */
#ifndef CD_ATOMIC_SAVE_H
#define CD_ATOMIC_SAVE_H
#include <stdio.h>
#include <stdbool.h>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

/* The caller exclusively creates temporary in the destination directory. */
static bool cd_finish_save(FILE *stream, const char *temporary,
                           const char *destination, bool ok) {
    if (fclose(stream)) ok = false;
    if (ok) {
#ifdef _WIN32
        ok = MoveFileExA(temporary, destination,
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
        ok = rename(temporary, destination) == 0;
#endif
    }
    if (!ok) remove(temporary);
    return ok;
}
#endif
