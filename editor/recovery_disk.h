/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Platform-specific free-space checks for automatic recovery. */
#ifndef ED_RECOVERY_DISK_H
#define ED_RECOVERY_DISK_H
/* Return the fraction actually available to this user, not reserved free blocks. */
#ifndef _WIN32
#include <sys/statvfs.h>
#endif
/* Report available storage for the recovery directory. */
static bool recovery_disk_fraction(const char *directory,double *fraction) {
#ifdef _WIN32
  ULARGE_INTEGER available,total,free_bytes;
  wchar_t wide[ED_PATH_MAX];
  if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,directory,-1,wide,ED_PATH_MAX) ||
     !GetDiskFreeSpaceExW(wide,&available,&total,&free_bytes) || !total.QuadPart)return false;
  *fraction=(double)((long double)available.QuadPart/(long double)total.QuadPart);
#else
  struct statvfs space;
  if (statvfs(directory,&space) || !space.f_blocks) return false;
  *fraction=(double)((long double)space.f_bavail/(long double)space.f_blocks);
#endif
  return true;
}
#endif
