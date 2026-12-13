/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Octal transparent latch. Stored bits are independent of the tri-state drivers. */
static bool le_latch_fault(cd_circuit *c, unsigned n, const char *rule) {
    char msg[160];
    snprintf(msg, sizeof msg, "Latch timing violation at node %u: %s", n, rule);
    c->electrical->fault_node = (int)n;
    le_error(c, msg);
    return false;
}
/* Evaluate 573 latch outputs and validate timing transitions. */
static bool le_latch573(cd_circuit *c, unsigned n) {
    CdElectrical *e = c->electrical;
    const cd_logic_model *m = &e->logic[n];
    double now = c->runtime.time;
    int hi = e->parent[le_pin(n, false, 10)], lo = e->parent[le_pin(n, false, 11)];
    double vh = e->voltage[hi], vl = e->voltage[lo], supply = vh - vl;
    bool power = e->logic_ground[n] && !e->floating[hi] && !e->floating[lo] && !e->unknown[hi] &&
                 !e->unknown[lo] && supply >= m->vmin && supply <= m->vmax && !e->power_off;
    bool changed = fabs(e->logic_hi[n] - vh) > 1e-9 || fabs(e->logic_lo[n] - vl) > 1e-9;
    e->logic_hi[n] = vh;
    e->logic_lo[n] = vl;
    unsigned input[10];
    bool delta[10];
    for (unsigned p = 0; p < 10; p++) {
        int root = e->parent[le_pin(n, false, p)];
        double v = e->voltage[root] - vl;
        double scale = m->thresholds_relative ? supply : 1;
        input[p] = e->floating[root] || e->unknown[root] ? CD_UNKNOWN
                   : v <= m->vil * scale                 ? CD_LOW
                   : v >= m->vih * scale                 ? CD_HIGH
                                                         : CD_UNKNOWN;
        delta[p] = input[p] != e->logic_input[n][p];
    }
    bool seen = e->latch_seen[n] != 0;
    unsigned old_le = e->latch_le[n];
    if (!power) {
        e->latch_seen[n] = 0;
        for (unsigned p = 0; p < 8; p++)
            e->latch_data[n][p] = CD_UNKNOWN;
    } else {
        for (unsigned p = 0; p < 8; p++)
            if (delta[p]) {
                if (seen && old_le == CD_LOW &&
                    now - e->latch_close[n] < m->latch_hold_ns * 1e-9 - 1e-15)
                    return le_latch_fault(c, n, "data hold after LE falling");
                e->latch_change[n][p] = now;
            }
        if (input[8] == CD_HIGH && (!seen || old_le != CD_HIGH))
            e->latch_open[n] = now;
        if (seen && old_le == CD_HIGH && input[8] == CD_LOW) {
            if (now - e->latch_open[n] < m->latch_pulse_ns * 1e-9 - 1e-15)
                return le_latch_fault(c, n, "minimum LE high pulse");
            for (unsigned p = 0; p < 8; p++) {
                if (now - e->latch_change[n][p] < m->latch_setup_ns * 1e-9 - 1e-15)
                    return le_latch_fault(c, n, "data setup before LE falling");
                e->latch_data[n][p] = (unsigned char)input[p];
            }
            e->latch_close[n] = now;
        }
        if (input[8] == CD_HIGH)
            for (unsigned p = 0; p < 8; p++)
                e->latch_data[n][p] = (unsigned char)input[p];
        else if (input[8] == CD_UNKNOWN)
            for (unsigned p = 0; p < 8; p++)
                if (e->latch_data[n][p] != input[p])
                    e->latch_data[n][p] = CD_UNKNOWN;
        if (!seen)
            e->latch_close[n] = -1e30; /* Startup-low LE is not a capture. */
        e->latch_seen[n] = 1;
    }
    e->latch_le[n] = (unsigned char)input[8];
    for (unsigned p = 0; p < 10; p++)
        e->logic_input[n][p] = (unsigned char)input[p];
    unsigned mask = 0;
    for (unsigned p = 0; p < 8; p++) {
        unsigned desired = !power                ? CD_UNDRIVEN
                           : input[9] == CD_HIGH ? CD_UNDRIVEN
                           : input[9] == CD_LOW  ? e->latch_data[n][p]
                                                 : CD_UNKNOWN;
        unsigned old = e->logic_state[n][p];
        if (!power || desired == CD_UNKNOWN) {
            e->logic_state[n][p] = (unsigned char)desired;
            e->logic_pending[n][p] = 0;
        } else if (desired == old)
            e->logic_pending[n][p] = 0;
        else {
            if (!e->logic_pending[n][p] || e->logic_target[n][p] != desired) {
                double delay = 0;
                if (desired == CD_UNDRIVEN)
                    delay = m->latch_disable_ns;
                else {
                    /* OE enables storage even when LE is low. Data while closed
                       must not cancel or postpone that independent driver event. */
                    if (delta[9] || old == CD_UNDRIVEN)
                        delay = desired == CD_HIGH ? m->tplh_ns[9] : m->tphl_ns[9];
                    if (delta[8])
                        delay = fmax(delay, desired == CD_HIGH ? m->tplh_ns[8] : m->tphl_ns[8]);
                    if (input[8] == CD_HIGH && delta[p])
                        delay = fmax(delay, desired == CD_HIGH ? m->tplh_ns[p] : m->tphl_ns[p]);
                    if (delay == 0 && !delta[8] && !delta[9] && !delta[p])
                        delay = desired == CD_HIGH ? m->tplh_ns[p] : m->tphl_ns[p];
                }
                e->logic_due[n][p] = now + delay * 1e-9;
                e->logic_target[n][p] = (unsigned char)desired;
                e->logic_pending[n][p] = 1;
            }
            if (e->logic_due[n][p] <= now) {
                e->logic_state[n][p] = (unsigned char)desired;
                e->logic_pending[n][p] = 0;
            }
        }
        changed |= old != e->logic_state[n][p];
        if (e->logic_state[n][p] == CD_HIGH)
            mask |= 1u << p;
    }
    c->runtime.output[n] = (unsigned char)mask;
    return changed;
}
