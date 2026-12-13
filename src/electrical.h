/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Net construction, analogue solving, and mixed-signal device evaluation. */
static bool la_digital(cd_circuit*);
static bool la_amp_iterate(cd_circuit*,unsigned);
static void la_amp_target(cd_circuit*,unsigned,unsigned,int[8],double[8],unsigned*,double*);
static void la_stamp(cd_circuit*,unsigned);
static double la_quantum(const cd_circuit*);
static void la_accept(cd_circuit*);
/* Return the number of LED segments in the specified component. */
static bool le_segments(int t) { return t == GC_LED8 || t == GC_DISPLAY7 || t == GC_DISPLAY7_CA; }
/* Identify capacitor types used by the electrical solver. */
static bool le_capacitor(int t) { return t == GC_CAPACITOR || t == GC_CAPACITOR_POL; }
/* Private mixed-signal solver. Ideal 0/5 V digital drivers, linear R/C nets,
   ideal linked contacts, backward-Euler capacitor integration. */
static bool le_switch(int t) {
    return t == GC_PUSH_NO || t == GC_PUSH_NC || t == GC_SWITCH || t == GC_SWITCH2 ||
           t == GC_SWITCH3 || cd_dip_positions((cd_type)t);
}
static bool le_error(cd_circuit *c, const char *s);
/* Identify components that contribute a two-terminal electrical branch. */
static bool le_branch(int t) {
    return t == GC_CRYSTAL || t == GC_AC_SOURCE || t == GC_INDUCTOR || t == GC_BATTERY || cd_is_diode((cd_type)t) || t == GC_RESISTOR ||
           le_capacitor(t) || t == GC_LED2 || t == GC_VOLTMETER || t == GC_AMMETER;
}
/* Identify components handled by the passive solver paths. */
static bool le_passive(int t) {
    return cd_is_audio_device((cd_type)t) || t == GC_POWER_MARKER || cd_is_regulator((cd_type)t) || t == GC_TRANSFORMER || le_segments(t) || t == GC_SPDT || t == GC_POTENTIOMETER || t == GC_NET_LABEL || t == GC_CRYSTAL || t == GC_MCP7940N || t == GC_I2CMASTER ||
           t == GC_EEPROM1026 || cd_resistor_elements((cd_type)t) || t == GC_NOTE ||
           cd_header_pins((cd_type)t) || cd_is_transistor((cd_type)t) || le_switch(t) ||
           le_branch(t) || t == GC_JUNCTION || t == GC_SUPPLY_TAP || t == GC_GROUND_TAP;
}
/* Read the configured forward voltage of an LED. */
static double le_led_vf(const cd_circuit *c, unsigned n) { return c->electrical->led_vf[n]; }
/* Calculate voltage between two resolved electrical nets. */
static double le_difference(const cd_circuit *c, unsigned n) {
    const CdElectrical *e = c->electrical;
    return e->voltage[e->parent[n * CD_PIN_STRIDE]] -
           e->voltage[e->parent[n * CD_PIN_STRIDE + CD_PIN_OUTPUT]];
}
/* Return the diode knee. */
static double le_diode_knee(const cd_diode_model *m) { return fmax(.001, m->vz - m->izt * m->rz); }
/* Return the diode current. */
static double le_diode_current(const cd_circuit *c, unsigned n) {
    const cd_diode_model *m = &c->electrical->diode[n];
    double v = le_difference(c, n);
    if (v > m->vf)
        return (v - m->vf) / m->rs;
    if (m->vz > 0 && v < -le_diode_knee(m))
        return (v + le_diode_knee(m)) / m->rz;
    return v * 1e-9; /* numerical off conductance, not a fitted leakage curve */
}
/* Return the branch current. */
static double le_branch_current(const cd_circuit *c, unsigned n) {
    int t = c->circuit.node[n].type;
    double v = le_difference(c, n);
    if (cd_is_diode((cd_type)t)) {
        const cd_diode_model *m = &c->electrical->diode[n];
        return le_diode_current(c, n) +
               (m->cj > 0 && c->electrical->dt > 0
                    ? m->cj * (v - c->electrical->charge[n]) / c->electrical->dt
                    : 0);
    }
    if (t == GC_AMMETER)
        return v / .01; /* 10 milliohm current shunt */
    if (t == GC_VOLTMETER)
        return v / 1e9;
    if (t == GC_LED2)
        return fmax(0, (v - le_led_vf(c, n)) / c->electrical->led_rs[n]);
    return 0;
}
/* Evaluate the bounded exponential used by the transistor model. */
static double le_bjt_exp(double v, double vt) { return exp(fmax(-80, fmin(40, v / vt))); }
/* Return the transistor currents. */
static void le_bjt_currents(const cd_circuit *c, unsigned n, double *ib, double *ic, double *ie) {
    const CdElectrical *e = c->electrical;
    const cd_transistor_model *m = &e->transistor[n];
    double vb = e->voltage[e->parent[n * CD_PIN_STRIDE]],
           vc = e->voltage[e->parent[n * CD_PIN_STRIDE + CD_PIN_OUTPUT]],
           ve = e->voltage[e->parent[n * CD_PIN_STRIDE + CD_PIN_OUTPUT + 1]];
    double af = m->beta / (m->beta + 1), ar = m->reverse_beta / (m->reverse_beta + 1);
    double sign = cd_is_pnp((cd_type)c->circuit.node[n].type) ? -1 : 1;
    double jf = m->saturation_current * (le_bjt_exp(sign * (vb - ve), m->thermal_voltage) - 1);
    double jr =
        m->saturation_current * af / ar * (le_bjt_exp(sign * (vb - vc), m->thermal_voltage) - 1);
    *ib = sign * ((1 - af) * jf + (1 - ar) * jr);
    *ic = sign * (af * jf - jr);
    *ie = sign * (-jf + ar * jr);
}
static bool le_analogue_island(const cd_circuit*c,int root);
static int le_root(int *parent,int n);
/* Check for component voltages that violate polarity limits. */
static bool le_check_polarity(cd_circuit *c) {
    CdElectrical *e = c->electrical;
    for (unsigned n = 0; n < c->circuit.nodes; n++) {
        int t = c->circuit.node[n].type;
        if (cd_is_transistor((cd_type)t) && !e->floating[e->parent[n * CD_PIN_STRIDE]]) {
            const cd_transistor_model *m = &e->transistor[n];
            double ib, ic, ie;
            le_bjt_currents(c, n, &ib, &ic, &ie);
            double vb = e->voltage[e->parent[n * CD_PIN_STRIDE]],
                   vc = e->voltage[e->parent[n * CD_PIN_STRIDE + CD_PIN_OUTPUT]],
                   ve = e->voltage[e->parent[n * CD_PIN_STRIDE + CD_PIN_OUTPUT + 1]];
            double power = (vb - ve) * ib + (vc - ve) * ic;
            double sign = cd_is_pnp((cd_type)t) ? -1 : 1;
            if (sign * (vc - ve) > m->vce_max || sign * (vc - vb) > m->vcb_max ||
                sign * (ve - vb) > m->veb_max || fabs(ic) > m->ic_max || power > m->power_max) {
                char message[160];
                snprintf(message, sizeof message,
                         "Transistor rating exceeded at node %u (%s): VCE %.4g V, VEB %.4g V, IC "
                         "%.4g A, P %.4g W",
                         n, m->part, vc - ve, ve - vb, ic, power);
                e->fault_node = (int)n;
                return le_error(c, message);
            }
        }
        if (t == GC_NE555 && e->timer_ready[n]) {
            const cd_timer_model *m = &e->timer[n];
            double lo = e->voltage[e->parent[n * CD_PIN_STRIDE + 5]],
                   hi = e->voltage[e->parent[n * CD_PIN_STRIDE + 4]];
            double out = e->voltage[e->parent[n * CD_PIN_STRIDE + CD_PIN_OUTPUT]],
                   dis = e->voltage[e->parent[n * CD_PIN_STRIDE + CD_PIN_OUTPUT + 1]];
            double io = e->timer_on[n] ? (hi - m->drop - out) / m->rsource : (out - lo) / m->rsink;
            double id = e->timer_dis_high[n] ? 0 : (dis - lo) / m->rdischarge;
            if (fabs(io) > m->imax * 1.000001 || fabs(id) > m->imax * 1.000001) {
                char message[160];
                snprintf(message, sizeof message,
                         "NE555 overcurrent at node %u: OUT %.4g A, DISCH %.4g A (limit %.4g A)", n,
                         io, id, m->imax);
                e->fault_node = (int)n;
                return le_error(c, message);
            }
        }
        if (le_segments(t)) {
            int common=e->parent[n*CD_PIN_STRIDE+8];
            for (unsigned p=0;p<8;p++) {
                int pin=e->parent[n*CD_PIN_STRIDE+p];
                if(e->floating[common] || e->floating[pin]) continue;
                double v=(t==GC_DISPLAY7_CA?-1:1)*(e->voltage[pin]-e->voltage[common]);
                double current=fmax(0,(v-e->led_vf[n])/e->led_rs[n]);
                if (v<-.1 || current>e->led_max[n]*1.000001) {
                    char msg[160];snprintf(msg,sizeof msg,"LED array/display node %u channel %u: %s",n,p,v<0?"reversed polarity":"current rating exceeded");
                    e->segment_failed[n]|=1u<<p;e->fault_node=(int)n;return le_error(c,msg);
                }
            }
        }
        int a = e->parent[n * CD_PIN_STRIDE], b = e->parent[n * CD_PIN_STRIDE + CD_PIN_OUTPUT];
        /* Differential voltage is meaningful within an isolated AC island.
           A numerical gauge must not disable component protection. */
        bool local_reference=(!e->floating[a]&&!e->floating[b]) ||
            (!e->unknown[a]&&!e->unknown[b]&&
             le_root(e->island,a)==le_root(e->island,b)&&le_analogue_island(c,a));
        if (e->require_ground && !local_reference)
            continue;
        if ((t == GC_CAPACITOR_POL || t == GC_LED2) && local_reference &&
            le_difference(c, n) < -.1) {
            char message[160];
            snprintf(message, sizeof message, "Reversed polarity: node %u %s (+ is below -)", n,
                     cd_type_name((cd_type)t));
            e->fault_node = (int)n;
            return le_error(c, message);
        }
        if (t == GC_LED2 &&
            le_branch_current(c, n) > e->led_max[n] + fmax(1e-9, e->led_max[n] * 1e-6)) {
            char message[160];
            snprintf(message, sizeof message,
                     "LED overcurrent failure at node %u: %.3f mA exceeds %.3f mA rating", n,
                     le_branch_current(c, n) * 1000, e->led_max[n] * 1000);
            e->led_failed[n] = 1;
            e->fault_node = (int)n;
            return le_error(c, message);
        }
        if (cd_is_diode((cd_type)t) && local_reference) {
            const cd_diode_model *m = &e->diode[n];
            double v = le_difference(c, n), i = le_diode_current(c, n);
            if ((m->vz == 0 && v < -m->vr) || fabs(i) > m->imax * 1.000001 ||
                (m->pmax > 0 && fabs(v * i) > m->pmax * 1.000001)) {
                char message[160];
                snprintf(message, sizeof message,
                         "Diode rating exceeded at node %u (%s): %.4g V, %.4g A", n, m->part, v, i);
                e->fault_node = (int)n;
                return le_error(c, message);
            }
        }
        if (t == GC_AMMETER && fabs(le_branch_current(c, n)) > 10) {
            char message[160];
            snprintf(message, sizeof message,
                     "Short circuit: ammeter node %u exceeds 10A; check inline wiring", n);
            e->fault_node = (int)n;
            return le_error(c, message);
        }
    }
    return true;
}
/* Identify components that observe signals without driving their nets. */
static bool le_sink(int t) {
    return t == GC_UNUSED8 || t == GC_SCOPE || t == GC_LED;
}
/* Map a node terminal to an index in the solver's pin arrays. */
static int le_pin(unsigned n, bool out, unsigned p) {
    return (int)(n * CD_PIN_STRIDE + (out ? CD_PIN_OUTPUT : 0) + p);
}
/* Find and compress the representative of a connected terminal set. */
static int le_root(int *parent, int n) {
    while (parent[n] != n) {
        parent[n] = parent[parent[n]];
        n = parent[n];
    }
    return n;
}
/* Find a set representative without mutating the net structure. */
static int le_root_read(const int *parent, int n) {
    while (parent[n] != n) n = parent[n];
    return n;
}
/* Merge two sets of electrically connected terminals. */
static void le_union(int *parent, int a, int b) {
    a = le_root(parent, a);
    b = le_root(parent, b);
    if (a != b)
        parent[b] = a;
}
/* Validate the node index and terminal number for an electrical connection. */
static bool le_endpoint(const cd_circuit *c, unsigned n, bool out, unsigned p) {
    return n < c->circuit.nodes && p < (unsigned)(out ? gr_gate_outputs(c->circuit.node[n].type)
                                                      : c->circuit.node[n].inputs);
}
/* Record an electrical solver error and mark the current runtime fault. */
static bool le_error(cd_circuit *c, const char *s) {
    c->electrical->fault = true;
    return fail(c, s);
}
/* Rebuild net connectivity and collect voltage constraints and drivers. */
static bool le_nets(cd_circuit *c) {
    CdElectrical *e = c->electrical;
    GrCircuit *g = &c->circuit;
    GrCircuitRuntime *r = &c->runtime;
    bool same = e->net_cache_valid && e->net_cache_allowed;
    for (unsigned n = 0; same && n < g->nodes; n++) {
        const CdAudio *a = e->audio[n];
        unsigned state = a ? (unsigned)a->powered | ((unsigned)a->busy << 1) : 0;
        same = e->net_output[n] == r->output[n] && e->net_input[n] == r->input[n] &&
               e->net_parameter[n] == e->parameter[n] && e->net_pot[n] == e->pot_position[n] &&
               e->net_audio[n] == state;
    }
    if (same) {
        memcpy(e->unknown, e->net_unknown, sizeof e->unknown);
        for (unsigned slot = 0; slot < e->pin_count; slot++)
            e->voltage[e->pin[slot]] = 0;
        return true;
    }
    e->contacts_valid = false;
    e->net_cache_valid = false;
    e->net_cache_allowed = true;
    for (unsigned n = 0; n < g->nodes; n++) {
        int t = g->node[n].type;
        /* Other mixed-signal devices use the complete connectivity path. */
        if (!(t == GC_PWR || t == GC_GND || t == GC_POWER_MARKER || t == GC_GROUND_MARKER ||
              t == GC_SUPPLY_TAP || t == GC_GROUND_TAP || t == GC_JUNCTION || t == GC_NET_LABEL ||
              t == GC_NOTE || t == GC_SCOPE || le_branch(t) || cd_resistor_elements((cd_type)t) ||
              t == GC_POTENTIOMETER || cd_header_pins((cd_type)t) || cd_is_audio_device((cd_type)t)))
            e->net_cache_allowed = false;
    }
    e->pin_count = 0;
    for (unsigned n = 0; n < g->nodes; n++) {
        for (unsigned p = 0; p < g->node[n].inputs; p++)
            e->pin[e->pin_count++] = le_pin(n, false, p);
        for (int p = 0; p < gr_gate_outputs(g->node[n].type); p++)
            e->pin[e->pin_count++] = le_pin(n, true, (unsigned)p);
    }
    memset(e->unknown, 0, sizeof e->unknown);
    memset(e->logic_ground, 0, sizeof e->logic_ground);
    memset(e->active, 0, sizeof e->active);
    memset(e->passive, 0, sizeof e->passive);
    memset(e->referenced, 0, sizeof e->referenced);
    for (unsigned slot = 0, i; slot < e->pin_count && (i = (unsigned)e->pin[slot], true); slot++) {
        e->parent[i] = i;
        e->fixed[i] = NAN;
        e->index[i] = -1;
        e->floating[i] = 0;
        e->voltage[i] = 0;
    }
    for (unsigned n = 0; n < g->nodes; n++) {
        for (unsigned p = 0; p < g->node[n].inputs; p++)
            e->active[le_pin(n, false, p)] = 1;
        for (int p = 0; p < gr_gate_outputs(g->node[n].type); p++)
            e->active[le_pin(n, true, (unsigned)p)] = 1;
    }
    for (unsigned n = 0; n < g->nodes; n++)
        if (g->node[n].type == GC_NET_LABEL && e->net_label[n][0])
            for (unsigned k = 0; k < n; k++)
                if (g->node[k].type == GC_NET_LABEL && !strcmp(e->net_label[n], e->net_label[k]))
                    le_union(e->parent, le_pin(n, false, 0), le_pin(k, false, 0));
    for (unsigned i = 0; i < g->wires; i++) {
        GrWire *w = &g->wire[i];
        le_union(e->parent, le_pin(w->source, !(w->flags & 1), w->output),
                 le_pin(w->target, (w->flags & 2) != 0, w->input));
    }
    for (unsigned n = 0; n < g->nodes; n++) {
        int t = g->node[n].type;
        if(cd_is_parallel((cd_type)t) && t>=GC_EEPROM64) {
            unsigned a=cd_parallel_address_bits((cd_type)t);
            for(unsigned p=0;p<8;p++)le_union(e->parent,le_pin(n,false,a+p),le_pin(n,true,p));
        }
        if (t == GC_TRANSCEIVER245)
            for (unsigned p=0;p<16;p++) le_union(e->parent,le_pin(n,false,p),le_pin(n,true,p));
        if (t == GC_SPDT) le_union(e->parent,le_pin(n,false,0),le_pin(n,true,r->input[n]?1:0));
        if (t == GC_POTENTIOMETER) {
            double position=e->pot_position[n];
            if (e->parameter[n]==0 || position==0) le_union(e->parent,le_pin(n,false,0),le_pin(n,true,0));
            if (e->parameter[n]==0 || position==1) le_union(e->parent,le_pin(n,false,1),le_pin(n,true,0));
        }
        if (cd_resistor_elements((cd_type)t) && e->parameter[n] == 0)
            for (unsigned p = 0; p < cd_resistor_elements((cd_type)t); p++)
                le_union(e->parent, le_pin(n, false, cd_isolated_resistors((cd_type)t) ? p : 0),
                         le_pin(n, true, p));
        if (cd_header_pins((cd_type)t))
            for (unsigned p = 0; p + 1 < g->node[n].inputs; p++)
                if (e->header_jumpers[n] & (1u << p))
                    le_union(e->parent, le_pin(n, false, p), le_pin(n, false, p + 1));
        if (le_switch(t))
            for (unsigned p = 0; p < g->node[n].inputs; p++)
                if (cd_dip_positions((cd_type)t) ? (((unsigned)e->parameter[n] & (1u << p)) != 0)
                    : t == GC_PUSH_NC            ? r->input[n] == 0
                                                 : r->input[n] != 0)
                    le_union(e->parent, le_pin(n, false, p), le_pin(n, true, p));
        if ((t == GC_RESISTOR && e->parameter[n] == 0) || t == GC_JUNCTION)
            le_union(e->parent, le_pin(n, false, 0), le_pin(n, true, 0));
    }
    for (unsigned n = 0; n < g->nodes; n++)
        if (e->rail_managed[n]) {
            int power = lr_find(c, e->power_id[n]), ground = lr_find(c, e->ground_id[n]);
            if (power >= 0 && !cd_is_power_rail((cd_type)g->node[power].type))
                power = -1;
            if (ground >= 0 && !cd_is_ground_rail((cd_type)g->node[ground].type))
                ground = -1;
            int t = g->node[n].type;
            if (t == GC_SUPPLY_TAP && power >= 0)
                le_union(e->parent, le_pin(n, true, 0), le_pin(power, true, 0));
            if (t == GC_GROUND_TAP && ground >= 0)
                le_union(e->parent, le_pin(n, true, 0), le_pin(ground, true, 0));
            if (cd_audio_rails((cd_type)t) || cd_is_logic((cd_type)t) || t == GC_CLOCK || t == GC_NE555 || t == GC_EEPROM1026 ||
                t == GC_MCP7940N || t == GC_I2CMASTER) {
                unsigned p = t == GC_CLOCK ? 1 : g->node[n].inputs - 2;
                if (power >= 0)
                    le_union(e->parent, le_pin(n, false, p), le_pin(power, true, 0));
                if (ground >= 0)
                    le_union(e->parent, le_pin(n, false, p + 1), le_pin(ground, true, 0));
            } else if (cd_needs_rails((cd_type)t) && e->rail_ready[n] && power >= 0 &&
                       ground >= 0) {
                for (unsigned p = 0; p < (unsigned)gr_gate_outputs(t); p++)
                    le_union(e->parent, le_pin(n, true, p),
                             le_pin((r->output[n] & (1u << p)) ? power : ground, true, 0));
            }
        }
    /* Supply-return reference uses physical paths only, before output contacts.
       EN's implicit logic reference must never substitute for a missing GND wire. */
    memcpy(e->rail_parent, e->parent, sizeof e->rail_parent);
    for (unsigned n = 0; n < g->nodes; n++)
        if (le_branch(g->node[n].type))
            le_union(e->rail_parent, le_pin(n, false, 0), le_pin(n, true, 0));
    for (unsigned n = 0; n < g->nodes; n++)
        for (unsigned p = 0; p < cd_resistor_elements((cd_type)g->node[n].type); p++)
            le_union(e->rail_parent,
                     le_pin(n, false, cd_isolated_resistors((cd_type)g->node[n].type) ? p : 0),
                     le_pin(n, true, p));
    for(unsigned n=0;n<g->nodes;n++)if(cd_is_regulator((cd_type)g->node[n].type)) {
        le_union(e->rail_parent,le_pin(n,false,0),le_pin(n,false,1));
        le_union(e->rail_parent,le_pin(n,true,0),le_pin(n,false,1));
    }
    unsigned char actual_ground[LE_PINS] = {0};
    for (unsigned n = 0; n < g->nodes; n++)
        if (cd_is_ground_rail((cd_type)g->node[n].type))
            actual_ground[le_root(e->rail_parent, le_pin(n, true, 0))] = 1;
    for (unsigned n = 0; n < g->nodes; n++)
        if (cd_is_logic((cd_type)g->node[n].type) ||
            (g->node[n].type == GC_EEPROM1026 || g->node[n].type == GC_MCP7940N ||
             g->node[n].type == GC_I2CMASTER)) {
            unsigned ground_pin = g->node[n].inputs - 1;
            e->logic_ground[n] = g->node[n].type==GC_LM319 ? 1 :
                actual_ground[le_root(e->rail_parent, le_pin(n, false, ground_pin))];
        }
    memset(e->timer_grounded, 0, sizeof e->timer_grounded);
    for (unsigned n = 0; n < g->nodes; n++)
        if (g->node[n].type == GC_NE555)
            e->timer_grounded[n] = actual_ground[le_root(e->rail_parent, le_pin(n, false, 5))];
    memset(e->clock_wired, 0, sizeof e->clock_wired);
    memset(e->clock_grounded, 0, sizeof e->clock_grounded);
    memset(e->clock_powered, 0, sizeof e->clock_powered);
    for (unsigned n = 0; n < g->nodes; n++) {
        if (g->node[n].type != GC_CLOCK || g->node[n].inputs != 3)
            continue;
        unsigned wired = 0;
        for (unsigned n = 0; n < g->nodes; n++)
            if (g->node[n].type == GC_NET_LABEL && e->net_label[n][0])
                for (unsigned k = 0; k < n; k++)
                    if (g->node[k].type == GC_NET_LABEL &&
                        !strcmp(e->net_label[n], e->net_label[k]))
                        le_union(e->parent, le_pin(n, false, 0), le_pin(k, false, 0));
        for (unsigned i = 0; i < g->wires; i++) {
            const GrWire *w = &g->wire[i];
            if (w->source == n && (w->flags & 1))
                wired |= 1u << w->output;
            if (w->target == n && !(w->flags & 2))
                wired |= 1u << w->input;
        }
        e->clock_wired[n] = (wired & 6) == 6;
        if (e->rail_managed[n]) {
            int power = lr_find(c, e->power_id[n]), ground = lr_find(c, e->ground_id[n]);
            e->clock_wired[n] = power >= 0 && ground >= 0 && cd_is_power_rail((cd_type)g->node[power].type) &&
                                cd_is_ground_rail((cd_type)g->node[ground].type);
        }
        e->clock_grounded[n] = actual_ground[le_root(e->rail_parent, le_pin(n, false, 2))];
        if (e->clock_wired[n] && e->clock_grounded[n])
            le_union(e->parent, le_pin(n, true, 0), le_pin(n, false, r->output[n] ? 1 : 2));
    }
    /* Powered logic drives through ideal rail contacts. Load current therefore
       flows through the wired supply/return instead of an independent voltage clone. */
    for (unsigned n = 0; n < g->nodes; n++)
        if (cd_is_logic((cd_type)g->node[n].type) && e->logic_ground[n] && !e->logic[n].analogue_unbuffered)
            for (unsigned output = 0; output < (unsigned)gr_gate_outputs(g->node[n].type); output++)
                if (e->logic_state[n][output] < CD_UNKNOWN &&
                    !(e->logic[n].open_collector && e->logic_state[n][output] == CD_HIGH)) {
                    unsigned rail =
                        g->node[n].inputs - (e->logic_state[n][output] == CD_HIGH ? 2 : 1);
                    if(g->node[n].type==GC_LM319)rail=4+output;
                    le_union(e->parent, le_pin(n, true, output), le_pin(n, false, rail));
                }

    for(unsigned n=0;n<g->nodes;n++) {
        int t=g->node[n].type;CdAudio*a=e->audio[n];
        if(!a||!a->powered)continue;
        if(t==GC_PSG_PLAYER)for(unsigned p=0;p<11;p++)le_union(e->parent,le_pin(n,true,p),le_pin(n,false,(r->output[n]&(1u<<p))?1:2));
        if(t==GC_SN76489)le_union(e->parent,le_pin(n,true,0),le_pin(n,false,a->busy?12:11));
    }
    for (unsigned slot = 0, i; slot < e->pin_count && (i = (unsigned)e->pin[slot], true); slot++) {
        e->parent[i] = le_root(e->parent, i);
        e->island[i] = e->gauge[i] = i;
    }
    for(unsigned n=0;n<g->nodes;n++)
        if((g->node[n].type==GC_COMPARATOR684 || g->node[n].type==GC_COMPARATOR686) && e->logic[n].q_pullup_ohms>0 && !e->power_off) {
            unsigned supply=g->node[n].inputs-2;
            int hi=e->parent[le_pin(n,false,supply)];
            for(unsigned p=8;p<16;p++) {
                int pin=e->parent[le_pin(n,false,p)];e->passive[hi]=e->passive[pin]=1;
                le_union(e->island,hi,pin);le_union(e->gauge,hi,pin);
            }
        }
    for (unsigned n = 0; n < g->nodes; n++)
        if (cd_is_transistor((cd_type)g->node[n].type)) {
            int b = e->parent[le_pin(n, false, 0)];
            for (unsigned side = 0; side < 2; side++)
                for (unsigned pin = 0; pin < (side ? 2u : 1u); pin++) {
                    int root = e->parent[le_pin(n, side != 0, pin)];
                    e->passive[root] = 1;
                    le_union(e->island, b, root);
                    le_union(e->gauge, b, root);
                }
        }
    for (unsigned n = 0; n < g->nodes; n++)
        if (e->eeprom[n]) {
            int lo = e->parent[le_pin(n, false, 7)], hi = e->parent[le_pin(n, false, 6)];
            e->passive[lo] = e->passive[hi] = 1;
            if(e->eeprom[n]->is_rtc)for(unsigned p=2;p<4;p++){
                int x=e->parent[le_pin(n,false,p)];e->passive[x]=1;le_union(e->island,lo,x);le_union(e->gauge,lo,x);
            }
            le_union(e->island, lo, hi);
            le_union(e->gauge, lo, hi);
            if (e->eeprom[n]->is_rtc && e->eeprom[n]->rtc.mfp) {
                int mfp = e->parent[le_pin(n, true, 0)];
                e->passive[mfp] = 1;
                le_union(e->island, lo, mfp);
                le_union(e->gauge, lo, mfp);
            }
            if (e->eeprom[n]->drive && !e->power_off) {
                int sda = e->parent[le_pin(n, false, 1)];
                e->passive[sda] = 1;
                le_union(e->island, lo, sda);
                le_union(e->gauge, lo, sda);
            }
        }
    for (unsigned n = 0; n < g->nodes; n++)
        if (e->master[n]) {
            int lo = e->parent[le_pin(n, false, 3)], hi = e->parent[le_pin(n, false, 2)];
            e->passive[lo] = e->passive[hi] = 1;
            le_union(e->island, lo, hi);
            le_union(e->gauge, lo, hi);
            for (unsigned p = 0; p < 2; p++)
                if (p ? e->master[n]->sda : e->master[n]->scl) {
                    int pin = e->parent[le_pin(n, false, p)];
                    e->passive[pin] = 1;
                    le_union(e->island, lo, pin);
                    le_union(e->gauge, lo, pin);
                }
        }
    /* NE555 internal electrical branches: divider, quiescent draw, output and
       discharge contacts. Inputs have tiny numerical leakage for defined matrices. */
    for (unsigned n = 0; n < g->nodes; n++)
        if (g->node[n].type == GC_NE555) {
            int ground = e->parent[le_pin(n, false, 5)];
            for (unsigned side = 0; side < 2; side++)
                for (unsigned pin = 0; pin < (side ? 2u : 6u); pin++) {
                    int root = e->parent[le_pin(n, side != 0, pin)];
                    e->passive[root] = 1;
                    le_union(e->island, ground, root);
                    le_union(e->gauge, ground, root);
                }
        }
    for (unsigned n = 0; n < g->nodes; n++)
        for (unsigned p = 0; p < cd_resistor_elements((cd_type)g->node[n].type); p++) {
            int a = e->parent[le_pin(n, false,
                                     cd_isolated_resistors((cd_type)g->node[n].type) ? p : 0)],
                b = e->parent[le_pin(n, true, p)];
            e->passive[a] = e->passive[b] = 1;
            le_union(e->island, a, b);
            le_union(e->gauge, a, b);
        }
    for (unsigned n=0;n<g->nodes;n++) {
        int t=g->node[n].type;
        if (le_segments(t) || t==GC_POTENTIOMETER) {
            int common=e->parent[le_pin(n,t==GC_POTENTIOMETER,t==GC_POTENTIOMETER?0:8)];
            for (unsigned p=0;p<(t==GC_POTENTIOMETER?2u:8u);p++) {
                int pin=e->parent[le_pin(n,false,p)];
                e->passive[pin]=e->passive[common]=1;
                le_union(e->island,pin,common); le_union(e->gauge,pin,common);
            }
        }
    }
    for(unsigned n=0;n<g->nodes;n++)if(cd_is_regulator((cd_type)g->node[n].type)) {
        int in=e->parent[le_pin(n,false,0)],ref=e->parent[le_pin(n,false,1)],out=e->parent[le_pin(n,true,0)];
        e->passive[in]=e->passive[ref]=e->passive[out]=1;
        le_union(e->island,in,ref);le_union(e->island,out,ref);
        le_union(e->gauge,in,ref);le_union(e->gauge,out,ref);
    }
    for(unsigned n=0;n<g->nodes;n++)if(cd_is_audio_device((cd_type)g->node[n].type)) {
        int t=g->node[n].type;
        if(t==GC_AUDIO_OUTPUT||t==GC_SPEAKER){int a=e->parent[le_pin(n,false,0)],b=e->parent[le_pin(n,false,1)];
            e->passive[a]=e->passive[b]=1;le_union(e->island,a,b);le_union(e->gauge,a,b);continue;}
        int ref=e->parent[le_pin(n,false,g->node[n].inputs-1)];
        for(unsigned side=0;side<2;side++)for(unsigned p=0;p<(side?(unsigned)gr_gate_outputs(t):g->node[n].inputs);p++) {
            int root=e->parent[le_pin(n,side!=0,p)];e->passive[root]=1;le_union(e->island,ref,root);le_union(e->gauge,ref,root);
        }
    }
    for(unsigned n=0;n<g->nodes;n++)if(e->logic[n].analogue_unbuffered && g->node[n].type==GC_NOT) {
        int ref=e->parent[le_pin(n,false,2)];
        for(unsigned side=0;side<2;side++)for(unsigned p=0;p<(side?1u:3u);p++) {
            int root=e->parent[le_pin(n,side!=0,p)];e->passive[root]=1;
            le_union(e->island,ref,root);le_union(e->gauge,ref,root);
        }
    }
    /* Magnetic coupling never unions the two winding nets or ground references. */
    for(unsigned n=0;n<g->nodes;n++)if(g->node[n].type==GC_TRANSFORMER)
        for(unsigned side=0;side<2;side++) {
            int a=e->parent[le_pin(n,side!=0,0)],b=e->parent[le_pin(n,side!=0,1)];
            e->passive[a]=e->passive[b]=1;
            le_union(e->island,a,b);le_union(e->gauge,a,b);
        }
    /* Reference graph is separate from electrical nets. Passive branches carry
       a return reference; digital devices share an implicit supply reference
       between their pins. Open switch poles and LED-array channels stay separate. */
    for (unsigned n = 0; n < g->nodes; n++) {
        int t = g->node[n].type;
        if (le_branch(t)) {
            int a = e->parent[le_pin(n, false, 0)], b = e->parent[le_pin(n, true, 0)];
            e->passive[a] = e->passive[b] = 1;
            le_union(e->island, a, b);
            le_union(e->gauge, a, b);
        } else if (e->require_ground && !le_passive(t) && !le_sink(t) &&
                   !(cd_is_logic((cd_type)t) && !e->logic_ground[n]) &&
                   !(t == GC_CLOCK && g->node[n].inputs == 3 &&
                     (!e->clock_wired[n] || !e->clock_grounded[n]))) {
            int first = -1;
            for (int side = 0; side < 2; side++)
                for (int p = 0; p < (side ? gr_gate_outputs(t) : g->node[n].inputs); p++) {
                    if (side && ((cd_is_logic((cd_type)t) && (e->logic_state[n][p] >= CD_UNKNOWN ||
                                  (e->logic[n].open_collector && e->logic_state[n][p] == CD_HIGH))) ||
                                 (e->rail_managed[n] && cd_needs_rails((cd_type)t) &&
                                  !cd_is_logic((cd_type)t) && t != GC_CLOCK && !e->rail_ready[n])))
                        continue;
                    int root = e->parent[le_pin(n, side != 0, (unsigned)p)];
                    if (first < 0)
                        first = root;
                    else
                        le_union(e->island, first, root);
                }
        }
    }
    for (unsigned n = 0; n < g->nodes; n++)
        if (e->rail_managed[n] && cd_needs_rails((cd_type)g->node[n].type) &&
            g->node[n].type != GC_EEPROM1026 && g->node[n].type != GC_MCP7940N &&
            g->node[n].type != GC_I2CMASTER && !cd_audio_rails((cd_type)g->node[n].type)) {
            int power = lr_find(c, e->power_id[n]), ground = lr_find(c, e->ground_id[n]);
            if (power < 0 || ground < 0 || !cd_is_power_rail((cd_type)g->node[power].type) ||
                !cd_is_ground_rail((cd_type)g->node[ground].type))
                continue;
            int ref = e->parent[le_pin(ground, true, 0)];
            le_union(e->island, ref, e->parent[le_pin(power, true, 0)]);
            for (unsigned p = 0; p < g->node[n].inputs; p++)
                le_union(e->island, ref, e->parent[le_pin(n, false, p)]);
        }
    memset(e->grounded, 0, sizeof e->grounded);
    for (unsigned n = 0; n < g->nodes; n++)
        if (cd_is_ground_rail((cd_type)g->node[n].type))
            e->grounded[le_root(e->island, e->parent[le_pin(n, true, 0)])] = 1;
    for (unsigned n = 0; n < g->nodes; n++) {
        int t = g->node[n].type;
        if (t == GC_NE555 || ((t == GC_PWR && e->rail_external[n]) || t == GC_POWER_MARKER) || le_passive(t) || le_sink(t) ||
            (t == GC_CLOCK && g->node[n].inputs == 3) ||
            (e->rail_managed[n] && cd_needs_rails((cd_type)t) && !cd_is_logic((cd_type)t)))
            continue;
        for (int p = 0; p < gr_gate_outputs(t); p++) {
            int root = e->parent[le_pin(n, true, (unsigned)p)];
            if (cd_is_logic((cd_type)t)) {
                if (!e->logic[n].analogue_unbuffered && e->logic_state[n][p] == CD_UNKNOWN &&
                    !(e->logic[n].open_collector && root==e->parent[le_pin(n,false,g->node[n].inputs-1)]))
                    e->unknown[root] = 1;
                continue;
            }
            if (e->require_ground && !e->grounded[le_root(e->island, root)])
                continue;
            double v = e->power_off                 ? 0
                       : t == GC_PWR                ? e->supply[n]
                       : t == GC_GROUND_MARKER      ? 0
                       : (r->output[n] & (1u << p)) ? (t == GC_CLOCK ? e->supply[n] : 5)
                                                    : 0;
            if (isfinite(e->fixed[root]) && fabs(e->fixed[root] - v) > 1e-7) {
                char message[160];
                snprintf(
                    message, sizeof message,
                    "Short circuit: conflicting %.3g V and %.3g V drivers at node %u output %d",
                    e->fixed[root], v, n, p);
                return le_error(c, message);
            }
            e->fixed[root] = v;
        }
    }
    for (unsigned slot = 0, i; slot < e->pin_count && (i = (unsigned)e->pin[slot], true); slot++)
        if (e->active[i]) {
            int island = le_root(e->island, e->parent[i]);
            if (e->require_ground)
                e->referenced[island] = e->grounded[island];
            else if (isfinite(e->fixed[e->parent[i]]))
                e->referenced[island] = 1;
        }
    /* Floating islands need a gauge reference, not an arbitrary logic driver.
       Their terminals remain marked floating even after the numerical anchor. */
    for (unsigned slot = 0, i; slot < e->pin_count && (i = (unsigned)e->pin[slot], true); slot++)
        if (e->active[i]) {
            int root = e->parent[i], island = le_root(e->island, root);
            e->floating[root] = !e->referenced[island];
        }
    unsigned char has_fixed[LE_PINS] = {0};
    for (unsigned slot = 0, i; slot < e->pin_count && (i = (unsigned)e->pin[slot], true); slot++)
        if (e->active[i] && isfinite(e->fixed[e->parent[i]]))
            has_fixed[le_root(e->gauge, e->parent[i])] = 1;
    /* Newly added bus/analogue devices must not read a numerical gauge anchor
       as a real LOW. Only an externally driven or passively biased net counts. */
    for(unsigned n=0;n<g->nodes;n++)if(g->node[n].type>=GC_BUFFER244 && cd_is_logic((cd_type)g->node[n].type))
        for(unsigned p=0;p<g->node[n].inputs;p++){
            int root=e->parent[le_pin(n,false,p)];
            if(!has_fixed[le_root(e->gauge,root)])e->floating[root]=1;
        }
    /* A logic input's implicit return reference is not a pull-up. Preserve
       floating OC nets before numerical gauge anchors are inserted. */
    bool have_oc=false;
    for(unsigned n=0;n<g->nodes;n++)have_oc |= cd_is_logic((cd_type)g->node[n].type)&&e->logic[n].open_collector;
    if(have_oc) {
    unsigned char oc_floating[LE_PINS]={0};
    for(unsigned n=0;n<g->nodes;n++)
        if(cd_is_logic((cd_type)g->node[n].type) && e->logic[n].open_collector)
            for(unsigned p=0;p<(unsigned)gr_gate_outputs(g->node[n].type);p++)
                if(e->logic_state[n][p]!=CD_LOW) {
                    int gauge=le_root(e->gauge,e->parent[le_pin(n,true,p)]);
                    if(!has_fixed[gauge])oc_floating[gauge]=1;
                }
    for (unsigned slot = 0, i; slot < e->pin_count && (i = (unsigned)e->pin[slot], true); slot++)
        if(e->active[i] && oc_floating[le_root(e->gauge,e->parent[i])])e->floating[e->parent[i]]=1;
    }
    for(unsigned n=0;n<g->nodes;n++)
        if(cd_is_logic((cd_type)g->node[n].type))
            for(unsigned p=0;p<(unsigned)gr_gate_outputs(g->node[n].type);p++)
                if(e->logic_state[n][p]==CD_UNDRIVEN) {
                    int root=e->parent[le_pin(n,true,p)];
                    if(!has_fixed[le_root(e->gauge,root)])e->floating[root]=1;
                }
    for (unsigned slot = 0, i; slot < e->pin_count && (i = (unsigned)e->pin[slot], true); slot++)
        if (e->active[i]) {
            int gauge = le_root(e->gauge, e->parent[i]);
            if (!has_fixed[gauge])
                e->fixed[gauge] = 0;
        }
    if (e->net_cache_allowed) {
        memcpy(e->net_unknown, e->unknown, sizeof e->net_unknown);
        for (unsigned n = 0; n < g->nodes; n++) {
            const CdAudio *a = e->audio[n];
            e->net_output[n] = r->output[n]; e->net_input[n] = r->input[n];
            e->net_parameter[n] = e->parameter[n]; e->net_pot[n] = e->pot_position[n];
            e->net_audio[n] = a ? (unsigned)a->powered | ((unsigned)a->busy << 1) : 0;
        }
        e->net_cache_valid = true;
    }
    return true;
}
/* Add a branch conductance and history term to the nodal equations. */
static void le_stamp(CdElectrical *e, int a, int b, double conductance, double history) {
    if (a == b)
        return;
    int ia = e->index[a], ib = e->index[b];
    if (ia >= 0) {
        e->matrix[ia][ia] += conductance;
        e->matrix[ia][e->matrix_stride - 1] += history;
        if (ib >= 0)
            e->matrix[ia][ib] -= conductance;
        else
            e->matrix[ia][e->matrix_stride - 1] += conductance * e->fixed[b];
    }
    if (ib >= 0) {
        e->matrix[ib][ib] += conductance;
        e->matrix[ib][e->matrix_stride - 1] -= history;
        if (ia >= 0)
            e->matrix[ib][ia] -= conductance;
        else
            e->matrix[ib][e->matrix_stride - 1] += conductance * e->fixed[a];
    }
}
/* Current a->b = gain*(V(control_hi)-V(control_lo)) - history. */
static void le_control(CdElectrical *e, int a, int b, int hi, int lo, double gain, double history) {
    if (a == b)
        return;
    int nodes[2] = {a, b};
    for (unsigned k = 0; k < 2; k++) {
        int row = e->index[nodes[k]];
        if (row < 0)
            continue;
        double sign = k ? -1 : 1;
        e->matrix[row][e->matrix_stride - 1] += sign * history;
        if (e->index[hi] >= 0)
            e->matrix[row][e->index[hi]] += sign * gain;
        else
            e->matrix[row][e->matrix_stride - 1] -= sign * gain * e->fixed[hi];
        if (e->index[lo] >= 0)
            e->matrix[row][e->index[lo]] -= sign * gain;
        else
            e->matrix[row][e->matrix_stride - 1] += sign * gain * e->fixed[lo];
    }
}
/* Educational 78xx/79xx pass regulator. Current is transferred IN->OUT,
   never synthesized at OUT. Mode 1 regulates, 2 drops out, 3 limits to 1 A.
   A 0.1-ohm slope, 2V dropout and 5mA ground current are explicit approximations. */
