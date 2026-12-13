/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Batch observation before output updates prevents shift-register race-through. */
static bool le_ff_fault(cd_circuit *c, unsigned n, const char *rule) {
    char message[160];
    snprintf(message, sizeof message, "Flip-flop timing violation at node %u: %s", n, rule);
    c->electrical->fault_node = (int)n;
    return le_error(c, message);
}
/* Update flip-flop outputs and check setup and hold timing. */
static bool le_flipflops(cd_circuit *c, bool *changed) {
    CdElectrical *e = c->electrical;
    GrCircuit *g = &c->circuit;
    GrCircuitRuntime *r = &c->runtime;
    if (e->dt != 0)
        return true;
    double now = r->time;
    for (unsigned n = 0; n < g->nodes; n++) {
        int t = g->node[n].type;
        if (!cd_is_flipflop((cd_type)t))
            continue;
        if (e->power_off || (e->rail_managed[n] && !e->rail_ready[n])) {
            *changed |= r->output[n] != 0;
            r->q[n] = r->output[n] = 0;
            e->ff_seen[n] = e->ff_pending[n] = e->ff_latch[n] = 0;
            continue;
        }
        const cd_flipflop_model *m = &e->ff[n];
        /* Named parts use TTL thresholds relative to their selected ground. */
        if (*m->part) {
            double ground = 0;
            if (e->rail_managed[n]) {
                int gn = lr_find(c, e->ground_id[n]);
                if (gn >= 0)
                    ground = e->voltage[e->parent[le_pin((unsigned)gn, true, 0)]];
            }
            for (unsigned p = 0; p < g->node[n].inputs; p++) {
                int root = e->parent[le_pin(n, false, p)];
                double v = e->voltage[root] - ground;
                if (e->floating[root] || e->unknown[root] || (v > m->vil && v < m->vih))
                    return le_ff_fault(c, n, "undriven or undefined input voltage");
                r->level[n][p] = v >= m->vih;
            }
        }
        bool clk = r->level[n][0] != 0;
        unsigned count = (t == GC_JK || t == GC_JKA) ? 2 : 1;
        unsigned data = (r->level[n][1] ? 1u : 0u) | (count == 2 && r->level[n][2] ? 2u : 0u);
        if (count == 2 && m->k_inverted)
            data ^= 2;
        unsigned ap = t == GC_DFFA ? 2 : 3;
        unsigned async = (t == GC_DFFA || t == GC_JKA)
                             ? (r->level[n][ap] ? 1u : 0u) | (r->level[n][ap + 1] ? 2u : 0u)
                             : 0;
        if ((t == GC_DFFA || t == GC_JKA) && m->async_active_low)
            async ^= 3;
        if (async == 3 && m->reject_both_async)
            return le_ff_fault(c, n, "preset and clear asserted together (invalid state)");
        bool first = !e->ff_seen[n];
        if (first) {
            e->ff_seen[n] = 1;
            e->ff_latch[n] = r->q[n] != 0;
            e->ff_hold_edge[n] = -INFINITY;
            e->ff_clock_change[n] = -INFINITY;
            e->ff_async_change[n][0] = e->ff_async_change[n][1] = -INFINITY;
            e->ff_clock[n] = clk;
            e->ff_data[n] = (unsigned char)data;
            e->ff_async[n] = 0;
            e->ff_edge[n] = e->ff_release[n] = -INFINITY;
            e->ff_change[n][0] = e->ff_change[n][1] = -INFINITY;
        }
        if (clk != (e->ff_clock[n] != 0)) {
            if (m->clock_pulse_ns > 0 && now - e->ff_clock_change[n] < m->clock_pulse_ns * 1e-9)
                return le_ff_fault(c, n, "minimum clock pulse width");
            e->ff_clock_change[n] = now;
        }
        for (unsigned p = 0; p < 2; p++) {
            unsigned bit = 1u << p;
            if ((async ^ e->ff_async[n]) & bit) {
                if (!(async & bit) && m->async_pulse_ns > 0 &&
                    now - e->ff_async_change[n][p] < m->async_pulse_ns * 1e-9)
                    return le_ff_fault(c, n, "minimum preset/clear pulse width");
                e->ff_async_change[n][p] = now;
            }
        }
        unsigned difference = data ^ e->ff_data[n];
        for (unsigned p = 0; p < count; p++)
            if (difference & (1u << p)) {
                if (!async && m->hold_ns > 0 && now - e->ff_hold_edge[n] < m->hold_ns * 1e-9)
                    return le_ff_fault(c, n, "hold time");
                e->ff_change[n][p] = now;
            }
        if (e->ff_async[n] && !async) {
            if (m->removal_ns > 0 && now - e->ff_edge[n] < m->removal_ns * 1e-9)
                return le_ff_fault(c, n, "async removal time");
            e->ff_release[n] = now;
        }
        bool rise = clk && !e->ff_clock[n];
        bool request = false, target = e->ff_latch[n] != 0;
        double delay = m->clock_q_ns;
        if (async) {
            e->ff_hold_edge[n] = -INFINITY;
            /* Generic advanced flip-flops retain their documented CLEAR priority. */
            target = (async & 2) ? false : true;
            delay = m->async_ns;
            request =
                first || async != e->ff_async[n] || (!e->ff_pending[n] && target != (r->q[n] != 0));
        } else if (rise) {
            if (m->recovery_ns > 0 && now - e->ff_release[n] < m->recovery_ns * 1e-9)
                return le_ff_fault(c, n, "async recovery time");
            for (unsigned p = 0; p < count; p++)
                if (m->setup_ns > 0 && now - e->ff_change[n][p] < m->setup_ns * 1e-9)
                    return le_ff_fault(c, n, "setup time");
            if (t == GC_DFF || t == GC_DFFA)
                target = (data & 1) != 0;
            else if (t == GC_TFF) {
                if (data & 1)
                    target = !target;
            } else {
                bool j = data & 1, k = data & 2;
                target = j && k ? !target : j ? true : k ? false : target;
            }
            request = true;
            e->ff_hold_edge[n] = now;
        }
        if (request) {
            e->ff_latch[n] = target;
            if (target == (r->q[n] != 0))
                e->ff_pending[n] = 0;
            else if (!e->ff_pending[n] || e->ff_target[n] != target || async) {
                e->ff_pending[n] = 1;
                e->ff_target[n] = target;
                e->ff_due[n] = now + delay * 1e-9;
            }
        }
        if (rise)
            e->ff_edge[n] = now;
        e->ff_clock[n] = clk;
        e->ff_data[n] = (unsigned char)data;
        e->ff_async[n] = (unsigned char)async;
    }
    for (unsigned n = 0; n < g->nodes; n++)
        if (cd_is_flipflop((cd_type)g->node[n].type) && e->ff_seen[n]) {
            if (e->ff_pending[n] && e->ff_due[n] <= now) {
                r->q[n] = e->ff_target[n];
                e->ff_pending[n] = 0;
            }
            unsigned char out = gr_circuit_q(r->q[n] != 0);
            *changed |= r->output[n] != out;
            r->output[n] = out;
        }
    return true;
}
