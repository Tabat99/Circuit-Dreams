/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Design-title limits and validation. */
#ifndef ED_DESIGN_TITLE_H
#define ED_DESIGN_TITLE_H
#include <stdbool.h>
#include <stddef.h>
#define ED_TITLE_MAX 72
/* Empty is valid. Require termination within the bound and printable ASCII. */
static inline bool ed_title_valid(const char *title) {
  if (!title) return false;
  for (size_t i=0;i<=ED_TITLE_MAX;++i) {
    unsigned char ch=(unsigned char)title[i];
    if (!ch) return true;
    if (i==ED_TITLE_MAX || ch<32 || ch>126) return false;
  }
  return false;
}
#endif