static void le_regulator_stamp(cd_circuit *c,unsigned n) {
    CdElectrical *e=c->electrical;
    int in=e->parent[le_pin(n,false,0)],ref=e->parent[le_pin(n,false,1)],out=e->parent[le_pin(n,true,0)];
    double nominal=cd_regulator_voltage((cd_type)c->circuit.node[n].type),sign=nominal<0?-1:1;
    unsigned mode=e->regulator_mode[n];
    le_stamp(e,in,out,1e-9,0);le_stamp(e,in,ref,1e-9,0);le_stamp(e,out,ref,1e-9,0);
    if(mode==1)le_control(e,in,out,ref,out,10,-10*nominal);
    else if(mode==2)le_control(e,in,out,in,out,10,sign*20);
    else if(mode==3)le_stamp(e,in,out,0,-sign);
    /* Ground current does not disappear when the pass element stops charging
       an output capacitor. That discontinuity made the two modes oscillate.
       A continuous shunt reaches 5mA at 2V and stays limited above it. Its own
       active set is independent of the output pass element. */
    if(!e->power_off) {
        if(e->regulator_bias_high[n])le_stamp(e,in,ref,0,-sign*.005);
        else le_stamp(e,in,ref,.0025,0);
    }
}
/* Update the regulator model during a solver iteration. */
static bool le_regulator_iterate(cd_circuit*c,unsigned n) {
    CdElectrical *e=c->electrical;
    int in=e->parent[le_pin(n,false,0)],ref=e->parent[le_pin(n,false,1)],out=e->parent[le_pin(n,true,0)];
    double nominal=cd_regulator_voltage((cd_type)c->circuit.node[n].type),sign=nominal<0?-1:1;
    double vin=sign*(e->voltage[in]-e->voltage[ref]),vout=sign*(e->voltage[out]-e->voltage[ref]);
    if(!e->power_off&&(vin>35.000001||vin < -0.300001)) {
        char msg[160];snprintf(msg,sizeof msg,"Regulator node %u: input polarity/rating exceeded (%.4g V; correct polarity, max 35 V)",n,sign*vin);
        e->fault_node=(int)n;le_error(c,msg);return false;
    }
    bool bias=e->regulator_bias_high[n]!=0;
    bool next_bias=!e->power_off && vin > 2+(bias?-1e-7:1e-7);
    e->regulator_bias_high[n]=(unsigned char)next_bias;
    unsigned old=e->regulator_mode[n],mode=old;
    double target=fmin(fabs(nominal),fmax(0,vin-2)),demand=(target-vout)*10;
    unsigned active=vin<fabs(nominal)+2?2:1;
    if(e->power_off||vin<=2)mode=0;
    else if(old==0) {if(demand>1e-7)mode=active;}
    else if(old==3) {if(demand<1-1e-7)mode=active;}
    else if(demand>1+1e-7)mode=3;
    else if(demand < -1e-7)mode=0;
    else mode=active;
    e->regulator_mode[n]=(unsigned char)mode;return mode!=old || bias!=next_bias;
}
#include "audio_electrical.h"
/* Backward-Euler companion: (L/h+R)i = v + (L/h)i_previous.
   Current signs are into P1 and S1; reversing the secondary negates M. */
