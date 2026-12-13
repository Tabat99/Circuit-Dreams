/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Reference designator categories and editing operations. */
#ifndef ED_DESIGNATORS_H
#define ED_DESIGNATORS_H
#include "document.h"
#define ED_PREFIX_COUNT 14
#define ED_DESIGNATOR_BYTES 16
typedef enum { ED_REF_R, ED_REF_RN, ED_REF_C, ED_REF_L, ED_REF_D, ED_REF_Q,
 ED_REF_IC, ED_REF_SW, ED_REF_J, ED_REF_BT, ED_REF_X, ED_REF_F, ED_REF_M, ED_REF_T } EdRefCategory;
typedef struct { char value[ED_PREFIX_COUNT][3]; } EdPrefixes;
typedef struct { unsigned missing, duplicates, mismatched; } EdRefIssues;
enum { ED_REF_FILL=1, ED_REF_ALIGN=2, ED_REF_DEDUP=4 };
enum { ED_REF_ALL=-1, ED_REF_RESISTORS_ONLY=ED_PREFIX_COUNT, ED_REF_POTS_ONLY,
       ED_REF_BUS_ONLY, ED_REF_ISOLATED_ONLY, ED_REF_FILTER_COUNT };
const char *ed_prefix_key(unsigned category);
const char *ed_prefix_label(unsigned category);
const char *ed_ref_filter_label(int filter);
void ed_prefix_defaults(EdPrefixes *p);
bool ed_prefix_validate(EdPrefixes *p, char *error, size_t cap);
bool ed_prefix_parse(EdPrefixes *p, const char *text, char *error, size_t cap);
void ed_prefix_use(const EdPrefixes *p);
const EdPrefixes *ed_prefix_current(void);
int ed_ref_category(cd_type type);
bool ed_ref_normalize(const char *text, char out[ED_DESIGNATOR_BYTES]);
bool ed_ref_next(EdDocument *d, unsigned node, char *error, size_t cap);
bool ed_ref_assign(EdDocument *d, unsigned node, const char *text, char *error, size_t cap);
bool ed_ref_validate(const EdDocument *d, char *error, size_t cap);
EdRefIssues ed_ref_issues(const EdDocument *d);
bool ed_ref_repair(EdDocument *d, unsigned flags, char *error, size_t cap);
bool ed_ref_renumber(EdDocument *d, int filter, char *error, size_t cap);
#endif
