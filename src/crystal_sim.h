/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Crystal companion models and real-time clock oscillator simulation. */

/* Load the requested cap. */
static bool cx_load_cap(const cd_circuit*c,unsigned n){const CdElectrical*e=c->electrical;int a=e->parent[le_pin(n,false,0)],b=e->parent[le_pin(n,true,0)];for(unsigned k=0;k<c->circuit.nodes;k++)if(c->circuit.node[k].type==GC_CRYSTAL){int x=e->parent[le_pin(k,false,0)],y=e->parent[le_pin(k,true,0)];if(a==x||a==y||b==x||b==y)return true;}return false;}
/* Exact state transition for the motional branch, with linearly interpolated
   terminal voltage. Unlike backward Euler this does not numerically damp a
   high-Q crystal or shift its free ringing frequency. C0 uses trapezoidal charge. */
static void cx_coeff(cd_circuit*c,unsigned n){
 CdElectrical*e=c->electrical;CdCrystalState*s=&e->crystal_state[n];const cd_crystal_model*m=&e->crystal[n];double h=e->dt;
 if(h<=0||s->dt==h)return;s->dt=h;
 double w=6.283185307179586*cd_crystal_series_hz(e->parameter[n],m),r=m->rm*m->cm*w*w,a=r*.5;
 double d=w*w-a*a,decay=exp(-a*h),co,si;
 if(d>0){double q=sqrt(d);co=cos(q*h);si=sin(q*h)/q;}
 else if(d<0){double q=sqrt(-d);co=cosh(q*h);si=sinh(q*h)/q;}else{co=1;si=h;}
 s->f[0][0]=decay*(co+a*si);s->f[0][1]=decay*w*si;s->f[1][0]=-decay*w*si;s->f[1][1]=decay*(co-a*si);
 double g[2]={1-s->f[0][0],-s->f[1][0]};
 if(w*h<.1&&r*h<.1){
  /* Taylor integral avoids subtraction of nearly equal terms at tiny dt. */
  double t[2]={0,w*h/2};s->next[0]=t[0];s->next[1]=t[1];
  for(unsigned k=1;k<12;k++){double x=t[0],y=t[1];t[0]=h*w*y/(k+2);t[1]=h*(-w*x-r*y)/(k+2);s->next[0]+=t[0];s->next[1]+=t[1];}
 }else{s->next[0]=1-(r*g[0]/(w*w)+g[1]/w)/h;s->next[1]=g[0]/(w*h);}
 for(unsigned k=0;k<2;k++)s->old[k]=g[k]-s->next[k];
}
/* Add the crystal contribution to the electrical equations. */
static void cx_stamp(cd_circuit*c,unsigned n,bool held){
 CdElectrical*e=c->electrical;CdCrystalState*s=&e->crystal_state[n];const cd_crystal_model*m=&e->crystal[n];
 int a=e->parent[le_pin(n,false,0)],b=e->parent[le_pin(n,true,0)];double w=6.283185307179586*cd_crystal_series_hz(e->parameter[n],m);
 if(e->dt<=0){le_stamp(e,a,b,0,-m->cm*w*s->z);return;}
 cx_coeff(c,n);double gain=m->cm*w*s->next[1],hist=-m->cm*w*(s->f[1][0]*s->vc+s->f[1][1]*s->z+s->old[1]*s->v);
 if(!held){double gc=2*m->c0/e->dt;gain+=gc;hist+=gc*s->v+s->ic;}
 le_stamp(e,a,b,gain,hist);
}
/* Commit the crystal after validation. */
static void cx_accept(cd_circuit*c,unsigned n){
 CdElectrical*e=c->electrical;CdCrystalState*s=&e->crystal_state[n];const cd_crystal_model*m=&e->crystal[n];if(e->dt<=0)return;
 cx_coeff(c,n);double v=le_difference(c,n),vc=s->f[0][0]*s->vc+s->f[0][1]*s->z+s->old[0]*s->v+s->next[0]*v;
 double z=s->f[1][0]*s->vc+s->f[1][1]*s->z+s->old[1]*s->v+s->next[1]*v;
 s->ic=2*m->c0/e->dt*(v-s->v)-s->ic;s->v=v;s->vc=vc;s->z=z;e->charge[n]=v;
 e->current[n]=m->cm*6.283185307179586*cd_crystal_series_hz(e->parameter[n],m)*z+s->ic;
}
/* The MCP7940N analogue oscillator's transistor parameters are unpublished.
   This finite-gain, current-limited Pierce stage is explicitly behavioural;
   the passive crystal and actual loads determine oscillation, not its label. */
static bool cx_rtc_enabled(cd_circuit*c,unsigned n,double*bias){
 CdElectrical*e=c->electrical;LeEeprom*s=e->eeprom[n];
 *bias=e->rtc_bias[n];return (s->rtc.main||s->rtc.backup)&&((s->data[0]&128)!=0)&&!(s->data[7]&8);
}
/* Add the crystal RTC contribution to the electrical equations. */
static void cx_rtc_stamp(cd_circuit*c,unsigned n){
 CdElectrical*e=c->electrical;double bias;bool on=cx_rtc_enabled(c,n,&bias);
 int lo=e->parent[le_pin(n,false,7)],x=e->parent[le_pin(n,false,2)],y=e->parent[le_pin(n,false,3)];
 for(unsigned k=0;k<2;k++){int p=k?y:x;double gc=3e-12/(e->dt>0?e->dt/2:1e-12);le_stamp(e,p,lo,gc,gc*e->rtc_pin_v[n][k]+(e->dt>0?e->rtc_pin_i[n][k]:0));}
 if(on&&!e->rtc_drive[n])e->rtc_noise_until[n]=c->runtime.time+1e-5;
 e->rtc_drive[n]=on;
 if(!on)return;
 double u=e->rtc_linear[n],vscale=.08,th=tanh(u/vscale),gm=4e-6,g=gm*(1-th*th);
 e->rtc_linear[n]=u;
 le_stamp(e,x,y,1e-7,0); /* finite feedback resistor, 10 megohms */
 le_stamp(e,y,lo,1e-6,bias*1e-6);
 le_control(e,y,lo,x,lo,g,g*(u+bias)-gm*vscale*th);
 /* Tiny deterministic startup perturbation represents thermal noise in the
    amplifier, never an autonomous sine/square source in the crystal. */
 if(c->runtime.time<e->rtc_noise_until[n])le_stamp(e,y,lo,0,1e-12);
}
/* Update the crystal RTC model during a solver iteration. */
static bool cx_rtc_iterate(cd_circuit*c,unsigned n){CdElectrical*e=c->electrical;double bias;if(!cx_rtc_enabled(c,n,&bias))return false;double u=e->voltage[e->parent[le_pin(n,false,2)]]-e->voltage[e->parent[le_pin(n,false,7)]]-bias;bool changed=fabs(u-e->rtc_linear[n])>1e-8;e->rtc_linear[n]=u;return changed;}

/* Commit the crystal RTC after validation. */
static void cx_rtc_accept(cd_circuit*c,unsigned n){CdElectrical*e=c->electrical;if(e->dt<=0)return;double lo=e->voltage[e->parent[le_pin(n,false,7)]];for(unsigned k=0;k<2;k++){double v=e->voltage[e->parent[le_pin(n,false,k+2)]]-lo;e->rtc_pin_i[n][k]=6e-12/e->dt*(v-e->rtc_pin_v[n][k])-e->rtc_pin_i[n][k];e->rtc_pin_v[n][k]=v;}}
