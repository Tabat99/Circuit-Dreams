/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Pin-compatible 160A..163A counter family. State is a set of possible nibbles. */
static bool le_counter_fault(cd_circuit *c, unsigned n, const char *rule) {
    char text[160];
    snprintf(text, sizeof text, "Counter timing violation at node %u: %s", n, rule);
    c->electrical->fault_node = (int)n;
    le_error(c, text);
    return false;
}
/* Check whether a known or unknown input permits a candidate bit. */
static bool lc16_allows(unsigned state, unsigned value) {
    return state >= CD_UNKNOWN || state == value;
}
/* Calculate the possible states after a synchronous counter update. */
static unsigned lc16_next(unsigned old, const unsigned *in, bool bcd) {
    unsigned result = 0;
    for (unsigned v = 0; v < 16; v++)
        if (old & (1u << v))
            for (unsigned clear = 0; clear < 2; clear++)
                if (lc16_allows(in[8], clear)) {
                    if (!clear) {
                        result |= 1;
                        continue;
                    }
                    for (unsigned load = 0; load < 2; load++)
                        if (lc16_allows(in[5], load)) {
                            if (!load) {
                                for (unsigned d = 0; d < 16; d++) {
                                    bool allowed = true;
                                    for (unsigned p = 0; p < 4; p++)
                                        allowed &= lc16_allows(in[1 + p], (d >> p) & 1);
                                    if (allowed)
                                        result |= 1u << d;
                                }
                            } else
                                for (unsigned enp = 0; enp < 2; enp++)
                                    if (lc16_allows(in[6], enp))
                                        for (unsigned ent = 0; ent < 2; ent++)
                                            if (lc16_allows(in[7], ent)) {
                                                if (!enp || !ent)
                                                    result |= 1u << v;
                                                else if (bcd && v > 9)
                                                    result |= 0xffffu; /* Uncharacterized non-BCD
                                                                          counting. */
                                                else
                                                    result |=
                                                        1u << (bcd ? (v + 1) % 10 : (v + 1) % 16);
                                            }
                        }
                }
    return result;
}
/* Evaluate a synchronous 16x counter and its output timing. */
static bool le_counter16x(cd_circuit *c, unsigned n) {
    CdElectrical *e = c->electrical;
    CdCounter *s = &e->counter[n];
    const cd_logic_model *m = &e->logic[n];
    double now = c->runtime.time;
    int hi = e->parent[le_pin(n, false, 9)], lo = e->parent[le_pin(n, false, 10)];
    double vh = e->voltage[hi], vl = e->voltage[lo], supply = vh - vl;
    bool connected = e->logic_ground[n] && !e->floating[hi] && !e->floating[lo] &&
                     !e->unknown[hi] && !e->unknown[lo];
    bool power = connected && !e->power_off && supply >= m->vmin && supply <= m->vmax;
    bool changed = fabs(e->logic_hi[n] - vh) > 1e-9 || fabs(e->logic_lo[n] - vl) > 1e-9;
    e->logic_hi[n] = vh;
    e->logic_lo[n] = vl;
    unsigned in[9];
    bool delta[9];
    for (unsigned p = 0; p < 9; p++) {
        int root = e->parent[le_pin(n, false, p)];
        double v = e->voltage[root] - vl;
        double scale = m->thresholds_relative ? supply : 1;
        in[p] = e->floating[root] || e->unknown[root] ? CD_UNKNOWN
                : v <= m->vil * scale                 ? CD_LOW
                : v >= m->vih * scale                 ? CD_HIGH
                                                      : CD_UNKNOWN;
        delta[p] = in[p] != e->logic_input[n][p];
    }
    bool seen = s->seen != 0, edge = seen && s->clock == CD_LOW && in[0] == CD_HIGH;
    bool maybe = seen && ((s->clock == CD_UNKNOWN && in[0] == CD_HIGH) ||
                          (s->clock == CD_LOW && in[0] == CD_UNKNOWN));
    unsigned old = s->possible, cause = 0;
    if (!power) {
        s->seen = 0;
        s->possible = 0xffffu;
        s->clock_valid = 0;
        s->clear_valid = 0;
    } else {
        if (!seen) {
            s->possible = 0xffffu;
            s->edge = s->clear_release = -1e30;
            s->clock_time = -1e30;
            s->sample_mask = 0;
            for (unsigned p = 0; p < 9; p++)
                s->change[p] = -1e30;
            old = s->possible;
        }
        for (unsigned p = 1; p < 9; p++)
            if (delta[p]) {
                if (seen && (s->sample_mask & (1u << p)) &&
                    !(in[8] == CD_LOW && !m->counter_sync_clear) &&
                    now - s->edge < m->counter_hold_ns * 1e-9 - 1e-15)
                    return le_counter_fault(c, n, "input hold after rising clock");
                s->change[p] = seen ? now : -1e30;
            }
        if (seen && delta[8]) {
            if (in[8] == CD_LOW) {
                s->clear_time = now;
                s->clear_valid = 1;
            }
            if (in[8] == CD_HIGH) {
                if (s->clear_valid &&
                    now - s->clear_time < m->counter_clear_pulse_ns * 1e-9 - 1e-15)
                    return le_counter_fault(c, n, "minimum clear pulse");
                s->clear_release = now;
                s->clear_valid = 0;
            }
        }
        if (seen && delta[0]) {
            if (s->clock < CD_UNKNOWN && in[0] < CD_UNKNOWN) {
                if (s->clock_valid && now - s->clock_time < m->counter_pulse_ns * 1e-9 - 1e-15)
                    return le_counter_fault(c, n, "minimum clock pulse");
                s->clock_time = now;
                s->clock_valid = 1;
            } else
                s->clock_valid = 0;
        }
        if (!m->counter_sync_clear && in[8] == CD_LOW) {
            s->possible = 1;
            cause = 8;
            s->sample_mask = 0;
        } else if (edge || maybe) {
            unsigned sample = m->counter_sync_clear ? 1u << 8 : 0;
            if (in[8] != CD_LOW) {
                sample |= 1u << 5;
                if (in[5] != CD_HIGH)
                    sample |= 30u;
                if (in[5] != CD_LOW)
                    sample |= (1u << 6) | (1u << 7);
            }
            if (edge) {
                for (unsigned p = 1; p < 9; p++)
                    if ((sample & (1u << p)) &&
                        now - s->change[p] < m->counter_setup_ns * 1e-9 - 1e-15)
                        return le_counter_fault(c, n, "input setup before rising clock");
                if (in[8] != CD_LOW &&
                    now - s->clear_release < m->counter_recovery_ns * 1e-9 - 1e-15)
                    return le_counter_fault(c, n, "clear release before rising clock");
                s->edge = now;
                s->sample_mask = sample;
            }
            unsigned next = lc16_next(s->possible, in, m->counter_bcd);
            s->possible = maybe ? s->possible | next : next;
            cause = in[8] == CD_LOW ? 8 : 0;
        } else if (!m->counter_sync_clear && in[8] >= CD_UNKNOWN)
            s->possible |= 1;
        s->seen = 1;
    }
    s->clock = in[0];
    for (unsigned p = 0; p < 9; p++)
        e->logic_input[n][p] = (unsigned char)in[p];
    unsigned high = 0, low = 0;
    for (unsigned v = 0; v < 16; v++)
        if (s->possible & (1u << v)) {
            high |= v;
            low |= (~v) & 15u;
            bool terminal = m->counter_bcd ? (v & 9) == 9 : v == 15;
            for (unsigned ent = 0; ent < 2; ent++)
                if (lc16_allows(in[7], ent)) {
                    if (m->counter_bcd && v > 9 && ent) {
                        high |= 16;
                        low |= 16;
                    } else if (terminal && ent)
                        high |= 16;
                    else
                        low |= 16;
                }
        }
    unsigned mask = 0;
    for (unsigned p = 0; p < 5; p++) {
        unsigned desired = !power ? (e->power_off || !connected ? CD_UNDRIVEN : CD_UNKNOWN)
                           : (high & low) & (1u << p) ? CD_UNKNOWN
                           : (high & (1u << p))       ? CD_HIGH
                                                      : CD_LOW;
        unsigned previous = e->logic_state[n][p];
        if (desired >= CD_UNKNOWN || desired == previous) {
            e->logic_state[n][p] = (unsigned char)desired;
            e->logic_pending[n][p] = 0;
        } else {
            if (!e->logic_pending[n][p] || e->logic_target[n][p] != desired) {
                bool rising = desired == CD_HIGH;
                double delay = rising ? m->tplh_ns[cause] : m->tphl_ns[cause];
                if (p == 4) {
                    if (old != s->possible) {
                        double d = rising ? m->counter_rco_ns[0] : m->counter_rco_ns[1];
                        if (d >= 0 && cause == 0)
                            delay = d;
                    } else
                        delay = rising ? m->tplh_ns[7] : m->tphl_ns[7];
                    if (delta[7])
                        delay = fmax(delay, rising ? m->tplh_ns[7] : m->tphl_ns[7]);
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
