/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Timing path discovery and propagation-delay estimates. */
#ifndef ED_TIMING_H
#define ED_TIMING_H
#include "document.h"
#include "../src/comparator85.h"
#include "../src/comparator68x.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#define ED_TIMING_NETS (CD_MAX_NODES * CD_PIN_STRIDE)
typedef struct {
    unsigned node, pin;
    bool out, valid;
} EdTimingPoint;
typedef struct {
    unsigned paths[2], visits;
    double earliest[2], latest[2], max_delay[2], supply_min, supply_max;
    bool net[ED_TIMING_NETS], gate[CD_MAX_NODES];
    bool cycle, limited, blocked, generic, conditional, voltage_unknown, voltage_mismatch;
    bool maxima_missing[2];
    double gate_earliest[2], gate_latest[2], rc_earliest[2], rc_latest[2];
    bool resistive, rc_present, rc_unsupported, diode_path, diode_cj_reference;
    int blocked_node;
} EdTimingResult;
typedef struct {
    const EdDocument *doc;
    const cd_circuit *runtime;
    EdTimingResult *result;
    unsigned parent[ED_TIMING_NETS], target, start_edge;
    bool active[ED_TIMING_NETS], path_gate[CD_MAX_NODES];
    double override_voltage, path_tau;
    bool ground[ED_TIMING_NETS], path_resistive, path_rc_unsupported, path_diode;
} EdTimingWork;
/* Handle a key press in the timing. */
static inline unsigned ed_timing_key(unsigned n, bool out, unsigned p) {
    return n * CD_PIN_STRIDE + (out ? CD_PIN_OUTPUT : 0) + p;
}
/* Find the representative of a timing-analysis connectivity set. */
static inline unsigned ed_timing_root(EdTimingWork *w, unsigned n) {
    while (w->parent[n] != n) {
        w->parent[n] = w->parent[w->parent[n]];
        n = w->parent[n];
    }
    return n;
}
/* Merge two connected terminal sets for timing analysis. */
static inline void ed_timing_union(EdTimingWork *w, unsigned a, unsigned b) {
    w->parent[ed_timing_root(w, a)] = ed_timing_root(w, b);
}
/* RC-tree first moment: each path resistor sees all downstream shunt C.
   ln(2)*tau is exact for one pole, approximate for distributed RC trees. */
