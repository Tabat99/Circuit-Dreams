/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Crystal oscillator and load-capacitance runtime state. */
typedef struct {double vc,z,v,ic,dt,f[2][2],old[2],next[2];} CdCrystalState;
