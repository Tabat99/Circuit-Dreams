/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Time-weighted RMS buckets integrate every solver observation, avoiding aliasing
   from taking one instantaneous sample per display bin. At most 257 bins are
   touched per observation, even after a large time jump. */
#define WINDING_RMS_SPAN 0.1

/* Integrate a reading over the same rolling window used by RMS meters. */
static void rms_sample(CdMeter *s, double now, double v, double span) {
  if(!isfinite(v)){memset(s,0,sizeof*s);return;}
  if(!s->observed){s->observed=true;s->last=v;s->last_time=now;return;}
  double dt=now-s->last_time,width=span/256;
  if(dt<0){memset(s,0,sizeof*s);return;}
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

/* Return the voltage difference across an isolated or grounded winding. */
static double winding_voltage(const cd_circuit *c, unsigned node, bool secondary) {
 const CdElectrical *e = c->electrical;
 int a = e->parent[le_pin(node, secondary, 0)];
 int b = e->parent[le_pin(node, secondary, 1)];
 if (e->unknown[a] || e->unknown[b])
  return NAN;
 return e->voltage[a] - e->voltage[b];
}

/* Sample configured meters and the two windings under inspection. */
static void lmeter_sample(cd_circuit *c) {
 CdElectrical *e = c->electrical;
 double now = c->runtime.time;
 for (unsigned n = 0; n < c->circuit.nodes; n++) {
  if (!e->meter_mode[n])
   continue;
  double value;
  bool valid = le_meter_value(c, n, &value);
  rms_sample(&e->meter[n], now, valid ? value : NAN, e->meter_span[n]);
 }
 if (e->rms_transformer && !e->fault && !e->power_off) {
  unsigned node = e->rms_transformer - 1;
  for (unsigned side = 0; side < 2; side++)
   rms_sample(&e->winding_rms[side], now, winding_voltage(c, node, side != 0),
              WINDING_RMS_SPAN);
 }
}

/* Read the complete time-weighted window, optionally excluding the DC mean. */
static bool rms_read(const CdMeter *s, double span, bool ac_only, double *value) {
 if (!s->observed || s->used < 256)
  return false;
 double fraction = s->part_time / (span / 256);
 double mean = (s->sum + s->part - fraction * s->bins[s->head]) / span;
 double square = (s->sum_sq + s->part_sq - fraction * s->squares[s->head]) / span;
 *value = sqrt(fmax(0, square - (ac_only ? mean * mean : 0)));
 return true;
}
