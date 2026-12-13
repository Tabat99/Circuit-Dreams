/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Circuit diagnostic types and entry points shared by the editor. */
#ifndef ED_CIRCUIT_CHECK_H
#define ED_CIRCUIT_CHECK_H
#include "document.h"
#define ED_CHECK_MAX 512
typedef enum { ED_CHECK_ERROR, ED_CHECK_WARNING, ED_CHECK_INFO } EdCheckSeverity;
typedef struct {
    EdCheckSeverity severity;
    int node, wire; /* -1 means no specific location */
    char text[192];
} EdCheckFinding;
typedef struct {
    unsigned count, errors, warnings, information, omitted;
    EdCheckFinding finding[ED_CHECK_MAX];
} EdCheckReport;
/* Read-only initial-state check. Does not step or replace the live circuit. */
void ed_circuit_check(const EdDocument *doc, EdCheckReport *report);
/* Append reference-section diagnostics for the current switch positions.
   Supply-only sections are informational; sections containing loads warn. */
void ed_ground_check(const EdDocument *, const cd_circuit *, EdCheckReport *);
bool ed_check_duplicate_wire(const EdWire *a, const EdWire *b);
bool ed_check_segment_overlap(EdPoint a, EdPoint b, EdPoint c, EdPoint d);
#endif