static void le_transformer(cd_circuit*c,unsigned n,bool accept) {
    CdElectrical*e=c->electrical;const cd_transformer_model*m=&e->transformer[n];
    double lp=m->primary_h,ls=lp/(m->ratio*m->ratio),mutual=(m->reversed?-1:1)*m->coupling*sqrt(lp*ls);
    double g[2][2]={{0}},history[2]={e->winding_i[n][0],e->winding_i[n][1]};
    if(e->dt>0) {
        double a=lp/e->dt+m->primary_r,b=mutual/e->dt,d=ls/e->dt+m->secondary_r,det=a*d-b*b;
        g[0][0]=d/det;g[1][1]=a/det;g[0][1]=g[1][0]=-b/det;
        double hp=(lp*history[0]+mutual*history[1])/e->dt,hs=(mutual*history[0]+ls*history[1])/e->dt;
        history[0]=g[0][0]*hp+g[0][1]*hs;history[1]=g[1][0]*hp+g[1][1]*hs;
    }
    int p[2]={e->parent[le_pin(n,false,0)],e->parent[le_pin(n,true,0)]};
    int q[2]={e->parent[le_pin(n,false,1)],e->parent[le_pin(n,true,1)]};
    double v[2]={e->voltage[p[0]]-e->voltage[q[0]],e->voltage[p[1]]-e->voltage[q[1]]};
    if(accept) {
        if(e->dt>0)for(unsigned k=0;k<2;k++)e->winding_i[n][k]=g[k][0]*v[0]+g[k][1]*v[1]+history[k];
        e->current[n]=e->winding_i[n][0];
    } else for(unsigned k=0;k<2;k++) {
        le_stamp(e,p[k],q[k],e->dt>0?g[k][k]:1e-12,-history[k]);
        if(e->dt>0)le_control(e,p[k],q[k],p[1-k],q[1-k],g[k][1-k],0);
    }
}
#include "crystal_sim.h"
#include "unbuffered_sim.h"
#include "electrical_linear.h"
/* Assemble and solve the matrix for the current electrical timestep. */
static bool le_solve(cd_circuit *c) {
    CdElectrical *e = c->electrical;
    GrCircuit *g = &c->circuit;
    int count = 0;
    if (!le_nets(c))
        return false;
    for (unsigned slot = 0, i; slot < e->pin_count && (i = (unsigned)e->pin[slot], true); slot++)
        if (e->parent[i] == (int)i && e->passive[i] && !isfinite(e->fixed[i])) {
            if (count == e->matrix_limit)
                return le_error(c, "Electrical matrix capacity exceeded");
            e->index[i] = count++;
        }
    /* At zero elapsed time a capacitor holds its accepted voltage exactly.
       A C/1ps surrogate creates catastrophic conditioning when a plate is
       dangling or a timer input has only numerical leakage to ground. Use
       modified nodal voltage constraints instead. A spanning forest omits
       redundant constraints for parallel capacitors. */
    int cap_index[CD_MAX_NODES], constraint_parent[LE_PINS];
    unsigned char hold_cap[CD_MAX_NODES] = {0};
    if (!e->contacts_valid) {
        memset(e->contacts, 0, sizeof e->contacts);
        for (unsigned n = 0; n < g->nodes; n++) {
            int type = g->node[n].type;
            if (type == GC_JUNCTION || le_sink(type)) continue;
            for (unsigned side = 0; side < 2; side++)
                for (unsigned pin = 0; pin < (side ? (unsigned)gr_gate_outputs(type) : g->node[n].inputs); pin++) {
                    if (type == GC_NE555 && side == 0 && pin < 3) continue;
                    e->contacts[e->parent[le_pin(n, side != 0, pin)]]++;
                }
        }
        e->contacts_valid = true;
    }
    bool constraints_ready = false;
    for (unsigned n = 0; n < g->nodes; n++) {
        cap_index[n] = -1;
        if (!le_capacitor(g->node[n].type) && g->node[n].type!=GC_CRYSTAL)
            continue;
        int a = e->parent[le_pin(n, false, 0)], b = e->parent[le_pin(n, true, 0)];
        hold_cap[n] = e->dt==0 || (g->node[n].type!=GC_CRYSTAL && (e->contacts[a]<=1||e->contacts[b]<=1));
        if (!hold_cap[n])
            continue;
        if (!constraints_ready) {
            for (unsigned slot = 0; slot < e->pin_count; slot++)
                constraint_parent[e->pin[slot]] = e->pin[slot];
            int fixed = -1;
            for (unsigned slot = 0; slot < e->pin_count; slot++) {
                int pin = e->pin[slot];
                if (e->parent[pin] == pin && isfinite(e->fixed[pin])) {
                    if (fixed < 0) fixed = pin;
                    else le_union(constraint_parent, fixed, pin);
                }
            }
            constraints_ready = true;
        }
        if (le_root(constraint_parent, a) == le_root(constraint_parent, b))
            continue;
        if (count == e->matrix_limit)
            return le_error(c, "Electrical matrix capacity exceeded by capacitor constraints");
        cap_index[n] = count++;
        le_union(constraint_parent, a, b);
    }
    if (count >= e->matrix_stride && count > 0) {
        int stride = count + 1;
        double *data = realloc(e->matrix_data, (size_t)count * stride * sizeof *data);
        if (!data)
            return le_error(c, "Cannot allocate electrical matrix");
        e->matrix_data = data;
        e->matrix_stride = stride;
        for (int i = 0; i < count; i++)
            e->matrix[i] = data + (size_t)i * stride;
    }
    for (int i = 0; i < count; i++) {
        memset(e->matrix[i], 0, (size_t)count * sizeof e->matrix[i][0]);
        e->matrix[i][e->matrix_stride - 1] = 0;
    }
    for (unsigned n = 0; n < g->nodes; n++)
        if (cap_index[n] >= 0) {
            int row = cap_index[n], a = e->parent[le_pin(n, false, 0)],
                b = e->parent[le_pin(n, true, 0)];
            int ia = e->index[a], ib = e->index[b];
            e->matrix[row][e->matrix_stride - 1] = e->charge[n];
            if (ia >= 0) {
                e->matrix[ia][row] += 1;
                e->matrix[row][ia] += 1;
            } else
                e->matrix[row][e->matrix_stride - 1] -= e->fixed[a];
            if (ib >= 0) {
                e->matrix[ib][row] -= 1;
                e->matrix[row][ib] -= 1;
            } else
                e->matrix[row][e->matrix_stride - 1] += e->fixed[b];
        }
    for (unsigned n = 0; n < g->nodes; n++) {
        int t = g->node[n].type;
        if(au_node(c,n))au_stamp(c,n);
        if((t==GC_COMPARATOR684 || t==GC_COMPARATOR686) && e->logic[n].q_pullup_ohms>0 && !e->power_off)
            for(unsigned p=8;p<16;p++)
                le_stamp(e,e->parent[le_pin(n,false,p)],e->parent[le_pin(n,false,g->node[n].inputs-2)],1/e->logic[n].q_pullup_ohms,0);
        if (cd_resistor_elements((cd_type)t) && e->parameter[n] > 0)
            for (unsigned p = 0; p < cd_resistor_elements((cd_type)t); p++)
                le_stamp(e, e->parent[le_pin(n, false, cd_isolated_resistors((cd_type)t) ? p : 0)],
                         e->parent[le_pin(n, true, p)], 1 / e->parameter[n], 0);
        if (t==GC_POTENTIOMETER && e->parameter[n]>0) {
            double position=e->pot_position[n];
            for (unsigned p=0;p<2;p++) {
                double r=e->parameter[n]*(p?1-position:position);
                if (r>0) le_stamp(e,e->parent[le_pin(n,false,p)],e->parent[le_pin(n,true,0)],1/r,0);
            }
        }
        if (le_segments(t))
            for (unsigned p=0;p<8;p++) {
                bool on=(e->segment_on[n]&(1u<<p))!=0;
                double conductance=on?1/e->led_rs[n]:1e-9;
                int segment=e->parent[le_pin(n,false,p)], common=e->parent[le_pin(n,false,8)];
                le_stamp(e,t==GC_DISPLAY7_CA?common:segment,t==GC_DISPLAY7_CA?segment:common,
                         conductance,on?conductance*e->led_vf[n]:0);
            }
        if(cd_is_audio_device((cd_type)t)){la_stamp(c,n);continue;}
        if(cd_is_regulator((cd_type)t)){le_regulator_stamp(c,n);continue;}
        if(t==GC_TRANSFORMER){le_transformer(c,n,false);continue;}
        if(t==GC_CRYSTAL){cx_stamp(c,n,hold_cap[n]!=0);continue;}
        if (!le_branch(t))
            continue;
        if (t == GC_RESISTOR && e->parameter[n] == 0)
            continue;
        if (le_capacitor(t) && hold_cap[n])
            continue; /* exact hold constraint above */
        int a = e->parent[le_pin(n, false, 0)], b = e->parent[le_pin(n, true, 0)];
        double conductance =
            t == GC_RESISTOR ? 1 / e->parameter[n] : e->parameter[n] / (e->dt > 0 ? e->dt : 1e-12);
        double history = le_capacitor(t) ? conductance * e->charge[n] : 0;
        if(le_capacitor(t)&&e->dt>0&&cx_load_cap(c,n)){conductance=2*e->parameter[n]/e->dt;history=conductance*e->charge[n]+e->current[n];}
        if (t == GC_LED2) {
            conductance = e->led_on[n] ? 1.0 / e->led_rs[n] : 1e-9;
            history = e->led_on[n] ? conductance * le_led_vf(c, n) : 0;
        }
        if (cd_is_diode((cd_type)t)) {
            const cd_diode_model *m = &e->diode[n];
            int mode = e->diode_mode[n];
            conductance = mode == 1 ? 1 / m->rs : mode == -1 ? 1 / m->rz : 1e-9;
            history = mode == 1    ? conductance * m->vf
                      : mode == -1 ? -conductance * le_diode_knee(m)
                                   : 0;
            if (m->cj > 0 && e->dt > 0) {
                double gc = m->cj / e->dt;
                conductance += gc;
                history += gc * e->charge[n];
            }
        }
        if (t == GC_INDUCTOR) {
            conductance = e->dt > 0 ? e->dt / e->parameter[n] : 1e-12;
            history = -e->inductor_i[n];
        }
        if(t==GC_AC_SOURCE) {
            const cd_ac_model*m=&e->ac[n];
            double v=e->power_off?0:m->offset+m->peak*sin(6.283185307179586*remainder(c->runtime.time*m->hz,1)+m->phase*.017453292519943295);
            conductance=1/m->resistance;history=-conductance*v;
        }
        if (t == GC_BATTERY) {
            if (a == b) {
                e->fault_node = (int)n;
                return le_error(c, "Short circuit: battery terminals are connected together");
            }
            conductance = 100;
            history = -100 * e->parameter[n];
        }
        if (t == GC_VOLTMETER) {
            conductance = 1e-9;
            history = 0;
        }
        if (t == GC_AMMETER) {
            conductance = 100;
            history = 0;
        }
        le_stamp(e, a, b, conductance, history);
    }
    for (unsigned n = 0; n < g->nodes; n++)
        if (e->master[n]) {
            int lo = e->parent[le_pin(n, false, 3)], hi = e->parent[le_pin(n, false, 2)];
            le_stamp(e, hi, lo, 1e-9, 0);
            for (unsigned p = 0; p < 2; p++)
                if (p ? e->master[n]->sda : e->master[n]->scl)
                    le_stamp(e, e->parent[le_pin(n, false, p)], lo, .01, 0);
        }
    for (unsigned n = 0; n < g->nodes; n++)
        if (e->eeprom[n]) {
            if(e->eeprom[n]->is_rtc)cx_rtc_stamp(c,n);
            int lo = e->parent[le_pin(n, false, 7)], hi = e->parent[le_pin(n, false, 6)];
            if (e->eeprom[n]->is_rtc && e->eeprom[n]->rtc.mfp)
                le_stamp(e, e->parent[le_pin(n, true, 0)], lo, .01, 0);
            le_stamp(e, hi, lo, 1e-9, 0); /* numerical supply reference, not an ICC model */
            if (e->eeprom[n]->drive && !e->power_off) {
                int sda = e->parent[le_pin(n, false, 1)];
                if (isfinite(e->fixed[sda]) && e->fixed[sda] - e->voltage[lo] > .7) {
                    e->fault_node = (int)n;
                    char message[160];
                    snprintf(
                        message, sizeof message,
                        "I2C SDA contention at EEPROM node %u: use open-drain drivers and pull-ups",
                        n);
                    return le_error(c, message);
                }
                le_stamp(e, sda, lo, .01, 0); /* 100 ohm behavioural LOW driver */
            }
        }
    for (unsigned n = 0; n < g->nodes; n++)
        if (g->node[n].type == GC_NE555) {
            const cd_timer_model *m = &e->timer[n];
            int lo = e->parent[le_pin(n, false, 5)], hi = e->parent[le_pin(n, false, 4)];
            int cv = e->parent[le_pin(n, false, 3)], out = e->parent[le_pin(n, true, 0)];
            int dis = e->parent[le_pin(n, true, 1)];
            le_stamp(e, hi, cv, 1 / m->divider, 0);
            le_stamp(e, cv, lo, 1 / (2 * m->divider), 0);
            le_stamp(e, hi, lo, m->iquiescent / 5, 0);
            for (unsigned pin = 0; pin < 3; pin++)
                le_stamp(e, e->parent[le_pin(n, false, pin)], lo, 1e-12, 0);
            le_stamp(e, out, lo, 1e-12, 0);
            le_stamp(e, dis, lo, 1e-12, 0);
            if (e->timer_ready[n]) {
                if (e->timer_on[n])
                    le_stamp(e, out, hi, 1 / m->rsource, -m->drop / m->rsource);
                else {
                    le_stamp(e, out, lo, 1 / m->rsink, 0);
                }
                if (!e->timer_dis_high[n])
                    le_stamp(e, dis, lo, 1 / m->rdischarge, 0);
            }
        }
    for (unsigned n = 0; n < g->nodes; n++)
        if (cd_is_transistor((cd_type)g->node[n].type)) {
            const cd_transistor_model *m = &e->transistor[n];
            int b = e->parent[le_pin(n, false, 0)], co = e->parent[le_pin(n, true, 0)],
                em = e->parent[le_pin(n, true, 1)];
            double af = m->beta / (m->beta + 1), ar = m->reverse_beta / (m->reverse_beta + 1);
            double ef = le_bjt_exp(e->bjt_be[n], m->thermal_voltage),
                   er = le_bjt_exp(e->bjt_bc[n], m->thermal_voltage);
            double gf = m->saturation_current * ef / m->thermal_voltage;
            double gr = m->saturation_current * af / ar * er / m->thermal_voltage;
            double hf = gf * e->bjt_be[n] - m->saturation_current * (ef - 1);
            double hr = gr * e->bjt_bc[n] - m->saturation_current * af / ar * (er - 1);
            double sign = cd_is_pnp((cd_type)g->node[n].type) ? -1 : 1;
            hf *= sign;
            hr *= sign;
            le_stamp(e, b, em, gf, hf);
            le_control(e, co, b, b, em, af * gf, af * hf);
            le_stamp(e, b, co, gr, hr);
            le_control(e, em, b, b, co, ar * gr, ar * hr);
            le_stamp(e, b, em, 1e-12, 0);
            le_stamp(e, b, co, 1e-12, 0);
            le_stamp(e, co, em, 1e-12, 0);
        }
    double result[LE_UNKNOWNS];
    if (!le_linear_solve(c, count, result)) return false;
    for (unsigned slot = 0, i; slot < e->pin_count && (i = (unsigned)e->pin[slot], true); slot++)
        if (e->parent[i] == (int)i) {
            if (isfinite(e->fixed[i]))
                e->voltage[i] = e->fixed[i];
            else if (e->index[i] >= 0)
                e->voltage[i] = result[e->index[i]];
        }
    for (unsigned n = 0; n < g->nodes; n++)
        for (unsigned p = 0; p < g->node[n].inputs; p++) {
            int root = e->parent[le_pin(n, false, p)];
            c->runtime.level[n][p] = (uint8_t)(!e->floating[root] && e->voltage[root] >= 2.5);
        }
    return true;
}
/* Per-node pending events use inertial cancellation. Unspecified maxima are
   metadata; execution uses the typical path values. */
