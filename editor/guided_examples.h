/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Public editor interface for the embedded guided example catalogue. */
#ifndef ED_GUIDED_EXAMPLES_H
#define ED_GUIDED_EXAMPLES_H
#include "document.h"
/* Lesson arguments are zero-based menu indices, ordered by filename number.
   Numbers 1..99 may have gaps; the count is generated from the source folder. */
unsigned ed_guided_count(void);
unsigned ed_guided_number(unsigned lesson);
const char *ed_guided_title(unsigned lesson);
/* Loads a fresh editable example; failure leaves doc unchanged. */
bool ed_guided_build(unsigned lesson, EdDocument *doc, char *error, size_t capacity);
#endif
