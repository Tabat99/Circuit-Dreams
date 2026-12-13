/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Electrical and logic simulation of the LM319 comparator. */

/* Evaluate the LM319 comparator and its output driver. */
static bool lm319_sim(cd_circuit*c,unsigned n){
 CdElectrical*e=c->electrical;const cd_logic_model*m=&e->logic[n];
 int hp=e->parent[le_pin(n,false,6)],lp=e->parent[le_pin(n,false,7)];
 double hi=e->voltage[hp],lo=e->voltage[lp],supply=hi-lo;
 bool power=!e->power_off&&!e->floating[hp]&&!e->floating[lp]&&!e->unknown[hp]&&!e->unknown[lp]&&supply>=m->vmin&&supply<=m->vmax;
 e->logic_hi[n]=hi;e->logic_lo[n]=lo;bool changed=false;unsigned mask=0;
 for(unsigned o=0;o<2;o++){
  unsigned desired=CD_UNDRIVEN;int ap=e->parent[le_pin(n,false,2*o)],bp=e->parent[le_pin(n,false,2*o+1)],gp=e->parent[le_pin(n,false,4+o)];
  double a=e->voltage[ap],b=e->voltage[bp],ground=e->voltage[gp];
  /* Datasheet guaranteed common-mode endpoints: 1..3V on 0/5V,
     -12..+12V on +/-15V. Interpolation is a behavioural approximation. */
  double low_margin=1+2*fmax(0,fmin(1,(supply-5)/25)),high_margin=2+fmax(0,fmin(1,(supply-5)/25));
  if(power){
   if(e->floating[ap]||e->floating[bp]||e->unknown[ap]||e->unknown[bp]||e->floating[gp]||e->unknown[gp]||
      a<lo+low_margin||b<lo+low_margin||a>hi-high_margin||b>hi-high_margin||fabs(a-b)>5||
      ground<lo||ground>hi||hi-ground>16||ground-lo>16||fabs(a-b)<=1e-9)desired=CD_UNKNOWN;
   else desired=a>b?CD_HIGH:CD_LOW;
  }
  /* Outputs never source current: HIGH releases its independent collector. */
  double nominal=desired==CD_HIGH?m->tplh_ns[2*o]:m->tphl_ns[2*o];
  double delay=nominal*(1-.6*fmax(0,fmin(1,(supply-5)/25)));
  changed|=ls_output(c,n,o,desired,power?delay:0);
  if(e->logic_state[n][o]==CD_HIGH)mask|=1u<<o;
 }
 c->runtime.output[n]=(uint16_t)mask;return changed;
}
