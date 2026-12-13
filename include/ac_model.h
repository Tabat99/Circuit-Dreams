/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Parameter models and LG1 records for AC sources, transformers, and meters. */
#ifndef CD_AC_MODEL_H
#define CD_AC_MODEL_H
#include <stdbool.h>
#include <math.h>
#include <stdio.h>
/* Voltage amplitude is peak, not peak-to-peak or RMS. Phase is degrees. */
typedef struct { double hz, peak, offset, phase, resistance; } cd_ac_model;
/* ratio = primary turns / secondary turns. Ls = Lp / ratio^2. */
typedef struct { double ratio, primary_h, primary_r, secondary_r, coupling; bool reversed; } cd_transformer_model;
/* Return default AC parameters. */
static inline cd_ac_model cd_ac_default(void) { cd_ac_model m={50,10,0,0,1};return m; }
/* Return default transformer parameters. */
static inline cd_transformer_model cd_transformer_default(void) { cd_transformer_model m={2,1,1,.25,.995,false};return m; }
/* Check whether the AC meets its limits. */
static inline bool cd_ac_valid(const cd_ac_model*m) {
 return m && isfinite(m->hz)&&m->hz>=.01&&m->hz<=100000 && isfinite(m->peak)&&m->peak>=0&&m->peak<=1000 && isfinite(m->offset)&&fabs(m->offset)<=1000 && isfinite(m->phase)&&fabs(m->phase)<=360 && isfinite(m->resistance)&&m->resistance>=.01&&m->resistance<=1e6;
}
/* Check whether the transformer meets its limits. */
static inline bool cd_transformer_valid(const cd_transformer_model*m) {
 return m && isfinite(m->ratio)&&m->ratio>=.01&&m->ratio<=100 && isfinite(m->primary_h)&&m->primary_h>=1e-6&&m->primary_h<=1000 && m->primary_h/(m->ratio*m->ratio)>=1e-9&&m->primary_h/(m->ratio*m->ratio)<=1e6 && isfinite(m->primary_r)&&m->primary_r>=.01&&m->primary_r<=1e6 && isfinite(m->secondary_r)&&m->secondary_r>=.01&&m->secondary_r<=1e6 && isfinite(m->coupling)&&m->coupling>=0&&m->coupling<=.9999 && (1-m->coupling)*fmin(m->primary_h/m->primary_r,(m->primary_h/(m->ratio*m->ratio))/m->secondary_r)>=32e-9;
}
/* Write the AC source. */
static inline bool ca_write(FILE*f,unsigned n,const cd_ac_model*m){return fprintf(f,"ac-source %u %.17g %.17g %.17g %.17g %.17g\n",n,m->hz,m->peak,m->offset,m->phase,m->resistance)>0;}
/* Write the transformer. */
static inline bool ct_write(FILE*f,unsigned n,const cd_transformer_model*m){return fprintf(f,"transformer %u %.17g %.17g %.17g %.17g %.17g %u\n",n,m->ratio,m->primary_h,m->primary_r,m->secondary_r,m->coupling,m->reversed)>0;}
/* Read the AC source into caller-provided storage. */
static inline bool ca_read(cd_ac_model*m,const char*s){unsigned n;char tail;return sscanf(s,"ac-source %u %lf %lf %lf %lf %lf %c",&n,&m->hz,&m->peak,&m->offset,&m->phase,&m->resistance,&tail)==6&&cd_ac_valid(m);}
/* Read the transformer into caller-provided storage. */
static inline bool ct_read(cd_transformer_model*m,const char*s){unsigned n,r;char tail;if(sscanf(s,"transformer %u %lf %lf %lf %lf %lf %u %c",&n,&m->ratio,&m->primary_h,&m->primary_r,&m->secondary_r,&m->coupling,&r,&tail)!=7||r>1)return false;m->reversed=r!=0;return cd_transformer_valid(m);}
/* Read the meter into caller-provided storage. */
static inline bool cm_read(unsigned*mode,double*span,const char*s){unsigned n;char tail;return sscanf(s,"meter-mode %u %u %lf %c",&n,mode,span,&tail)==3&&*mode<=2&&isfinite(*span)&&*span>=.0001&&*span<=1000;}
/* Write the meter. */
static inline bool cm_write(FILE*f,unsigned n,unsigned mode,double span){return fprintf(f,"meter-mode %u %u %.17g\n",n,mode,span)>0;}
#endif
