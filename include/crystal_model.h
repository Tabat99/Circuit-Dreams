/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Crystal resonator parameters and conversion helpers. */
#ifndef CD_CRYSTAL_MODEL_H
#define CD_CRYSTAL_MODEL_H
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
/* Butterworth-Van Dyke equivalent: series Rm,Lm,Cm in parallel with C0.
   Frequency is specified at load CL; Lm is derived from that frequency. */
typedef struct { double rm,cm,c0,cl; } cd_crystal_model;
/* Return default crystal parameters. */
static inline cd_crystal_model cd_crystal_default(double hz){
 cd_crystal_model m=hz<1e6?(cd_crystal_model){55000,3.7e-15,1.2e-12,6e-12}:(cd_crystal_model){50,10e-15,3e-12,12e-12};return m;
}
/* Check whether the crystal meets its limits. */
static inline bool cd_crystal_valid(const cd_crystal_model*m){return m&&isfinite(m->rm)&&m->rm>0&&m->rm<=1e9&&isfinite(m->cm)&&m->cm>=1e-18&&m->cm<=1e-9&&isfinite(m->c0)&&m->c0>=1e-15&&m->c0<=1e-6&&isfinite(m->cl)&&m->cl>=0&&m->cl<=1e-6;}
/* Calculate the series-resonant frequency from the load frequency and capacitances. */
static inline double cd_crystal_series_hz(double hz,const cd_crystal_model*m){return hz/sqrt(1+m->cm/(m->c0+m->cl));}
/* Return the crystal inductance. */
static inline double cd_crystal_inductance(double hz,const cd_crystal_model*m){double w=6.283185307179586*cd_crystal_series_hz(hz,m);return 1/(w*w*m->cm);}
/* Write the crystal. */
static inline bool cx_write(FILE*f,unsigned n,const cd_crystal_model*m){return fprintf(f,"crystal-model %u %.17g %.17g %.17g %.17g\n",n,m->rm,m->cm,m->c0,m->cl)>0;}
#endif