#include "latch573.h"
#include "counter16x.h"
#include "counter19x.h"
#include "comparator85.h"
#include "comparator68x.h"
/* Resolve a 138 output even when irrelevant address/enable inputs are unknown.
   Disabled outputs are driven HIGH, never high impedance. */
static unsigned le_decoder138(const unsigned char *input, unsigned output) {
    if (input[3] == CD_HIGH || input[4] == CD_HIGH || input[5] == CD_LOW)
        return CD_HIGH;
    bool known = true;
    for (unsigned bit = 0; bit < 3; bit++) {
        if (input[bit] >= CD_UNKNOWN) known = false;
        else if (input[bit] != ((output >> bit) & 1u)) return CD_HIGH;
    }
    return known && input[3] == CD_LOW && input[4] == CD_LOW && input[5] == CD_HIGH
               ? CD_LOW : CD_UNKNOWN;
}
/* Active-low BCD decoder. A known mismatching bit excludes an output even
   when another input is floating/unknown. Codes 10-15 select no output. */
static unsigned le_decoder42(const unsigned char *input, unsigned output) {
    bool known = true;
    for (unsigned bit = 0; bit < 4; bit++) {
        if (input[bit] >= CD_UNKNOWN) known = false;
        else if (input[bit] != ((output >> bit) & 1u)) return CD_HIGH;
    }
    return known ? CD_LOW : CD_UNKNOWN;
}
#include "standard_ic.h"
/* Evaluate logic components against the current electrical state. */
static bool le_logic(cd_circuit *c, unsigned n) {
    if(au_node(c,n))return au_iterate(c,n);
    if(ls_standard(c->circuit.node[n].type)) return le_standard_ic(c,n);
    if (c->circuit.node[n].type == GC_COUNTER19X) return le_counter19x(c,n);
    if (c->circuit.node[n].type == GC_COUNTER16X) return le_counter16x(c,n);
    if (c->circuit.node[n].type == GC_HCT573)
        return le_latch573(c, n);
    CdElectrical *e = c->electrical;
    unsigned count = c->circuit.node[n].inputs - 2;
    const cd_logic_model *m = &e->logic[n];
    int type = c->circuit.node[n].type;
    int hi = e->parent[le_pin(n, false, count)], lo = e->parent[le_pin(n, false, count + 1)];
    double vh = e->voltage[hi], vl = e->voltage[lo], supply = vh - vl;
    bool connected = e->logic_ground[n] && !e->floating[hi] && !e->floating[lo] &&
                     !e->unknown[hi] && !e->unknown[lo];
    bool changed = fabs(e->logic_hi[n] - vh) > 1e-9 || fabs(e->logic_lo[n] - vl) > 1e-9;
    e->logic_hi[n] = vh;
    e->logic_lo[n] = vl;
    bool pin_changed[CD_LOGIC_INPUTS] = {0};
    bool any = false, all = true, uncertain = false, low = false;
    unsigned ones = 0;
    double scale = m->thresholds_relative ? supply : 1;
    bool schmitt_power = connected && !e->power_off && supply >= m->vmin && supply <= m->vmax;
    for (unsigned k = 0; k < count; k++) {
        int root = e->parent[le_pin(n, false, k)];
        double v = e->voltage[root] - vl;
        unsigned state = e->floating[root] || e->unknown[root] ||
                                 (m->schmitt_trigger && !schmitt_power) ? CD_UNKNOWN
                         : v <= m->vil * scale                 ? CD_LOW
                         : v >= m->vih * scale                 ? CD_HIGH
                         : m->schmitt_trigger                  ? e->logic_input[n][k]
                                                               : CD_UNKNOWN;
        pin_changed[k] = state != e->logic_input[n][k];
        e->logic_input[n][k] = (unsigned char)state;
        uncertain |= state == CD_UNKNOWN;
        any |= state == CD_HIGH;
        all &= state == CD_HIGH;
        low |= state == CD_LOW;
        ones += state == CD_HIGH;
    }
    unsigned compare[3] = {0};
    if (type == GC_COMPARATOR85) lc85_states(e->logic_input[n], compare);
    unsigned relation = (type == GC_COMPARATOR684 || type == GC_COMPARATOR688 || type == GC_COMPARATOR686)
                            ? lc68x_relation(e->logic_input[n]) : 0;
    unsigned mask = 0, outputs = (unsigned)gr_gate_outputs(type);
    for (unsigned output = 0; output < outputs; output++) {
        unsigned desired = CD_UNDRIVEN;
        double rise = 0, fall = 0;
        bool input_changed = false;
        for (unsigned k = 0; k < count; k++)
            if (pin_changed[k] &&
                (type != GC_MUX2 || k == 2 * output || k == 2 * output + 1 || k >= 8) &&
                (type != GC_COMPARATOR686 || lc686_path(k,output))) {
                input_changed = true;
                rise = fmax(rise, type == GC_COMPARATOR85 ? lc85_delay(m,k,output,true,false) : (type == GC_COMPARATOR684 || type == GC_COMPARATOR686) ? lc684_delay(m,k,output,true,false) : m->tplh_ns[k]);
                fall = fmax(fall, type == GC_COMPARATOR85 ? lc85_delay(m,k,output,false,false) : (type == GC_COMPARATOR684 || type == GC_COMPARATOR686) ? lc684_delay(m,k,output,false,false) : m->tphl_ns[k]);
            }
        if (connected && fabs(supply) > 1e-9) {
            if (supply < m->vmin || supply > m->vmax)
                desired = CD_UNKNOWN;
            else if (type == GC_COMPARATOR686)
                desired = lc686_state(e->logic_input[n],relation,output);
            else if (type == GC_COMPARATOR684)
                desired = lc68x_state(relation,output);
            else if (type == GC_COMPARATOR688) {
                unsigned eq=lc68x_state(relation,0), enable=e->logic_input[n][16];
                desired=enable==CD_HIGH || eq==CD_HIGH ? CD_HIGH : enable==CD_LOW ? eq : CD_UNKNOWN;
            }
            else if (type == GC_COMPARATOR85)
                desired = compare[output];
            else if (type == GC_DECODER42)
                desired = le_decoder42(e->logic_input[n], output);
            else if (type == GC_DECODER138)
                desired = le_decoder138(e->logic_input[n], output);
            else if (type == GC_MUX2) {
                unsigned a = e->logic_input[n][2 * output], b = e->logic_input[n][2 * output + 1],
                         select = e->logic_input[n][8], enable = e->logic_input[n][9];
                unsigned data = select == CD_LOW    ? a
                                : select == CD_HIGH ? b
                                : a == b            ? a
                                                    : CD_UNKNOWN;
                desired = enable == CD_HIGH  ? CD_LOW
                          : enable == CD_LOW ? data
                          : data == CD_LOW   ? CD_LOW
                                             : CD_UNKNOWN;
            } else {
                if (type == GC_AND || type == GC_NAND)
                    desired = low ? CD_LOW : all ? CD_HIGH : CD_UNKNOWN;
                else if (type == GC_OR || type == GC_NOR)
                    desired = any ? CD_HIGH : uncertain ? CD_UNKNOWN : CD_LOW;
                else if (type == GC_NOT)
                    desired = uncertain ? CD_UNKNOWN : any ? CD_LOW : CD_HIGH;
                else
                    desired = uncertain ? CD_UNKNOWN : ones % 2 ? CD_HIGH : CD_LOW;
                if ((type == GC_NAND || type == GC_NOR || type == GC_XNOR) && desired < CD_UNKNOWN)
                    desired ^= 1;
            }
        }
        unsigned old = e->logic_state[n][output];
        if (desired >= CD_UNKNOWN) {
            e->logic_pending[n][output] = 0;
            e->logic_state[n][output] = (unsigned char)desired;
            e->logic_target[n][output] = (unsigned char)desired;
        } else if (desired == old) {
            e->logic_pending[n][output] = 0;
            e->logic_target[n][output] = (unsigned char)desired;
        } else {
            if (!e->logic_pending[n][output] || e->logic_target[n][output] != desired) {
                if (!input_changed)
                    for (unsigned k = 0; k < count; k++)
                        if ((type != GC_MUX2 || k == 2 * output || k == 2 * output + 1 || k >= 8) &&
                            (type != GC_COMPARATOR686 || lc686_path(k,output))) {
                            rise = fmax(rise, type == GC_COMPARATOR85 ? lc85_delay(m,k,output,true,false) : (type == GC_COMPARATOR684 || type == GC_COMPARATOR686) ? lc684_delay(m,k,output,true,false) : m->tplh_ns[k]);
                            fall = fmax(fall, type == GC_COMPARATOR85 ? lc85_delay(m,k,output,false,false) : (type == GC_COMPARATOR684 || type == GC_COMPARATOR686) ? lc684_delay(m,k,output,false,false) : m->tphl_ns[k]);
                        }
                e->logic_due[n][output] =
                    c->runtime.time + (desired == CD_HIGH ? rise : fall) * 1e-9;
                e->logic_target[n][output] = (unsigned char)desired;
                e->logic_pending[n][output] = 1;
            }
            if (e->logic_due[n][output] <= c->runtime.time) {
                e->logic_state[n][output] = (unsigned char)desired;
                e->logic_pending[n][output] = 0;
            }
        }
        changed |= old != e->logic_state[n][output];
        if (e->logic_state[n][output] == CD_HIGH)
            mask |= 1u << output;
    }
    c->runtime.output[n] = (uint16_t)mask;
    return changed;
}
/* Update the transistor model during a solver iteration. */
static bool le_bjt_iterate(cd_circuit *c, unsigned n) {
    CdElectrical *e = c->electrical;
    double vb = e->voltage[e->parent[n * CD_PIN_STRIDE]],
           vc = e->voltage[e->parent[n * CD_PIN_STRIDE + CD_PIN_OUTPUT]],
           ve = e->voltage[e->parent[n * CD_PIN_STRIDE + CD_PIN_OUTPUT + 1]];
    double sign = cd_is_pnp((cd_type)c->circuit.node[n].type) ? -1 : 1;
    double raw[2] = {sign * (vb - ve), sign * (vb - vc)};
    double *state[2] = {&e->bjt_be[n], &e->bjt_bc[n]};
    bool changed = false;
    for (unsigned p = 0; p < 2; p++) {
        double old = *state[p], value = raw[p];
        changed |= fabs(value - old) > 1e-8;
        if (value > .4 && value > old + .08)
            value = fmax(.4, old) + .08;
        *state[p] = value;
    }
    return changed;
}
/* Update the output and discharge state of a simulated 555 timer. */
static bool le_timer(cd_circuit *c, unsigned n) {
    CdElectrical *e = c->electrical;
    const cd_timer_model *m = &e->timer[n];
    int hi = e->parent[le_pin(n, false, 4)], lo = e->parent[le_pin(n, false, 5)];
    double supply = e->voltage[hi] - e->voltage[lo];
    bool ready = e->timer_grounded[n] && !e->floating[hi] && !e->floating[lo] &&
                 supply >= m->vmin && supply <= m->vmax;
    if (e->rail_managed[n]) {
        int p = lr_find(c, e->power_id[n]), g = lr_find(c, e->ground_id[n]);
        ready &= p >= 0 && g >= 0 && cd_is_power_rail((cd_type)c->circuit.node[p].type) &&
                 cd_is_ground_rail((cd_type)c->circuit.node[g].type);
    }
    bool old_ready = e->timer_ready[n] != 0;
    bool old_out = e->timer_on[n] != 0, old_dis = e->timer_dis_high[n] != 0;
    e->timer_ready[n] = ready;
    if (!ready) {
        e->timer_latch[n] = e->timer_on[n] = e->timer_dis_high[n] = 0;
        e->timer_reset[n] = 0;
        e->timer_pending[n][0] = e->timer_pending[n][1] = 0;
    } else if (e->dt == 0) {
        double reset = e->voltage[e->parent[le_pin(n, false, 1)]] - e->voltage[lo];
        double cv = e->voltage[e->parent[le_pin(n, false, 3)]] - e->voltage[lo];
        double trig = e->voltage[e->parent[le_pin(n, false, 0)]] - e->voltage[lo];
        double thres = e->voltage[e->parent[le_pin(n, false, 2)]] - e->voltage[lo];
        bool resetting = reset < m->reset;
        bool latch = e->timer_latch[n] != 0;
        if (resetting)
            latch = false;
        else if (trig < cv * .5)
            latch = true;
        else if (thres > cv)
            latch = false;
        e->timer_latch[n] = latch;
        for (unsigned channel = 0; channel < 2; channel++) {
            unsigned char *state = channel ? &e->timer_dis_high[n] : &e->timer_on[n];
            if (latch == (*state != 0))
                e->timer_pending[n][channel] = 0;
            else {
                bool reset_override = !channel && resetting && !e->timer_reset[n];
                if (!e->timer_pending[n][channel] || e->timer_target[n][channel] != latch ||
                    reset_override) {
                    double ns = channel     ? (latch ? m->discharge_off_ns : m->discharge_on_ns)
                                : resetting ? m->reset_ns
                                : latch     ? m->trigger_ns
                                            : m->threshold_ns;
                    e->timer_due[n][channel] = c->runtime.time + ns * 1e-9;
                    e->timer_target[n][channel] = latch;
                    e->timer_pending[n][channel] = 1;
                }
                if (e->timer_due[n][channel] <= c->runtime.time) {
                    *state = e->timer_target[n][channel];
                    e->timer_pending[n][channel] = 0;
                }
            }
        }
        e->timer_reset[n] = resetting;
    }
    c->runtime.output[n] = ready && e->timer_on[n];
    return ready != old_ready || old_out != (e->timer_on[n] != 0) ||
           old_dis != (e->timer_dis_high[n] != 0);
}
#include "flipflop_sim.h"
#include "rtcc_electrical.h"
#include "i2c_master_electrical.h"
/* Drive EEPROM bus outputs from the current transfer state. */
static bool le_eeprom(cd_circuit *c, unsigned n) {
    CdElectrical *e = c->electrical;
    LeEeprom *s = e->eeprom[n];
    int lo = e->parent[le_pin(n, false, 7)], hi = e->parent[le_pin(n, false, 6)];
    double v = e->voltage[hi] - e->voltage[lo];
    bool powered = !e->power_off && e->logic_ground[n] && !e->floating[hi] && v >= s->model.vmin &&
                   v <= s->model.vmax;
    bool rtc_changed = s->is_rtc ? le_rtc_update(c, n, 0) : false;
    if (!powered) {
        bool changed = s->drive || rtc_changed;
        if (!s->is_rtc)
            ei_reset(s);
        else {
            s->seen = s->drive = s->pending = false;
            s->state = EI_IDLE;
        }
        return changed;
    }
    s->powered = true;
    bool due_changed = ei_advance(s, c->runtime.time);
    unsigned levels = 0;
    for (unsigned p = 0; p < (s->is_rtc ? 2u : 5u); p++) {
        int pin = e->parent[le_pin(n, false, p)];
        double x = e->voltage[pin] - e->voltage[lo];
        if (!e->floating[pin] && !e->unknown[pin] && x > (v < 2.5 ? .2 : .3) * v && x < .7 * v &&
            p < 2 && s->seen) {
            if (p == 0 ? s->scl : s->sda)
                levels |= 1u << p;
            continue;
        }
        if (e->floating[pin] || e->unknown[pin] || (x > (v < 2.5 ? .2 : .3) * v && x < .7 * v)) {
            /* Undefined WP is write-protected; undefined bus/address cannot ACK. */
            if (p == 4) {
                levels |= 1u << 4;
                continue;
            }
            bool changed = s->drive || due_changed;
            s->seen = false;
            s->state = EI_IDLE;
            s->pending = s->drive = s->writing = false;
            return changed;
        }
        if (x >= .7 * v)
            levels |= 1u << p;
    }
    int result =
        ei_sample(s, levels & 1, levels & 2, (levels >> 2) & 3, levels & 16, c->runtime.time, v);
    if (result < 0) {
        char message[160];
        snprintf(message, sizeof message, "I2C EEPROM node %u: SCL exceeds model frequency limit",
                 n);
        e->fault_node = (int)n;
        le_error(c, message);
    }
    return result > 0 || due_changed || rtc_changed;
}
/* Classify installed components once; absent device families need no scans
   during each nonlinear iteration. Reset invalidates this structural index. */
