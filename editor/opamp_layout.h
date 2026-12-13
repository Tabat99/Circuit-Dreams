/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Layout constants for the generic operational amplifier symbol. */
#ifndef ED_OPAMP_LAYOUT_H
#define ED_OPAMP_LAYOUT_H
/* Supply terminals share the signal-pin lattice: X is a multiple of 16,
   Y is 12 modulo 16. Keep rendering and pin geometry in agreement. */
#define ED_OPAMP_SUPPLY_X 64.0f
#define ED_OPAMP_SUPPLY_TOP 28.0f
#define ED_OPAMP_SUPPLY_BOTTOM 92.0f
/* Intersections with the triangle's sloping edges. */
#define ED_OPAMP_SUPPLY_TOP_EDGE 44.25f
#define ED_OPAMP_SUPPLY_BOTTOM_EDGE 75.75f
#endif
