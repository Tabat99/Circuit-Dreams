/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Device snapshots and input-to-output inertial timing. */
bool cd_is_logic(cd_type t) {
    return (t >= CD_AND && t <= CD_XNOR) || t == CD_MUX2 || t == CD_HCT573 || t == CD_DECODER138 || t == CD_DECODER42 || t == CD_COMPARATOR85 || t == CD_COMPARATOR684 || t == CD_COMPARATOR686 || t == CD_COMPARATOR688 || t == CD_COUNTER16X || t == CD_COUNTER19X || (t >= CD_SHIFT595 && t <= CD_SCHMITT14) || t == CD_DRIVER4511 || (t >= CD_BUFFER244 && t <= CD_LM319);
}
/* Check whether the specified logic type supports Schmitt-trigger inputs. */
bool cd_schmitt_supported(cd_type t) {
    return t == CD_AND || t == CD_NAND || t == CD_OR || t == CD_NOR ||
           t == CD_XOR || t == CD_NOT;
}
/* Fill in a generic logic model. */
void cd_logic_generic(cd_logic_model *m) {
    memset(m, 0, sizeof *m);
    for(unsigned v=0;v<2;v++)for(unsigned k=0;k<2;k++)m->disable_ns[v][k]=-1;
    strcpy(m->id, "generic");
    strcpy(m->part, "Generic");
    strcpy(m->manufacturer, "Unspecified");
    strcpy(m->revision, "1");
    for(unsigned p=0;p<2;p++)for(unsigned q=0;q<3;q++)m->encoder_ns[p][q]=m->encoder_max_ns[p][q]=-1;
    m->vnom = 5;
    m->vmin = 4.5;
    m->vmax = 5.5;
    m->vil = 1.5;
    m->vih = 3.5;
    for (unsigned k=0;k<2;k++) {
        m->counter_rco_ns[k] = m->counter_rco_max_ns[k] = -1;
        m->counter_borrow_ns[k] = m->counter_borrow_max_ns[k] = -1;
    }
    for (unsigned k = 0; k < 4; k++) m->compare_typ_ns[k] = m->compare_max_ns[k] = -1;
    for (unsigned word=0;word<2;word++)
        for (unsigned edge=0;edge<2;edge++)
            m->magnitude_ns[word][edge]=m->magnitude_max_ns[word][edge]=-1;
    for (unsigned k = 0; k < CD_LOGIC_INPUTS; k++) {
        m->tplh_ns[k] = m->tphl_ns[k] = 10;
        m->tplh_max_ns[k] = m->tphl_max_ns[k] = -1;
    }
}
/* Validate a token used in a logic model record. */
static bool lm_token(const char *s, size_t size) {
    if (!memchr(s, 0, size) || !*s)
        return false;
    for (; *s; s++)
        if (!((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') ||
              *s == '_' || *s == '-' || *s == '.'))
            return false;
    return true;
}
/* Set the simulated logic configuration. */
bool cd_logic_configure(cd_circuit *c, unsigned n, const cd_logic_model *m) {
    if (!c || !m || n >= c->circuit.nodes || !cd_is_logic((cd_type)c->circuit.node[n].type) ||
        !lm_token(m->id, sizeof m->id) || !lm_token(m->part, sizeof m->part) ||
        !lm_token(m->manufacturer, sizeof m->manufacturer) ||
        !lm_token(m->revision, sizeof m->revision) || !isfinite(m->vmin) || !isfinite(m->vmax) ||
        m->vmin <= 0 || m->vmax < m->vmin || m->vmax > 1000 || !isfinite(m->vil) ||
        !isfinite(m->vih) || m->vil < 0 || m->vih <= m->vil || m->vih > m->vmax ||
        !isfinite(m->vnom) || m->vnom < m->vmin || m->vnom > m->vmax)
        return fail(c, "Invalid logic device identity, limits or path timing");
    if(c->circuit.node[n].type==GC_LM319&&(!m->open_collector||m->q_pullup_ohms!=0))return fail(c,"LM319 has uncommitted open-collector outputs; external pull-ups are required");
    if(m->analogue_unbuffered && (c->circuit.node[n].type!=GC_NOT || m->schmitt_trigger))
        return fail(c,"Analogue/unbuffered mode is NOT-only and cannot use Schmitt inputs");
    if (m->schmitt_trigger && !cd_schmitt_supported((cd_type)c->circuit.node[n].type))
        return fail(c, "Schmitt inputs are only available on AND, NAND, OR, NOR, XOR and NOT gates");
    if(!isfinite(m->q_pullup_ohms) || m->q_pullup_ohms<0 || (m->q_pullup_ohms>0 && m->q_pullup_ohms<1e-6) || m->q_pullup_ohms>1e12 ||
       ((m->open_collector||m->q_pullup_ohms>0) && c->circuit.node[n].type!=GC_COMPARATOR684 && c->circuit.node[n].type!=GC_COMPARATOR686 && c->circuit.node[n].type!=GC_LM319))
        return fail(c,"Invalid comparator output topology or internal pull-up");
    for (unsigned word=0;word<2;word++) for (unsigned edge=0;edge<2;edge++) {
        double a=m->magnitude_ns[word][edge], b=m->magnitude_max_ns[word][edge];
        if(!isfinite(a)||!isfinite(b)||(a!=-1&&(a<0||a>1e9))||
           (b!=-1&&(b<0||b>1e9||(a>=0&&b<a))))
            return fail(c,"Invalid magnitude comparator path timing");
    }
    const double counter_times[] = {m->counter_setup_ns,m->counter_hold_ns,m->counter_pulse_ns,
                                    m->counter_clear_pulse_ns,m->counter_recovery_ns,m->counter_load_recovery_ns};
    for (unsigned k=0;k<6;k++) if (!isfinite(counter_times[k]) || counter_times[k]<0 || counter_times[k]>1e9)
        return fail(c,"Invalid counter timing");
    for (unsigned k=0;k<2;k++) {
        double a=m->counter_rco_ns[k], b=m->counter_rco_max_ns[k];
        if (!isfinite(a)||!isfinite(b)||(a!=-1&&(a<0||a>1e9))||(b!=-1&&(b<0||b>1e9||(a>=0&&b<a))))
            return fail(c,"Invalid counter carry timing");
    }
    for(unsigned k=0;k<2;k++) {
        double a=m->counter_borrow_ns[k],b=m->counter_borrow_max_ns[k];
        if(!isfinite(a)||!isfinite(b)||(a!=-1&&(a<0||a>1e9))||(b!=-1&&(b<0||b>1e9||(a>=0&&b<a))))
            return fail(c,"Invalid borrow timing");
    }
    for(unsigned p=0;p<2;p++)for(unsigned q=0;q<3;q++) {
        double a=m->encoder_ns[p][q],b=m->encoder_max_ns[p][q];
        if(!isfinite(a)||!isfinite(b)||(a!=-1&&(a<0||a>1e9))||(b!=-1&&(b<0||b>1e9||(a>=0&&b<a))))return fail(c,"Invalid encoder path timing");
    }
    const double serial_times[]={m->serial_stage_setup_ns,m->serial_clear_pulse_ns,m->serial_recovery_ns};
    for(unsigned k=0;k<3;k++)if(!isfinite(serial_times[k]) || serial_times[k]<0 || serial_times[k]>1e9)return fail(c,"Invalid serial device timing");
    for(unsigned v=0;v<2;v++)for(unsigned k=0;k<2;k++) {
        double d=m->disable_ns[v][k];if(!isfinite(d)||(d!=-1&&(d<0||d>1e9)))return fail(c,"Invalid tri-state disable timing");
    }
    const double latch_times[] = {m->latch_setup_ns, m->latch_hold_ns, m->latch_pulse_ns,
                                  m->latch_disable_ns};
    for (unsigned k = 0; k < 4; k++)
        if (!isfinite(latch_times[k]) || latch_times[k] < 0 || latch_times[k] > 1e9)
            return fail(c, "Invalid latch timing");
    if (m->thresholds_relative && m->vih > 1)
        return fail(c, "Relative logic thresholds must be fractions of supply");
    for (unsigned k = 0; k < 4; k++) {
        double t = m->compare_typ_ns[k], v = m->compare_max_ns[k];
        if (!isfinite(t) || !isfinite(v) || (t != -1 && (t < 0 || t > 1e9)) ||
            (v != -1 && (v < 0 || v > 1e9 || (t >= 0 && v < t))))
            return fail(c, "Invalid comparator path timing");
    }
    for (unsigned k = 0; k < CD_LOGIC_INPUTS; k++) {
        double a = m->tplh_ns[k], b = m->tphl_ns[k], am = m->tplh_max_ns[k], bm = m->tphl_max_ns[k];
        if (!isfinite(a) || !isfinite(b) || a < 0 || b < 0 || a > 1e9 || b > 1e9 || !isfinite(am) ||
            !isfinite(bm) || (am != -1 && (am < a || am > 1e9)) ||
            (bm != -1 && (bm < b || bm > 1e9)))
            return fail(c, "Invalid logic device identity, limits or path timing");
    }
    c->electrical->logic[n] = *m;
    c->ready = false;
    return true;
}
/* Copy the configured logic parameters to the caller. */
bool cd_logic_parameters(const cd_circuit *c, unsigned n, cd_logic_model *m) {
    if (!c || !m || n >= c->circuit.nodes || !cd_is_logic((cd_type)c->circuit.node[n].type))
        return false;
    *m = c->electrical->logic[n];
    return true;
}
/* Read the stored state of a latch output before output-enable gating. */
cd_signal_state cd_latch_state(const cd_circuit *c, unsigned n, unsigned bit) {
    if (!c || !c->ready || n >= c->circuit.nodes || bit >= 8 ||
        c->circuit.node[n].type != GC_HCT573 || !c->electrical->latch_seen[n])
        return CD_UNDRIVEN;
    return (cd_signal_state)c->electrical->latch_data[n][bit];
}
/* Read the logic model's output state for a node. */
cd_signal_state cd_logic_output_state(const cd_circuit *c, unsigned n) {
    if(!c || !c->ready || n>=c->circuit.nodes || !cd_is_logic((cd_type)c->circuit.node[n].type))return CD_UNDRIVEN;
    return c->electrical->logic[n].open_collector ? cd_terminal_state(c,n,true,0)
                                                 : (cd_signal_state)c->electrical->logic_state[n][0];
}
/* Read the resolved logic level or unknown state at a terminal. */
cd_signal_state cd_terminal_state(const cd_circuit *c, unsigned n, bool out, unsigned p) {
    if (!c || !c->ready || n >= c->circuit.nodes ||
        p >= (unsigned)(out ? gr_gate_outputs(c->circuit.node[n].type) : c->circuit.node[n].inputs))
        return CD_UNDRIVEN;
    int root = c->electrical->parent[n * CD_PIN_STRIDE + (out ? CD_PIN_OUTPUT : 0) + p];
    if (c->electrical->unknown[root])
        return CD_UNKNOWN;
    if (c->electrical->floating[root])
        return CD_UNDRIVEN;
    double v = c->electrical->voltage[root];
    if ((c->circuit.node[n].type == GC_EEPROM1026 || c->circuit.node[n].type == GC_MCP7940N) &&
        !out && p < 5) {
        const CdElectrical *e = c->electrical;
        double lo = e->voltage[e->parent[n * CD_PIN_STRIDE + 7]];
        double supply = e->voltage[e->parent[n * CD_PIN_STRIDE + 6]] - lo;
        if (e->power_off || supply < e->eeprom[n]->model.vmin || supply > e->eeprom[n]->model.vmax)
            return CD_UNDRIVEN;
        v -= lo;
        return v <= (supply < 2.5 ? .2 : .3) * supply ? CD_LOW
               : v >= .7 * supply                     ? CD_HIGH
                                                      : CD_UNKNOWN;
    }
    if (cd_is_logic((cd_type)c->circuit.node[n].type) &&
        (out || p < c->circuit.node[n].inputs - 2u)) {
        v -= c->electrical->logic_lo[n];
        const cd_logic_model *m = &c->electrical->logic[n];
        double scale =
            m->thresholds_relative ? c->electrical->logic_hi[n] - c->electrical->logic_lo[n] : 1;
    if (m->schmitt_trigger && !out) {
            double supply = c->electrical->logic_hi[n] - c->electrical->logic_lo[n];
            if (c->electrical->power_off || !c->electrical->logic_ground[n] ||
                supply < m->vmin || supply > m->vmax)
                return CD_UNKNOWN;
            return (cd_signal_state)c->electrical->logic_input[n][p];
        }
        if(m->analogue_unbuffered) {
            double supply=c->electrical->logic_hi[n]-c->electrical->logic_lo[n];
            if(!c->electrical->unbuffered_powered[n])return CD_UNDRIVEN;
            return v<=.3*supply?CD_LOW:v>=.7*supply?CD_HIGH:CD_UNKNOWN;
        }
        double low=m->vil*scale,high=m->vih*scale;
        int type=c->circuit.node[n].type;double supply=c->electrical->logic_hi[n]-c->electrical->logic_lo[n];
        if(type==GC_SRAM1008){low=.6;high=.7*supply;}
        if(type==GC_SRAM4008){low=supply>=4.5?.8:.6;high=supply>=4.5?2.4:2.2;}
        return v<=low?CD_LOW:v>=high?CD_HIGH:CD_UNKNOWN;
    }
    return v >= 2.5 ? CD_HIGH : CD_LOW;
}
