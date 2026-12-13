/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Scope scale validation and display range calculations. */
#ifndef ED_SCOPE_SCALE_H
#define ED_SCOPE_SCALE_H
#include <math.h>
#include <stdbool.h>
#define ED_SCOPE_VERTICAL_DIVISIONS 4
/* Bounds keep the displayed range finite and distinguishable at either centre. */
static inline bool ed_scope_scale_valid(double volts_per_div,double centre) {
 return isfinite(volts_per_div)&&volts_per_div>=1e-6&&volts_per_div<=1e6 &&
        isfinite(centre)&&fabs(centre)<=1e6;
}
/* Determine the visible voltage range for the scope display. */
static inline void ed_scope_scale_range(double volts_per_div,double centre,double *lo,double *hi) {
 double half=volts_per_div*(ED_SCOPE_VERTICAL_DIVISIONS/2.0);
 *lo=centre-half;*hi=centre+half;
}
#endif
