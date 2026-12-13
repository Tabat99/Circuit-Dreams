/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Time-weighted RMS buckets integrate every solver observation, avoiding aliasing
   from taking one instantaneous sample per display bin. At most 257 bins are
   touched per observation, even after a large time jump. */
static void lmeter_sample(cd_circuit*c) {
 CdElectrical*e=c->electrical;
 for(unsigned n=0;n<c->circuit.nodes;n++) {
  if(!e->meter_mode[n])continue;
  CdMeter*s=&e->meter[n];double now=c->runtime.time,v;
  if(!le_meter_value(c,n,&v)||!isfinite(v)){memset(s,0,sizeof*s);continue;}
  if(!s->observed){s->observed=true;s->last=v;s->last_time=now;continue;}
  double dt=now-s->last_time,span=e->meter_span[n],width=span/256;
  if(dt<0){memset(s,0,sizeof*s);continue;}
  if(dt>span){double last=s->last;memset(s,0,sizeof*s);s->observed=true;s->last=last;dt=span;}
  for(unsigned work=0;dt>0&&work<257;work++) {
   double h=fmin(dt,width-s->part_time);
   s->part+=s->last*h;s->part_sq+=s->last*s->last*h;s->part_time+=h;dt-=h;
   if(s->part_time>=width*(1-1e-12)) {
    if(s->used==256){s->sum-=s->bins[s->head];s->sum_sq-=s->squares[s->head];s->used--;}
    s->bins[s->head]=s->part;s->squares[s->head]=s->part_sq;s->sum+=s->part;s->sum_sq+=s->part_sq;
    s->head=(s->head+1)%256;s->used++;s->part=s->part_sq=s->part_time=0;
   }
  }
  s->last=v;s->last_time=now;
 }
}