static inline double ed_timing_downstream_c(EdTimingWork *w, unsigned resistor, unsigned upstream,
                                            unsigned downstream, bool *unsupported) {
    bool seen[ED_TIMING_NETS] = {false};
    seen[downstream] = true;
    bool changed = true, loaded = false;
    while (changed) {
        changed = false;
        for (unsigned n = 0; n < w->doc->nodes; n++) {
            const EdNode *g = &w->doc->node[n];
            if (n == resistor || g->type != CD_RESISTOR)
                continue;
            unsigned a = ed_timing_root(w, n * CD_PIN_STRIDE),
                     b = ed_timing_root(w, n * CD_PIN_STRIDE + CD_PIN_OUTPUT);
            if (a == b)
                continue;
            if (seen[a] && w->ground[b]) {
                loaded = true;
                continue;
            }
            if (seen[b] && w->ground[a]) {
                loaded = true;
                continue;
            }
            if (seen[a] != seen[b]) {
                seen[a] = seen[b] = true;
                changed = true;
            }
        }
    }
    unsigned nets = 0, edges = 0;
    for (unsigned i = 0; i < ED_TIMING_NETS; i++)
        nets += seen[i];
    double capacitance = 0;
    bool complex = seen[upstream];
    for (unsigned n = 0; n < w->doc->nodes; n++) {
        const EdNode *g = &w->doc->node[n];
        unsigned a = ed_timing_root(w, n * CD_PIN_STRIDE),
                 b = ed_timing_root(w, n * CD_PIN_STRIDE + CD_PIN_OUTPUT);
        if (g->type == CD_RESISTOR && n != resistor && a != b && seen[a] && seen[b])
            edges++;
        if (g->type == CD_CAPACITOR || g->type == CD_CAPACITOR_POL) {
            if (a == b)
                continue;
            if ((seen[a] && w->ground[b]) || (seen[b] && w->ground[a]))
                capacitance += g->rate;
            else if (seen[a] || seen[b])
                complex = true; /* series/coupling capacitor */
        }
        if (cd_is_diode(g->type) && (seen[a] || seen[b])) {
            const cd_diode_model *m = &g->diode;
            if (m->cj < 0)
                complex = true;
            else if ((seen[a] && w->ground[b]) || (seen[b] && w->ground[a])) {
                capacitance += m->cj;
                w->result->diode_cj_reference = true;
                /* Bias-dependent C is a reference-point approximation. Forward or
                   Zener conduction invalidates the unloaded RC-tree equation. */
                if (seen[a] || m->vz > 0)
                    loaded = true;
            } else
                complex = true;
        }
        if ((g->type == CD_LED2 || g->type == CD_PWR || (cd_is_logic(g->type) && seen[b])) &&
            (seen[a] || seen[b]))
            loaded = true;
    }
    if (edges >= nets && nets)
        complex = true;
    /* A resistive/nonlinear DC load changes the simple charging endpoint. */
    *unsupported = complex || (capacitance > 0 && loaded);
    return capacitance;
}
/* Commit the timing after validation. */
static inline void ed_timing_accept(EdTimingWork *w, double delay, double maximum, bool missing) {
    EdTimingResult *r = w->result;
    unsigned e = w->start_edge;
    r->paths[e]++;
    double rc = .6931471805599453 * w->path_tau * 1e9;
    r->earliest[e] = fmin(r->earliest[e], delay + rc);
    r->latest[e] = fmax(r->latest[e], delay + rc);
    r->gate_earliest[e] = fmin(r->gate_earliest[e], delay);
    r->gate_latest[e] = fmax(r->gate_latest[e], delay);
    r->rc_earliest[e] = fmin(r->rc_earliest[e], rc);
    r->rc_latest[e] = fmax(r->rc_latest[e], rc);
    r->resistive |= w->path_resistive;
    r->rc_present |= w->path_tau > 0;
    r->rc_unsupported |= w->path_rc_unsupported;
    r->diode_path |= w->path_diode;
    r->max_delay[e] = fmax(r->max_delay[e], maximum);
    r->maxima_missing[e] |= missing;
    for (unsigned k = 0; k < ED_TIMING_NETS; k++)
        r->net[k] |= w->active[k];
    for (unsigned n = 0; n < w->doc->nodes; n++)
        if (w->path_gate[n]) {
            const EdNode *g = &w->doc->node[n];
            r->gate[n] = true;
            if (g->type == CD_NE555) {
                r->generic |= !strcmp(g->model, "generic");
                double hi, lo;
                if (w->runtime && cd_get_voltage(w->runtime, n, false, 4, &hi) &&
                    cd_get_voltage(w->runtime, n, false, 5, &lo)) {
                    double v = hi - lo;
                    r->supply_min = fmin(r->supply_min, v);
                    r->supply_max = fmax(r->supply_max, v);
                    if (isfinite(w->override_voltage) && fabs(w->override_voltage - v) > 1e-6)
                        r->voltage_mismatch = true;
                } else
                    r->voltage_unknown = true;
                continue;
            }
            if (!cd_is_logic(g->type))
                continue;
            r->generic |= !strcmp(g->logic.id, "generic");
            double v = NAN, hi, lo;
            if (w->runtime && cd_get_voltage(w->runtime, n, false, g->inputs - 2, &hi) &&
                cd_get_voltage(w->runtime, n, false, g->inputs - 1, &lo))
                v = hi - lo;
            if (isfinite(v)) {
                r->supply_min = fmin(r->supply_min, v);
                r->supply_max = fmax(r->supply_max, v);
            } else
                r->voltage_unknown = true;
            double requested = isfinite(w->override_voltage) ? w->override_voltage : v;
            if (!isfinite(requested))
                r->voltage_unknown = true;
            else if (fabs(requested - g->logic.vnom) > 1e-6)
                r->voltage_mismatch = true;
        }
}
/* Traverse downstream logic and accumulate propagation bounds. */
static inline void ed_timing_walk(EdTimingWork *w, unsigned net, unsigned edge, double delay,
                                  double maximum, bool missing, unsigned depth) {
    EdTimingResult *r = w->result;
    if (++r->visits > 50000 || r->paths[0] + r->paths[1] >= 2048 || depth > 64) {
        r->limited = true;
        return;
    }
    if (w->active[net]) {
        r->cycle = true;
        return;
    }
    w->active[net] = true;
    if (net == w->target)
        ed_timing_accept(w, delay, maximum, missing);
    else {
        for (unsigned n = 0; n < w->doc->nodes; n++) {
            const EdNode *g = &w->doc->node[n];
            if (g->type == CD_CAPACITOR || g->type == CD_CAPACITOR_POL) {
                unsigned a = ed_timing_root(w, n * CD_PIN_STRIDE),
                         b = ed_timing_root(w, n * CD_PIN_STRIDE + CD_PIN_OUTPUT);
                if (a != b && ((a == net && !w->ground[b]) || (b == net && !w->ground[a]))) {
                    r->blocked = true;
                    if (r->blocked_node < 0)
                        r->blocked_node = (int)n;
                }
            }
            if (cd_is_diode(g->type)) {
                unsigned a = ed_timing_root(w, n * CD_PIN_STRIDE),
                         b = ed_timing_root(w, n * CD_PIN_STRIDE + CD_PIN_OUTPUT);
                if (a != b && (net == a || (net == b && g->type == CD_ZENER))) {
                    unsigned next = net == a ? b : a;
                    if (!w->active[next] && !w->ground[next]) {
                        bool old = w->path_diode, unknown = w->path_rc_unsupported;
                        w->path_diode = true;
                        w->path_rc_unsupported = true;
                        w->path_gate[n] = true;
                        ed_timing_walk(w, next, edge, delay, maximum, true, depth + 1);
                        w->path_gate[n] = false;
                        w->path_diode = old;
                        w->path_rc_unsupported = unknown;
                    }
                }
            }
            if (g->type != CD_RESISTOR)
                continue;
            unsigned a = ed_timing_root(w, n * CD_PIN_STRIDE),
                     b = ed_timing_root(w, n * CD_PIN_STRIDE + CD_PIN_OUTPUT);
            if (a == b || (a != net && b != net))
                continue;
            unsigned next = a == net ? b : a;
            if (w->active[next] || w->ground[next])
                continue;
            bool unsupported = false;
            double cap = ed_timing_downstream_c(w, n, net, next, &unsupported);
            double old_tau = w->path_tau;
            bool old_res = w->path_resistive, old_unknown = w->path_rc_unsupported;
            w->path_resistive = true;
            w->path_rc_unsupported |= unsupported;
            if (!unsupported)
                w->path_tau += g->rate * cap;
            w->path_gate[n] = true;
            ed_timing_walk(w, next, edge, delay, maximum, missing, depth + 1);
            w->path_gate[n] = false;
            w->path_tau = old_tau;
            w->path_resistive = old_res;
            w->path_rc_unsupported = old_unknown;
        }
        for (unsigned n = 0; n < w->doc->nodes; n++) {
            const EdNode *g = &w->doc->node[n];
            unsigned signals = cd_is_logic(g->type) ? g->inputs - 2 : g->inputs;
            for (unsigned p = 0; p < signals; p++) {
                if (ed_timing_root(w, ed_timing_key(n, false, p)) != net)
                    continue;
                if (g->type == CD_NE555 && p < 3) {
                    /* Only active comparator/reset edges have a defined arc.
                       Latch state, priorities, thresholds and DISCH loading make
                       these conditional nominal paths, never guaranteed maxima. */
                    unsigned required = p == 2 ? 0 : 1;
                    if (edge == required) {
                        unsigned out_edge = p == 0 ? 0 : 1;
                        r->conditional = true;
                        w->path_gate[n] = true;
                        for (unsigned output = 0; output < 2; output++) {
                            double d = output   ? (p == 0 ? g->timer.discharge_off_ns
                                                          : g->timer.discharge_on_ns)
                                       : p == 0 ? g->timer.trigger_ns
                                       : p == 1 ? g->timer.reset_ns
                                                : g->timer.threshold_ns;
                            ed_timing_walk(w, ed_timing_root(w, ed_timing_key(n, true, output)),
                                           out_edge, delay + d, maximum + d, true, depth + 1);
                        }
                        w->path_gate[n] = false;
                    }
                    continue;
                }
                if (!cd_is_logic(g->type)) {
                    if (g->type != CD_JUNCTION && g->type != CD_SCOPE && g->type != CD_VOLTMETER &&
                        g->type != CD_RESISTOR && g->type != CD_AMMETER &&
                        g->type != CD_CAPACITOR && g->type != CD_CAPACITOR_POL) {
                        r->blocked = true;
                        if (r->blocked_node < 0)
                            r->blocked_node = (int)n;
                    }
                    if (g->type == CD_CAPACITOR || g->type == CD_CAPACITOR_POL) {
                        unsigned other = ed_timing_root(w, n * CD_PIN_STRIDE + CD_PIN_OUTPUT);
                        if (!w->ground[other] && other != net) {
                            r->blocked = true;
                            if (r->blocked_node < 0)
                                r->blocked_node = (int)n;
                        }
                    }
                    continue;
                }
                if (g->type == CD_SHIFT595 || g->type == CD_SHIFT165 || g->type == CD_DRIVER4511 || g->type == CD_TRANSCEIVER245 || g->type == CD_HCT573 || g->type == CD_COUNTER16X || g->type == CD_COUNTER19X) {
                    r->blocked = true;
                    if (r->blocked_node < 0)
                        r->blocked_node = (int)n;
                    continue; /* Stateful latch is not a combinational arc. */
                }
                bool invert = g->type == CD_SCHMITT14 || g->type == CD_NOT || g->type == CD_NAND || g->type == CD_NOR ||
                              g->type == CD_XNOR;
                bool conditional = g->type == CD_XOR || g->type == CD_XNOR || g->type == CD_MUX2 || g->type == CD_DECODER138 || g->type == CD_DECODER42 || g->type == CD_COMPARATOR85 || g->type == CD_COMPARATOR684 || g->type == CD_COMPARATOR688 || g->type == CD_COMPARATOR686 || g->type==CD_DECODER139 || g->type==CD_ENCODER148;
                r->conditional |= conditional;
                for (unsigned choice = 0; choice < (conditional ? 2u : 1u); choice++) {
                    unsigned out_edge = edge ^ invert ^ choice;
                    double d = out_edge == 0 ? g->logic.tplh_ns[p] : g->logic.tphl_ns[p];
                    double m = out_edge == 0 ? g->logic.tplh_max_ns[p] : g->logic.tphl_max_ns[p];
                    w->path_gate[n] = true;
                    unsigned first = g->type==CD_SCHMITT14 ? p : g->type==CD_DECODER139 ? (p/3)*4 : g->type == CD_MUX2 && p < 8 ? p / 2 : 0;
                    unsigned last = g->type==CD_SCHMITT14?first+1:g->type==CD_DECODER139?first+4:g->type==CD_ENCODER148?5:(g->type == CD_COMPARATOR684 || g->type == CD_COMPARATOR686) ? 2 : g->type == CD_COMPARATOR85 ? 3 : g->type == CD_DECODER42 ? 10 : g->type == CD_DECODER138 ? 8 : g->type == CD_MUX2 ? (p < 8 ? first + 1 : 4) : 1;
                    for (unsigned output = first; output < last; output++) {
                        if(g->type==CD_ENCODER148 && p==0 && output<3)continue;
                        if(g->type==CD_COMPARATOR686 && !lc686_path(p,output))continue;
                        double path_d = g->type == CD_COMPARATOR85 ? lc85_delay(&g->logic,p,output,out_edge==0,false) : (g->type == CD_COMPARATOR684 || g->type == CD_COMPARATOR686) ? lc684_delay(&g->logic,p,output,out_edge==0,false) : d;
                        double path_m = g->type == CD_COMPARATOR85 ? lc85_delay(&g->logic,p,output,out_edge==0,true) : (g->type == CD_COMPARATOR684 || g->type == CD_COMPARATOR686) ? lc684_delay(&g->logic,p,output,out_edge==0,true) : m;
                        if(g->type==CD_ENCODER148) {
                            unsigned group=output<3?0:output-2;
                            if(g->logic.encoder_ns[p==8][group]>=0)path_d=g->logic.encoder_ns[p==8][group];
                            if(g->logic.encoder_max_ns[p==8][group]>=0)path_m=g->logic.encoder_max_ns[p==8][group];
                        }
                        ed_timing_walk(w, ed_timing_root(w, ed_timing_key(n, true, output)),
                                       out_edge, delay + path_d, maximum + (path_m >= 0 ? path_m : path_d),
                                       missing || path_m < 0, depth + 1);
                    }
                    w->path_gate[n] = false;
                }
            }
        }
    }
    w->active[net] = false;
}
/* Estimate the propagation interval between the selected terminals. */
static inline bool ed_timing_analyse(const EdDocument *d, const cd_circuit *runtime,
                                     EdTimingPoint from, EdTimingPoint to, double voltage,
                                     EdTimingResult *r) {
    memset(r, 0, sizeof *r);
    r->supply_min = INFINITY;
    r->supply_max = -INFINITY;
    r->earliest[0] = r->earliest[1] = INFINITY;
    r->gate_earliest[0] = r->gate_earliest[1] = INFINITY;
    r->rc_earliest[0] = r->rc_earliest[1] = INFINITY;
    r->blocked_node = -1;
    if (!from.valid || !to.valid || from.node >= d->nodes || to.node >= d->nodes ||
        from.pin >= (from.out ? ed_outputs(d->node[from.node].type) : d->node[from.node].inputs) ||
        to.pin >= (to.out ? ed_outputs(d->node[to.node].type) : d->node[to.node].inputs))
        return false;
    EdTimingWork *w = calloc(1, sizeof *w);
    if (!w)
        return false;
    w->doc = d;
    w->runtime = runtime;
    w->result = r;
    w->override_voltage = voltage;
    for (unsigned i = 0; i < ED_TIMING_NETS; i++)
        w->parent[i] = i;
    for (unsigned i = 0; i < d->wires; i++) {
        const EdWire *v = &d->wire[i];
        ed_timing_union(w, ed_timing_key(v->source, !(v->flags & 1), v->output),
                        ed_timing_key(v->target, (v->flags & 2) != 0, v->input));
    }
    for (unsigned n = 0; n < d->nodes; n++) {
        const EdNode *g = &d->node[n];
        if (g->type == CD_NET_LABEL)
            for (unsigned k = 0; k < n; k++)
                if (d->node[k].type == CD_NET_LABEL && !strcmp(d->node[k].net_label, g->net_label))
                    ed_timing_union(w, n * CD_PIN_STRIDE, k * CD_PIN_STRIDE);
        if (g->type == CD_JUNCTION || g->type == CD_AMMETER ||
            (g->type == CD_RESISTOR && g->rate == 0))
            ed_timing_union(w, n * CD_PIN_STRIDE, n * CD_PIN_STRIDE + CD_PIN_OUTPUT);
        if (g->type == CD_SUPPLY_TAP || g->type == CD_GROUND_TAP) {
            const EdNode *provider =
                ed_rail_find(d, g->type == CD_SUPPLY_TAP ? g->power_id : g->ground_id);
            if (provider)
                ed_timing_union(w, n * CD_PIN_STRIDE + CD_PIN_OUTPUT,
                                (unsigned)(provider - d->node) * CD_PIN_STRIDE + CD_PIN_OUTPUT);
        }
        if ((g->type == CD_SWITCH || g->type == CD_SWITCH2 || g->type == CD_SWITCH3) && g->initial)
            for (unsigned p = 0; p < g->inputs; p++)
                ed_timing_union(w, n * CD_PIN_STRIDE + p, n * CD_PIN_STRIDE + CD_PIN_OUTPUT + p);
    }
    for (unsigned n = 0; n < d->nodes; n++)
        if (d->node[n].type == CD_GND)
            w->ground[ed_timing_root(w, n * CD_PIN_STRIDE + CD_PIN_OUTPUT)] = true;
    w->target = ed_timing_root(w, ed_timing_key(to.node, to.out, to.pin));
    unsigned start = ed_timing_root(w, ed_timing_key(from.node, from.out, from.pin));
    for (unsigned e = 0; e < 2; e++) {
        w->start_edge = e;
        ed_timing_walk(w, start, e, 0, 0, false, 0);
    }
    /* Expand successful nets back to terminal IDs for wire highlighting. */
    bool roots[ED_TIMING_NETS];
    memcpy(roots, r->net, sizeof roots);
    for (unsigned i = 0; i < ED_TIMING_NETS; i++)
        r->net[i] = roots[ed_timing_root(w, i)];
    free(w);
    return true;
}
#endif