static void le_groups(cd_circuit *c) {
    CdElectrical *e = c->electrical;
    if (e->groups_valid) return;
    memset(e->group_count,0,sizeof e->group_count);
    e->simple_step = true; e->step_base_valid = false;
    for (unsigned n = 0; n < c->circuit.nodes; n++) {
        int t=c->circuit.node[n].type;
        if(t==GC_CRYSTAL || t==GC_MCP7940N || t==GC_AC_SOURCE || t==GC_TRANSFORMER || t==GC_INDUCTOR) e->simple_step=false;
#define LE_ADD(list, condition) if (condition) e->node_list[list][e->group_count[list]++] = n
        LE_ADD(LE_AUDIO_NODES, cd_is_audio_device((cd_type)t));
        LE_ADD(LE_AMP_NODES, cd_is_opamp((cd_type)t) || t==GC_LM386);
        LE_ADD(LE_REGULATOR_NODES, cd_is_regulator((cd_type)t));
        LE_ADD(LE_MASTER_NODES, e->master[n]); LE_ADD(LE_EEPROM_NODES,e->eeprom[n]);
        LE_ADD(LE_BJT_NODES, cd_is_transistor((cd_type)t)); LE_ADD(LE_TIMER_NODES,t==GC_NE555);
        LE_ADD(LE_LOGIC_NODES, cd_is_logic((cd_type)t)); LE_ADD(LE_DIODE_NODES,cd_is_diode((cd_type)t));
        LE_ADD(LE_SEGMENT_NODES, le_segments(t)); LE_ADD(LE_LED_NODES,t==GC_LED2);
        LE_ADD(LE_RAIL_NODES, e->rail_managed[n] && cd_needs_rails((cd_type)t) &&
               !cd_is_logic((cd_type)t) && t!=GC_NE555 && t!=GC_CLOCK && !cd_audio_rails((cd_type)t));
        LE_ADD(LE_GENERIC_NODES,!cd_is_audio_device((cd_type)t) && t!=GC_NE555 && !cd_is_logic((cd_type)t));
        LE_ADD(LE_CLOCK_NODES,t==GC_CLOCK || t==GC_PSG_PLAYER);
        LE_ADD(LE_SCOPE_NODES,t==GC_SCOPE);
#undef LE_ADD
    }
    e->groups_valid=true;
}
/* Resolve device outputs and voltages until the mixed-signal circuit settles. */
static bool le_settle(const GrCircuit *unused, GrCircuitRuntime *r, void *context) {
    (void)unused;
    cd_circuit *c = context;
    CdElectrical *e = c->electrical;
    GrCircuit *g = &c->circuit;
    le_groups(c);
    if (e->settle_valid && !e->fault && e->settle_time == r->time &&
        e->settle_dt == e->dt && !memcmp(e->settle_output, r->output, sizeof e->settle_output) &&
        !memcmp(e->settle_input, r->input, sizeof e->settle_input) &&
        !memcmp(e->settle_q, r->q, sizeof e->settle_q))
        return true;
    e->settle_valid = false;
    /* Refresh companion coefficients from the last accepted state before
       assembling a new time point, rather than solving once with stale history. */
    if (e->dt > 0)
        LE_EACH(e, LE_AMP_NODES, n)
            if (cd_is_opamp((cd_type)g->node[n].type) || g->node[n].type == GC_LM386)
                for (unsigned ch = 0; ch < cd_opamp_sections((cd_type)g->node[n].type); ch++)
                    if (e->audio[n]->amp[ch].valid) {
                        int ids[8]; double coeff[8], constant; unsigned count;
                        la_amp_target(c,n,ch,ids,coeff,&count,&constant);
                    }
    unsigned passes = (unsigned)g->nodes + 32;
    for (unsigned n = 0; n < g->nodes; n++)
        if (cd_is_transistor((cd_type)g->node[n].type)||au_node(c,n))
            passes += 96;
    for (unsigned pass = 0; pass < passes; pass++) {
        if (!le_solve(c))
            return false;
        bool led_changed = la_digital(c);
        LE_EACH(e, LE_AUDIO_NODES, n) if(e->audio[n])led_changed|=la_amp_iterate(c,n);
        LE_EACH(e, LE_REGULATOR_NODES, n) if(cd_is_regulator((cd_type)g->node[n].type)) {
            led_changed |= le_regulator_iterate(c,n);
            if(e->fault)return false;
        }
        LE_EACH(e, LE_MASTER_NODES, n)
            if (e->master[n])
                led_changed |= le_master(c, n);
        LE_EACH(e, LE_EEPROM_NODES, n)
            if (e->eeprom[n]) {
                led_changed |= le_eeprom(c, n);
                if(e->eeprom[n]->is_rtc)led_changed |= cx_rtc_iterate(c,n);
                if (e->fault)
                    return false;
            }
        LE_EACH(e, LE_BJT_NODES, n)
            if (cd_is_transistor((cd_type)g->node[n].type))
                led_changed |= le_bjt_iterate(c, n);
        LE_EACH(e, LE_TIMER_NODES, n)
            if (g->node[n].type == GC_NE555)
                led_changed |= le_timer(c, n);
        LE_EACH(e, LE_LOGIC_NODES, n)
            if (cd_is_logic((cd_type)g->node[n].type)) {
                led_changed |= le_logic(c, n);
                if (e->fault)
                    return false;
            }
        LE_EACH(e, LE_DIODE_NODES, n)
            if (cd_is_diode((cd_type)g->node[n].type)) {
                const cd_diode_model *m = &e->diode[n];
                double v = le_difference(c, n);
                int mode =
                    v > m->vf + (e->diode_mode[n] == 1 ? -1e-7 : 1e-7) ? 1
                    : m->vz > 0 && v < -le_diode_knee(m) + (e->diode_mode[n] == -1 ? 1e-7 : -1e-7)
                        ? -1
                        : 0;
                led_changed |= mode != e->diode_mode[n];
                e->diode_mode[n] = (signed char)mode;
            }
        LE_EACH(e, LE_SEGMENT_NODES, n) if (le_segments(g->node[n].type)) {
            unsigned mask=0;
            double cathode=e->voltage[e->parent[le_pin(n,false,8)]];
            for (unsigned p=0;p<8;p++) {
                double v=(g->node[n].type==GC_DISPLAY7_CA?-1:1)*(e->voltage[e->parent[le_pin(n,false,p)]]-cathode);
                if (v>e->led_vf[n]+((e->segment_on[n]&(1u<<p))?-1e-7:1e-7)) mask|=1u<<p;
            }
            led_changed|=mask!=e->segment_on[n]; e->segment_on[n]=(unsigned char)mask;
        }
        LE_EACH(e, LE_LED_NODES, n)
            if (g->node[n].type == GC_LED2) {
                bool on = le_difference(c, n) > le_led_vf(c, n) + (e->led_on[n] ? -1e-7 : 1e-7);
                led_changed |= on != (e->led_on[n] != 0);
                e->led_on[n] = (unsigned char)on;
            }
        LE_EACH(e, LE_RAIL_NODES, n)
            if (e->rail_managed[n] && cd_needs_rails((cd_type)g->node[n].type) &&
                !cd_is_logic((cd_type)g->node[n].type) && g->node[n].type != GC_NE555 &&
                g->node[n].type != GC_CLOCK && !cd_audio_rails((cd_type)g->node[n].type)) {
                int power = lr_find(c, e->power_id[n]), ground = lr_find(c, e->ground_id[n]);
                bool ready = false;
                if (power >= 0 && ground >= 0 && cd_is_power_rail((cd_type)g->node[power].type) &&
                    cd_is_ground_rail((cd_type)g->node[ground].type)) {
                    double v = e->voltage[e->parent[le_pin(power, true, 0)]] -
                               e->voltage[e->parent[le_pin(ground, true, 0)]];
                    ready = cd_is_flipflop((cd_type)g->node[n].type)
                                ? v >= e->ff[n].vmin && v <= e->ff[n].vmax
                                : v >= 4.5 && v <= 5.5;
                }
                led_changed |= ready != (e->rail_ready[n] != 0);
                e->rail_ready[n] = ready;
                if (!ready) {
                    r->q[n] = 0;
                    r->output[n] = 0;
                    memset(r->level[n], 0, sizeof r->level[n]);
                }
            }
        if (!le_flipflops(c, &led_changed))
            return false;
        uint16_t before[CD_MAX_NODES];
        memcpy(before, r->output, sizeof before);
        LE_EACH(e, LE_GENERIC_NODES, n) {
            int t = g->node[n].type;
            if (cd_is_audio_device((cd_type)t) || t == GC_NE555 || cd_is_logic((cd_type)t) ||
                (e->rail_managed[n] && cd_needs_rails((cd_type)t) && t != GC_CLOCK &&
                 !e->rail_ready[n]))
                continue;
            bool all = true, any = false;
            int ones = 0;
            for (unsigned p = 0; p < g->node[n].inputs; p++) {
                bool v = r->level[n][p] != 0;
                all &= v;
                any |= v;
                ones += v;
            }
            if (t == GC_CLOCK && g->node[n].inputs == 3) {
                int hi = e->parent[le_pin(n, false, 1)], lo = e->parent[le_pin(n, false, 2)];
                bool powered = e->clock_wired[n] && e->clock_grounded[n] && !e->floating[hi] &&
                               !e->floating[lo] && fabs(e->voltage[hi] - e->voltage[lo]) > 1e-7;
                e->clock_powered[n] = powered;
                int en = e->parent[le_pin(n, false, 0)];
                r->level[n][0] =
                    powered && !e->floating[en] && e->voltage[en] - e->voltage[lo] >= 2.5;
                if (!r->level[n][0]) {
                    r->output[n] = 0;
                    r->phase[n] = 0;
                }
                continue;
            }
            int reference = e->parent[le_pin(n, g->node[n].inputs == 0, 0)];
            if (e->require_ground && !le_passive(t) && e->floating[reference]) {
                r->output[n] = 0;
                r->phase[n] = 0;
                continue;
            }
            if (t == GC_LED2)
                r->output[n] = (uint8_t)(!e->floating[e->parent[le_pin(n, false, 0)]] &&
                                         le_branch_current(c, n) >= .0001);
            else if (le_segments(t)) {
                unsigned mask=0;
                int common=e->parent[le_pin(n,false,8)];
                for(unsigned p=0;p<8;p++) {
                    int pin=e->parent[le_pin(n,false,p)];
                    if(!e->floating[common] && !e->floating[pin] &&
                       (t==GC_DISPLAY7_CA?-1:1)*(e->voltage[pin]-e->voltage[common])>=e->led_vf[n]+.0001*e->led_rs[n]) mask|=1u<<p;
                }
                r->output[n]=(uint16_t)mask;
            }
            else if (le_passive(t)) {
                unsigned mask = 0;
                for (int p = 0; p < gr_gate_outputs(t); p++) {
                    int root = e->parent[le_pin(n, true, (unsigned)p)];
                    if (!e->floating[root] && e->voltage[root] >= 2.5)
                        mask |= 1u << p;
                }
                r->output[n] = (uint8_t)mask;
            } else if (t == GC_LATCH) {
                if (r->level[n][1])
                    r->q[n] = r->level[n][0];
                r->output[n] = gr_circuit_q(r->q[n] != 0);
            } else if (gr_gate_memory(t))
                continue;
            else {
                bool v = t == GC_UNUSED7 ? r->input[n] != 0
                         : t == GC_PWR   ? true
                         : (t == GC_GND || t == GC_GROUND_MARKER) ? false
                         : t == GC_NOT   ? !any
                         : t == GC_AND   ? all
                         : t == GC_NAND  ? !all
                         : t == GC_OR    ? any
                         : t == GC_NOR   ? !any
                         : t == GC_XOR   ? (ones % 2) != 0
                         : t == GC_XNOR  ? (ones % 2) == 0
                                         : any;
                r->output[n] = (uint8_t)v;
            }
        }
        if (!led_changed && !memcmp(before, r->output, sizeof before)) {
            if (!le_check_polarity(c))
                return false;
            e->fault = false;
            e->fault_node = -1;
            e->settle_time = r->time;
            e->settle_dt = e->dt;
            memcpy(e->settle_output, r->output, sizeof e->settle_output);
            memcpy(e->settle_input, r->input, sizeof e->settle_input);
            memcpy(e->settle_q, r->q, sizeof e->settle_q);
            e->settle_valid = true;
            return true;
        }
    }
    return le_error(c, "Combinational electrical feedback did not settle");
}
/* Check whether the terminal belongs to an analogue-driven island. */
static bool le_analogue_island(const cd_circuit*c,int root){
 CdElectrical*e=c->electrical;int island=le_root(e->island,root);
 for(unsigned n=0;n<c->circuit.nodes;n++) {
  if((c->circuit.node[n].type==GC_AC_SOURCE||c->circuit.node[n].type==GC_BATTERY)&&le_root(e->island,e->parent[le_pin(n,true,0)])==island)return true;
  if(c->circuit.node[n].type==GC_TRANSFORMER)for(unsigned side=0;side<2;side++)if(le_root(e->island,e->parent[le_pin(n,side!=0,0)])==island)return true;
 }
 return false;
}
/* Commit device and solver history for the accepted timepoint. */
static void le_accept(cd_circuit *c) {
    la_accept(c);
    for(unsigned n=0;n<c->circuit.nodes;n++)if(au_node(c,n))au_accept(c,n);
    for(unsigned n=0;n<c->circuit.nodes;n++)if(c->electrical->eeprom[n]&&c->electrical->eeprom[n]->is_rtc)cx_rtc_accept(c,n);
    CdElectrical *e = c->electrical;
    e->settle_valid = false; /* Accepted capacitor/diode charge changes the equations. */
    for (unsigned n = 0; n < c->circuit.nodes; n++) {
        int t = c->circuit.node[n].type;
        if(t==GC_TRANSFORMER){le_transformer(c,n,true);continue;}
        if(t==GC_CRYSTAL){cx_accept(c,n);continue;}
        if (!le_branch(t))
            continue;
        if (e->require_ground && e->floating[e->parent[le_pin(n, false, 0)]] && !le_analogue_island(c,e->parent[le_pin(n,false,0)])) {
            e->current[n] = 0;
            continue; /* retain capacitor charge while unpowered */
        }
        double v =
            e->voltage[e->parent[le_pin(n, false, 0)]] - e->voltage[e->parent[le_pin(n, true, 0)]];
        if (t == GC_INDUCTOR) {
            if (e->dt > 0)
                e->inductor_i[n] += e->dt * v / e->parameter[n];
            e->current[n] = e->inductor_i[n];
        } else if (le_capacitor(t)) {
            e->current[n] = e->dt > 0 ? (cx_load_cap(c,n)?2*e->parameter[n]*(v-e->charge[n])/e->dt-e->current[n]:e->parameter[n]*(v-e->charge[n])/e->dt) : 0;
            int a = e->parent[le_pin(n, false, 0)], b = e->parent[le_pin(n, true, 0)];
            if (e->dt > 0 || (isfinite(e->fixed[a]) && isfinite(e->fixed[b])))
                e->charge[n] = v;
        } else if (cd_is_diode((cd_type)t)) {
            e->current[n] = le_branch_current(c, n);
            if (e->dt > 0)
                e->charge[n] = v;
        } else if (t == GC_RESISTOR)
            e->current[n] = e->parameter[n] > 0 ? v / e->parameter[n] : 0;
        else
            e->current[n] = le_branch_current(c, n);
    }
}
/* Load the requested crystal. */
static bool le_crystal_load(const cd_circuit *c, unsigned cap) {
    const CdElectrical *e = c->electrical;
    int a = e->parent[le_pin(cap, false, 0)], b = e->parent[le_pin(cap, true, 0)];
    LE_EACH(e, LE_EEPROM_NODES, n)
        if (c->circuit.node[n].type == GC_MCP7940N) {
            int ground = e->parent[le_pin(n, false, 7)];
            for (unsigned p = 2; p < 4; p++) {
                int x = e->parent[le_pin(n, false, p)];
                if ((a == x && b == ground) || (b == x && a == ground))
                    return true;
            }
        }
    return false;
}
/* Choose a timestep small enough to observe circuit transitions. */
static double le_step_size(const cd_circuit *c) {
    CdElectrical *e=c->electrical;
    bool simple=e->net_cache_allowed && e->simple_step;
    if(simple && e->step_base_valid &&
       !memcmp(e->step_parameter,e->parameter,c->circuit.nodes*sizeof(double)))
        return fmin(e->step_base,la_quantum(c));
    double resistance = 1e99, capacitance = 1e99;
    for (unsigned n = 0; n < c->circuit.nodes; n++) {
        if (c->circuit.node[n].type == GC_RESISTOR && c->electrical->parameter[n] > 0)
            resistance = fmin(resistance, c->electrical->parameter[n]);
        if (le_capacitor(c->circuit.node[n].type) && !le_crystal_load(c, n))
            capacitance = fmin(capacitance, c->electrical->parameter[n]);
    }
    double quantum = fmax(1e-5, fmin(1.0 / 240, resistance * capacitance / 16));
    if(simple) {
        memcpy(e->step_parameter,e->parameter,c->circuit.nodes*sizeof(double));
        e->step_base=quantum; e->step_base_valid=true;
        return fmin(quantum,la_quantum(c));
    }
    for(unsigned n=0;n<c->circuit.nodes;n++) {
        if(au_node(c,n))quantum=fmin(quantum,au_quantum(c,n));
        if(c->circuit.node[n].type==GC_MCP7940N)quantum=fmin(quantum,1/(64*32768.));
        if(c->circuit.node[n].type==GC_CRYSTAL)quantum=fmin(quantum,1/(64*c->electrical->parameter[n]));
        if(c->circuit.node[n].type==GC_AC_SOURCE)quantum=fmin(quantum,1/(256*c->electrical->ac[n].hz));
        if(c->circuit.node[n].type==GC_TRANSFORMER){const cd_transformer_model*m=&c->electrical->transformer[n];
            double ls=m->primary_h/(m->ratio*m->ratio);
            quantum=fmin(quantum,fmax(1e-9,(1-m->coupling)*fmin(m->primary_h/m->primary_r,ls/m->secondary_r)/32));}
    }
    for (unsigned n = 0; n < c->circuit.nodes; n++) {
        const LeEeprom *ee = c->electrical->eeprom[n];
        if (!ee || !ee->is_rtc || !(ee->data[7] & 64) || !ee->rtc.main || !ee->rtc.oscillator ||
            !(ee->data[3] & 32))
            continue;
        bool wired = false;
        for (unsigned w = 0; w < c->circuit.wires; w++) {
            const GrWire *x = &c->circuit.wire[w];
            wired |= (x->source == n && !(x->flags & 1)) || (x->target == n && (x->flags & 2));
        }
        if (wired) {
            double hz = (ee->data[7] & 4) ? 64 : (double[]){1, 4096, 8192, 32768}[ee->data[7] & 3];
            double phase =
                ((ee->data[7] & 3) == 3 && !(ee->data[7] & 4)) ? ee->rtc.raw_phase : ee->rtc.phase;
            double edge = (floor(phase * 2 * hz + 1e-9) + 1) / (2 * hz);
            quantum = fmin(quantum, fmax(1e-12, (edge - phase) / fmax(.000001, ee->rtc.rate)));
        }
    }
    for (unsigned n = 0; n < c->circuit.nodes; n++)
        if (c->circuit.node[n].type == GC_INDUCTOR) {
            const CdElectrical *e = c->electrical;
            double conductance = 0, local_c = 1e99;
            for (unsigned p = 0; p < 2; p++) {
                int root = e->parent[le_pin(n, p != 0, 0)];
                if (isfinite(e->fixed[root]))
                    continue;
                for (unsigned r = 0; r < c->circuit.nodes; r++)
                    if (e->parent[le_pin(r, false, 0)] == root ||
                        e->parent[le_pin(r, true, 0)] == root) {
                        if (c->circuit.node[r].type == GC_RESISTOR && e->parameter[r] > 0)
                            conductance += 1 / e->parameter[r];
                        if (le_capacitor(c->circuit.node[r].type))
                            local_c = fmin(local_c, e->parameter[r]);
                    }
            }
            if (conductance > 0 && fabs(le_difference(c, n)) > 1e-8)
                quantum = fmin(quantum, fmax(1e-12, e->parameter[n] * conductance / 32));
            if (local_c < 1e99)
                quantum = fmin(quantum, fmax(1e-12, sqrt(e->parameter[n] * local_c) / 32));
        }
    for (unsigned timer = 0; timer < c->circuit.nodes; timer++)
        if (c->circuit.node[timer].type == GC_NE555) {
            const CdElectrical *e = c->electrical;
            /* Bound comparator timing using resistors on the timing net.
               Unrelated LED/collector resistors and the isolated CONT divider
               must not force tiny steps. General R/C integration remains bounded
               above; direct DISCH and CONT capacitors include internal paths. */
            double rt = 1e99, ct = 1e99;
            for (unsigned cap = 0; cap < c->circuit.nodes; cap++)
                if (le_capacitor(c->circuit.node[cap].type)) {
                    bool timing = false;
                    for (unsigned side = 0; side < 2; side++) {
                        int root = e->parent[le_pin(cap, side != 0, 0)];
                        bool input = root == e->parent[le_pin(timer, false, 0)] ||
                                     root == e->parent[le_pin(timer, false, 2)];
                        bool control = root == e->parent[le_pin(timer, false, 3)];
                        timing |= input || control;
                        if (control)
                            rt = fmin(rt, e->timer[timer].divider * (2.0 / 3));
                        if (input || control || root == e->parent[le_pin(timer, true, 1)])
                            for (unsigned r = 0; r < c->circuit.nodes; r++)
                                if (c->circuit.node[r].type == GC_RESISTOR && e->parameter[r] > 0 &&
                                    (e->parent[le_pin(r, false, 0)] == root ||
                                     e->parent[le_pin(r, true, 0)] == root))
                                    rt = fmin(rt, e->parameter[r]);
                        if (root == e->parent[le_pin(timer, true, 1)]) {
                            timing = true;
                            if (!e->timer_dis_high[timer])
                                rt = fmin(rt, e->timer[timer].rdischarge);
                        }
                    }
                    if (timing)
                        ct = fmin(ct, e->parameter[cap]);
                }
            if (ct < 1e99)
                quantum = fmin(quantum, fmax(1e-12, rt * ct / 256));
        }
    for (unsigned n = 0; n < c->circuit.nodes; n++) {
        if (c->circuit.node[n].type != GC_CLOCK || !c->runtime.level[n][0] ||
            c->electrical->parameter[n] <= 0 || c->runtime.clock_folded[n])
            continue;
        double half = .5 / c->electrical->parameter[n];
        double edge = fmax(half * 1e-10, half - c->runtime.phase[n]);
        quantum = fmin(quantum, edge);
    }
    return fmin(quantum,la_quantum(c));
}

/* Compute the instantaneous current or voltage observed by a meter. */
static bool le_meter_value(const cd_circuit *c, unsigned n, double *value) {
    if (!c || !value || !c->ready || c->electrical->fault || n >= c->circuit.nodes)
        return false;
    int t = c->circuit.node[n].type;
    if (t != GC_VOLTMETER && t != GC_AMMETER)
        return false;
    if (cd_is_floating(c, n, false, 0) || cd_is_floating(c, n, true, 0)) {
        int a=c->electrical->parent[le_pin(n,false,0)],b=c->electrical->parent[le_pin(n,true,0)];
        if(le_root(c->electrical->island,a)!=le_root(c->electrical->island,b)||!le_analogue_island(c,a))return false;
    }
    if(c->electrical->unknown[c->electrical->parent[le_pin(n,false,0)]]||c->electrical->unknown[c->electrical->parent[le_pin(n,true,0)]])return false;
    *value = t == GC_VOLTMETER ? le_difference(c, n) : le_branch_current(c, n);
    return isfinite(*value);
}
