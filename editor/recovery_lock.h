/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Platform-specific advisory file locks for editor recovery and settings. */
#ifndef ED_RECOVERY_LOCK_H
#define ED_RECOVERY_LOCK_H
/* OS locks disappear on process exit, including crashes. Lock files may remain. */
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
typedef HANDLE EdRecoveryLock;
#define ED_RECOVERY_UNLOCKED INVALID_HANDLE_VALUE
/* Acquire the operating system lock for an emergency save. */
static EdRecoveryLock recovery_lock(const char *path) {
  return CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL,
                     OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
}
/* Release the operating system lock for an emergency save. */
static void recovery_unlock(EdRecoveryLock lock) { CloseHandle(lock); }
#else
#include <sys/file.h>
#include <fcntl.h>
#include <unistd.h>
typedef int EdRecoveryLock;
#define ED_RECOVERY_UNLOCKED (-1)
/* Acquire the operating system lock for an emergency save. */
static EdRecoveryLock recovery_lock(const char *path) {
  int fd = open(path, O_CREAT | O_RDWR, 0600);
  if (fd >= 0 && flock(fd, LOCK_EX | LOCK_NB)) { close(fd); return -1; }
  return fd;
}
/* Release the operating system lock for an emergency save. */
static void recovery_unlock(EdRecoveryLock lock) { close(lock); }
#endif
#endif
