/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* GNU ld wrapper: keep tmpfile snapshots inside this run's private directory. */
#include <stdio.h>
const char *cd_test_directory;
#ifdef CD_TEST_WRAP_TMPFILE
FILE *__wrap_tmpfile(void) {
 static unsigned sequence;char path[4096];
 int n=snprintf(path,sizeof path,"%s/snapshot-%u.tmp",cd_test_directory,sequence++);
 if(n<0||(size_t)n>=sizeof path)return NULL;
 FILE *f=fopen(path,"w+bx");if(f)remove(path);return f;
}
#endif
