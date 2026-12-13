/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Shared lock for read-modify-write preference transactions. */
#ifndef ED_SETTINGS_LOCK_H
#define ED_SETTINGS_LOCK_H
#include "recovery_lock.h"
#include <stdio.h>

/* Use a stable sidecar because replacement changes the settings file inode. */
static EdRecoveryLock settings_lock(const char *path) {
    char lock_path[ED_PATH_MAX + 16];
    if (!path || !*path) return ED_RECOVERY_UNLOCKED;
    int length = snprintf(lock_path, sizeof lock_path, "%s.lock", path);
    if (length < 0 || (size_t)length >= sizeof lock_path)
        return ED_RECOVERY_UNLOCKED;
    return recovery_lock(lock_path);
}
#endif
