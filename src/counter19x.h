/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* 192 (BCD) / 193 (binary): UP, DOWN, D0..D3, /LOAD, CLR.
   CLR is active HIGH; the inactive clock must remain HIGH. */
static unsigned lc19_data(const unsigned *in) {
    unsigned values = 0;
    for (unsigned v = 0; v < 16; v++) {
        bool allowed = true;
        for (unsigned p = 0; p < 4; p++)
            allowed &= lc16_allows(in[2 + p], (v >> p) & 1);
        if (allowed)
            values |= 1u << v;
    }
    return values;
}
/* Calculate the possible next counts from clear, load, and clock inputs. */
static unsigned lc19_next(unsigned old, const unsigned *in, unsigned up, unsigned down, bool bcd) {
    unsigned result = 0;
    for (unsigned clear = 0; clear < 2; clear++)
        if (lc16_allows(in[7], clear)) {
            if (clear) {
                result |= 1;
                continue;
            }
            for (unsigned load = 0; load < 2; load++)
                if (lc16_allows(in[6], load)) {
                    if (!load) {
                        result |= lc19_data(in);
                        continue;
                    }
                    if (up == 2 && down == 2) {
                        result |= 0xffffu;
                        continue;
                    }
                    if (!up && !down)
                        result |= old;
                    else {
                        if (up == 1 || down == 1)
                            result |= old; /* A possible, rather than definite, edge. */
                        for (unsigned v = 0; v < 16; v++)
                            if (old & (1u << v)) {
                                if (bcd && v > 9) {
                                    result |= 0xffffu;
                                    continue;
                                }
                                unsigned modulus = bcd ? 10 : 16;
                                if (up)
                                    result |= 1u << ((v + 1) % modulus);
                                if (down)
                                    result |= 1u << ((v + modulus - 1) % modulus);
                            }
                    }
                }
        }
    return result;
}
/* Evaluate an up/down 19x counter and its output timing. */
static bool le_counter19x(cd_circuit *c, unsigned n) {
    CdElectrical *e = c->electrical;
    CdUpDown *s = &e->updown[n];
    const cd_logic_model *m = &e->logic[n];
    double now = c->runtime.time;
    int hi = e->parent[le_pin(n, false, 8)], lo = e->parent[le_pin(n, false, 9)];
    double vh = e->voltage[hi], vl = e->voltage[lo], supply = vh - vl;
    bool connected = e->logic_ground[n] && !e->floating[hi] && !e->floating[lo] &&
                     !e->unknown[hi] && !e->unknown[lo];
    bool power = connected && !e->power_off && supply >= m->vmin && supply <= m->vmax;
    bool changed = fabs(e->logic_hi[n] - vh) > 1e-9 || fabs(e->logic_lo[n] - vl) > 1e-9;
    e->logic_hi[n] = vh;
    e->logic_lo[n] = vl;
    unsigned in[8];
    bool delta[8];
    for (unsigned p = 0; p < 8; p++) {
        int root = e->parent[le_pin(n, false, p)];
        double v = e->voltage[root] - vl, scale = m->thresholds_relative ? supply : 1;
        in[p] = e->floating[root] || e->unknown[root] ? CD_UNKNOWN
                : v <= m->vil * scale                 ? CD_LOW
                : v >= m->vih * scale                 ? CD_HIGH
                                                      : CD_UNKNOWN;
        delta[p] = in[p] != e->logic_input[n][p];
    }
    bool seen = s->seen != 0;
    unsigned cause = 0, old = s->possible, edge[2] = {0, 0};
    if (!power) {
        s->seen = 0;
        s->possible = 0xffffu;
        s->clock_valid[0] = s->clock_valid[1] = s->clear_valid = s->load_valid = 0;
    } else {
        if (!seen) {
            s->possible = 0xffffu;
            s->clear_release = s->load_release = -1e30;
            for (unsigned p = 0; p < 8; p++)
                s->change[p] = -1e30;
            s->clock_time[0] = s->clock_time[1] = -1e30;
        }
        for (unsigned p = 0; p < 8; p++)
            if (delta[p]) {
                if (seen && p >= 2 && p < 6 && in[7] != CD_HIGH && in[6] != CD_LOW &&
                    now - s->load_release < m->counter_hold_ns * 1e-9 - 1e-15)
                    return le_counter_fault(c, n, "data hold after /LOAD release");
                s->change[p] = seen ? now : -1e30;
            }
        if (seen && delta[7]) {
            if (in[7] == CD_HIGH) {
                s->clear_time = now;
                s->clear_valid = 1;
            }
            if (in[7] == CD_LOW) {
                if (s->clear_valid &&
                    now - s->clear_time < m->counter_clear_pulse_ns * 1e-9 - 1e-15)
                    return le_counter_fault(c, n, "minimum HIGH clear pulse");
                s->clear_valid = 0;
                s->clear_release = now;
            }
        }
        if (seen && delta[6]) {
            if (in[6] == CD_LOW) {
                s->load_time = now;
                s->load_valid = 1;
            }
            if (in[6] == CD_HIGH) {
                if (s->load_valid && now - s->load_time < m->counter_clear_pulse_ns * 1e-9 - 1e-15)
                    return le_counter_fault(c, n, "minimum LOW load pulse");
                if (in[7] != CD_HIGH)
                    for (unsigned p = 2; p < 6; p++)
                        if (now - s->change[p] < m->counter_setup_ns * 1e-9 - 1e-15)
                            return le_counter_fault(c, n, "data setup before /LOAD release");
                s->load_valid = 0;
                s->load_release = now;
            }
        }
        for (unsigned p = 0; p < 2; p++)
            if (seen && delta[p]) {
                if (s->clock[p] < CD_UNKNOWN && in[p] < CD_UNKNOWN) {
                    if (s->clock_valid[p] &&
                        now - s->clock_time[p] < m->counter_pulse_ns * 1e-9 - 1e-15)
                        return le_counter_fault(c, n, "minimum UP/DOWN clock pulse");
                    s->clock_valid[p] = 1;
                    s->clock_time[p] = now;
                } else
                    s->clock_valid[p] = 0;
                if (s->clock[p] == CD_LOW && in[p] == CD_HIGH)
                    edge[p] = 2;
                else if ((s->clock[p] == CD_LOW && in[p] >= CD_UNKNOWN) ||
                         (s->clock[p] >= CD_UNKNOWN && in[p] == CD_HIGH))
                    edge[p] = 1;
            }
        if (!(edge[0] == 2 && edge[1] == 2))
            for (unsigned p = 0; p < 2; p++)
                if (edge[p]) {
                    unsigned other = 1 - p;
                    if (in[other] == CD_LOW && !delta[other])
                        edge[p] = 0;
                    else if (in[other] != CD_HIGH || s->clock[other] != CD_HIGH || delta[other])
                        edge[p] = 1;
                }
        if ((edge[0] || edge[1]) && in[7] != CD_HIGH && in[6] != CD_LOW) {
            if (now - s->clear_release < m->counter_recovery_ns * 1e-9 - 1e-15)
                return le_counter_fault(c, n, "clear release before count edge");
            if (now - s->load_release < m->counter_load_recovery_ns * 1e-9 - 1e-15)
                return le_counter_fault(c, n, "load release before count edge");
        }
        s->possible = lc19_next(s->possible, in, edge[0], edge[1], m->counter_bcd);
        cause = in[7] != CD_LOW ? 7 : in[6] != CD_HIGH ? 6 : edge[1] ? 1 : 0;
        s->seen = 1;
    }
    for (unsigned p = 0; p < 2; p++)
        s->clock[p] = in[p];
    for (unsigned p = 0; p < 8; p++)
        e->logic_input[n][p] = (unsigned char)in[p];
    unsigned high = 0, low = 0;
    for (unsigned v = 0; v < 16; v++)
        if (s->possible & (1u << v)) {
            high |= v;
            low |= (~v) & 15u;
            for (unsigned p = 0; p < 2; p++) {
                unsigned bit = 1u << (4 + p);
                bool terminal = p ? v == 0 : v == (m->counter_bcd ? 9u : 15u);
                for (unsigned clock = 0; clock < 2; clock++)
                    if (lc16_allows(in[p], clock)) {
                        if (m->counter_bcd && v > 9) {
                            high |= bit;
                            low |= bit;
                        } else if (terminal && !clock)
                            low |= bit;
                        else
                            high |= bit;
                    }
            }
        }
    unsigned mask = 0;
    for (unsigned p = 0; p < 6; p++) {
        unsigned desired = !power ? (e->power_off || !connected ? CD_UNDRIVEN : CD_UNKNOWN)
                           : (high & low) & (1u << p) ? CD_UNKNOWN
                           : high & (1u << p)         ? CD_HIGH
                                                      : CD_LOW;
        unsigned previous = e->logic_state[n][p];
        if (desired >= CD_UNKNOWN || desired == previous) {
            e->logic_state[n][p] = (unsigned char)desired;
            e->logic_pending[n][p] = 0;
        } else {
            if (!e->logic_pending[n][p] || e->logic_target[n][p] != desired) {
                bool rising = desired == CD_HIGH;
                double delay = rising ? m->tplh_ns[cause] : m->tphl_ns[cause];
                if (p >= 4) {
                    double d = p == 4 ? m->counter_rco_ns[rising ? 0 : 1]
                                      : m->counter_borrow_ns[rising ? 0 : 1];
                    if (d >= 0)
                        delay = (cause >= 6 && old != s->possible) ? fmax(delay, d) : d;
                    else if (cause < 6)
                        delay = rising ? m->tplh_ns[p - 4] : m->tphl_ns[p - 4];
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
        changed |= previous != e->logic_state[n][p];
        if (e->logic_state[n][p] == CD_HIGH)
            mask |= 1u << p;
    }
    c->runtime.output[n] = (uint16_t)mask;
    return changed;
}
