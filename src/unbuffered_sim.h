/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* One 74HCU04-like unbuffered CMOS section. This is a documented typical
   behavioural fit, not a vendor transistor/process model. Currents flow through
   the actual VCC/GND nets; no ideal digital output contact is used. */
static bool au_node(const cd_circuit *c, unsigned n) {
    return c->circuit.node[n].type == GC_NOT && c->electrical->logic[n].analogue_unbuffered;
}
/* Calculate the conduction of an unbuffered gate's MOSFET model. */
static void au_mos(double gate, double drain, double beta, double *i, double *gm, double *gd) {
    double u = fmax(0, gate - .7), d = fmax(0, drain), base;
    if (d < u) {base = beta * (u*d - .5*d*d); *gm = beta*d; *gd = beta*(u-d);}
    else {base = .5*beta*u*u; *gm = beta*u; *gd = 0;}
    *i = base*(1+.04*d); *gm *= 1+.04*d; *gd = *gd*(1+.04*d)+.04*base;
}
/* Apply the unbuffered gate input protection model. */
static void au_clamp(CdElectrical *e,int a,int b,double v) {
    if(v < -.5) le_stamp(e,a,b,.1,-.05); /* limited-slope rail clamp */
}
/* Calculate the timestep used by the unbuffered gate input model. */
static double au_gate_dt(const cd_circuit *c,unsigned n) {
    const CdElectrical *e=c->electrical;
    return e->unbuffered_ideal_seen[n]?fmin(e->dt,fmax(0,c->runtime.time-e->unbuffered_change_time[n])):e->dt;
}
/* Add the unbuffered gate contribution to the electrical equations. */
static void au_stamp(cd_circuit *c,unsigned n) {
    CdElectrical *e=c->electrical;
    int a=e->parent[le_pin(n,false,0)], hi=e->parent[le_pin(n,false,1)],
        lo=e->parent[le_pin(n,false,2)], y=e->parent[le_pin(n,true,0)];
    double *v=e->unbuffered_linear[n], h=e->dt>0?e->dt:1e-12;
    /* 3.5 pF input is datasheet typical. The 5 pF output and 4 ns
       internal pole are explicit typical-response modelling choices. */
    le_stamp(e,a,lo,3.5e-12/h,3.5e-12/h*e->unbuffered_charge[n][0]);
    le_stamp(e,y,lo,5e-12/h,5e-12/h*e->unbuffered_charge[n][1]);
    le_stamp(e,hi,lo,1e-9,0); /* numerical supply leakage */
    le_stamp(e,a,lo,1e-12,0); le_stamp(e,y,lo,1e-12,0);
    au_clamp(e,a,lo,v[0]);au_clamp(e,hi,a,v[2]-v[0]);
    au_clamp(e,y,lo,v[1]);au_clamp(e,hi,y,v[2]-v[1]);
    if(!e->unbuffered_powered[n]) return;
    double gate_dt=au_gate_dt(c,n);
    double i,gm,gd,alpha=gate_dt>0?gate_dt/(4e-9+gate_dt):0;
    double gate=alpha*v[0]+(1-alpha)*e->unbuffered_gate[n];
    au_mos(gate,v[1],.00702,&i,&gm,&gd);
    le_stamp(e,y,lo,gd,gd*v[1]-i);
    le_control(e,y,lo,a,lo,gm*alpha,gm*alpha*v[0]);
    au_mos(v[2]-gate,v[2]-v[1],.00585,&i,&gm,&gd);
    le_stamp(e,hi,y,gd,gd*(v[2]-v[1])-i);
    le_control(e,hi,y,hi,a,gm*alpha,gm*alpha*(v[2]-v[0]));
    le_control(e,hi,y,hi,lo,gm*(1-alpha),gm*(1-alpha)*v[2]);
}
/* Update the unbuffered gate model during a solver iteration. */
static bool au_iterate(cd_circuit *c,unsigned n) {
    CdElectrical *e=c->electrical;
    int a=e->parent[le_pin(n,false,0)],hi=e->parent[le_pin(n,false,1)],
        lo=e->parent[le_pin(n,false,2)],y=e->parent[le_pin(n,true,0)];
    double ground=e->voltage[lo], v[3]={e->voltage[a]-ground,e->voltage[y]-ground,e->voltage[hi]-ground};
    bool on=e->logic_ground[n]&&!e->power_off&&!e->floating[hi]&&!e->floating[lo]&&v[2]>=2&&v[2]<=6;
    bool changed=on!=e->unbuffered_powered[n];e->unbuffered_powered[n]=on;
    /* An ideal clock/contact changes at this event boundary, not at the start
       of the preceding integration interval. Do not backdate its new level. */
    bool ideal=isfinite(e->fixed[a]);
    if(ideal&&(!e->unbuffered_ideal_seen[n] || fabs(v[0]-e->unbuffered_ideal_value[n])>1e-9)) {
        e->unbuffered_change_time[n]=c->runtime.time;
        e->unbuffered_ideal_value[n]=v[0];changed=true;
    }
    e->unbuffered_ideal_seen[n]=ideal;
    /* Limit Newton movement, without changing accepted physical state. */
    for(unsigned k=0;k<3;k++) {double d=v[k]-e->unbuffered_linear[n][k];
        changed |= fabs(d)>1e-8;e->unbuffered_linear[n][k]+=fmax(-.4,fmin(.4,d));}
    e->logic_hi[n]=e->voltage[hi];e->logic_lo[n]=ground;
    e->logic_state[n][0]=!on?CD_UNDRIVEN:e->floating[y]?CD_UNDRIVEN:
        v[1]<=.3*v[2]?CD_LOW:v[1]>=.7*v[2]?CD_HIGH:CD_UNKNOWN;
    c->runtime.output[n]=on&&v[1]>=.5*v[2];
    return changed;
}
/* Commit the unbuffered gate after validation. */
static void au_accept(cd_circuit *c,unsigned n) {
    CdElectrical *e=c->electrical;if(e->dt<=0)return;
    double ground=e->voltage[e->parent[le_pin(n,false,2)]];
    e->unbuffered_charge[n][0]=e->voltage[e->parent[le_pin(n,false,0)]]-ground;
    double gate_dt=au_gate_dt(c,n),alpha=gate_dt/(4e-9+gate_dt);
    e->unbuffered_gate[n]+=alpha*(e->unbuffered_charge[n][0]-e->unbuffered_gate[n]);
    double output=e->voltage[e->parent[le_pin(n,true,0)]]-ground;
    e->unbuffered_slope[n]=(output-e->unbuffered_charge[n][1])/e->dt;
    e->unbuffered_charge[n][1]=output;
    e->unbuffered_charge[n][2]=e->voltage[e->parent[le_pin(n,false,1)]]-ground;
    e->unbuffered_started[n]=true;
}

/* Resolve transitions tightly and allow larger steps in settled or slowly
   oscillating sections. External event boundaries are still honoured. */
static double au_quantum(const cd_circuit *c,unsigned n) {
    const CdElectrical *e=c->electrical;
    if(!e->unbuffered_started[n] ||
       fabs(e->unbuffered_linear[n][0]-e->unbuffered_charge[n][0])>.01 ||
       fabs(e->unbuffered_linear[n][0]-e->unbuffered_gate[n])>.01 ||
       fabs(e->unbuffered_linear[n][2]-e->unbuffered_charge[n][2])>.01)return .5e-9;
    double slope=fabs(e->unbuffered_slope[n]);
    return slope>1?fmax(.5e-9,fmin(1e-6,.05/slope)):1e-6;
}
