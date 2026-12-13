/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Adapted from GhastRunner src/circuits.h; see LICENSE and docs/EXTRACTION.md. */
#ifndef GR_CIRCUITS_H
#define GR_CIRCUITS_H
#include "../include/circuit_dreams.h"
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define GR_CIRCUIT_NODES CD_MAX_NODES
#define GR_CIRCUIT_WIRES CD_MAX_WIRES

typedef enum {
#define CD_COMPONENT(id, token, display, inputs, outputs, variable) GC_##id,
#include "../include/component_catalog.def"
#undef CD_COMPONENT
    GC_TYPES
} GrGateType;
#include "component_metadata.h"
/* Clock has its own position in the public type order. */

typedef struct {
    uint16_t x, y, hz100;
    uint8_t type, inputs, value, rotation;
} GrGate;
typedef struct {
    uint8_t source, output, target, input, flags;
} GrWire;
typedef struct {
    uint16_t columns, rows, nodes, wires;
    GrGate node[GR_CIRCUIT_NODES];
    GrWire wire[GR_CIRCUIT_WIRES];
    int16_t source[GR_CIRCUIT_NODES][CD_MAX_INPUTS];
    uint8_t pin[GR_CIRCUIT_NODES][CD_MAX_INPUTS], order[GR_CIRCUIT_NODES];
    uint16_t ordered;
} GrCircuit;
typedef struct GrCircuitRuntime {
    uint16_t output[GR_CIRCUIT_NODES];
    uint8_t q[GR_CIRCUIT_NODES], previous[GR_CIRCUIT_NODES], input[GR_CIRCUIT_NODES];
    double clock_hz[GR_CIRCUIT_NODES], phase[GR_CIRCUIT_NODES], time, scope_rise[GR_CIRCUIT_NODES],
        scope_period[GR_CIRCUIT_NODES], sample_time;
    uint8_t scope_previous[GR_CIRCUIT_NODES], clock_folded[GR_CIRCUIT_NODES];
    uint64_t wave[GR_CIRCUIT_NODES];
    bool fault;
    bool external_inputs;
    bool accepted_timepoint; /* companion states already settled at old time */
    uint8_t level[GR_CIRCUIT_NODES][CD_MAX_INPUTS];
    bool (*external_settle)(const GrCircuit *, struct GrCircuitRuntime *, void *);
    void *electrical_context;
} GrCircuitRuntime;
/* Return the legacy logic graph input count for a gate type. */
static inline int gr_gate_inputs(int type) {
    return cd_component_valid(type) ? (int)cd_component_info[type].inputs : 0;
}
/* Return the legacy logic graph output count for a gate type. */
static inline int gr_gate_outputs(int type) {
    return cd_component_valid(type) ? (int)cd_component_info[type].outputs : 0;
}
/* Check whether the catalogue permits a variable gate input count. */
static inline bool gr_gate_variable(int type) {
    return cd_component_valid(type) && cd_component_info[type].variable;
}
/* Identify low-level logic nodes whose outputs retain state. */
static inline bool gr_gate_memory(int type) {
    return type == GC_LATCH259 || type == GC_SHIFT595 || type == GC_SHIFT165 || type == GC_DRIVER4511 || type == GC_COUNTER16X || type == GC_COUNTER19X || type == GC_TFF || type == GC_NE555 || (type >= GC_LATCH && type <= GC_JKA);
}

/* Reset the low-level circuit to an empty graph. */
static inline void gr_circuit_empty(GrCircuit *c) {
    memset(c, 0, sizeof *c);
    c->columns = 32;
    c->rows = 24;
}

/* Read the signal delivered to a node input. */
static inline bool gr_circuit_signal(const GrCircuit *c, const GrCircuitRuntime *r, int n, int p) {
    if (r->external_inputs)
        return r->level[n][p] != 0;
    int source = c->source[n][p];
    return source >= 0 && ((r->output[source] >> c->pin[n][p]) & 1);
}
/* Encode a Boolean state as the packed Q and inverted-Q outputs. */
static inline uint8_t gr_circuit_q(bool q) { return q ? 1 : 2; }
/* Propagate logic outputs until the circuit stabilises. */
static inline bool gr_circuit_settle(const GrCircuit *c, GrCircuitRuntime *r) {
    if (r->external_settle)
        return r->external_settle(c, r, r->electrical_context);
    for (int pass = 0; pass <= c->nodes; ++pass) {
        for (int k = 0; k < c->ordered; ++k) {
            int i = c->order[k], t = c->node[i].type;
            bool a = true, o = false;
            int ones = 0;
            for (int p = 0; p < c->node[i].inputs; ++p) {
                bool v = gr_circuit_signal(c, r, i, p);
                a &= v;
                o |= v;
                ones += v;
            }
            if (t == GC_SWITCH2 || t == GC_SWITCH3) {
                uint8_t value = 0;
                if (r->input[i])
                    for (int p = 0; p < c->node[i].inputs; p++)
                        if (gr_circuit_signal(c, r, i, p))
                            value |= (uint8_t)(1u << p);
                r->output[i] = value;
                continue;
            }
            if (t == GC_MUX2) {
                uint8_t mask = 0;
                bool en = !gr_circuit_signal(c, r, i, 9), sel = gr_circuit_signal(c, r, i, 8);
                for (int ch = 0; ch < 4; ch++)
                    if (en && gr_circuit_signal(c, r, i, 2 * ch + (sel ? 1 : 0)))
                        mask |= (uint8_t)(1u << ch);
                r->output[i] = mask;
                continue;
            }
            bool v = t == GC_PWR       ? true
                     : t == GC_GND     ? false
                     : t == GC_UNUSED7 ? r->input[i] != 0
                     : t == GC_NOT     ? !o
                     : t == GC_AND     ? a
                     : t == GC_NAND    ? !a
                     : t == GC_OR      ? o
                     : t == GC_NOR     ? !o
                     : t == GC_XOR     ? (ones % 2) != 0
                     : t == GC_XNOR    ? (ones % 2) == 0
                                       : o;
            r->output[i] = (uint8_t)v;
        }
        bool changed = false;
        uint8_t next[GR_CIRCUIT_NODES];
        memcpy(next, r->q, sizeof next);
        for (int i = 0; i < c->nodes; ++i)
            if (c->node[i].type == GC_LATCH && gr_circuit_signal(c, r, i, 1)) {
                next[i] = (uint8_t)gr_circuit_signal(c, r, i, 0);
                changed |= next[i] != r->q[i];
            }
        if (!changed)
            return true;
        for (int i = 0; i < c->nodes; ++i)
            if (c->node[i].type == GC_LATCH) {
                r->q[i] = next[i];
                r->output[i] = gr_circuit_q(next[i] != 0);
            }
    }
    r->fault = true;
    return false;
}
/* Restore the initial circuit state. */
static inline void gr_circuit_reset(const GrCircuit *c, GrCircuitRuntime *r) {
    memset(r, 0, sizeof *r);
    for (int i = 0; i < c->nodes; ++i) {
        r->clock_hz[i] = c->node[i].hz100 / 100.0;
        r->input[i] = c->node[i].value;
        r->q[i] = c->node[i].value;
        if (gr_gate_memory(c->node[i].type) && c->node[i].type != GC_CLOCK)
            r->output[i] = gr_circuit_q(r->q[i] != 0);
    }
    gr_circuit_settle(c, r);
}
/* Scope sampling is shared by the legacy digital advance and the accepted
   analogue advance; a prepared scope list avoids scanning unrelated parts. */
static inline void gr_circuit_scope_sample(const GrCircuit *c, GrCircuitRuntime *r,
                                          double step, const unsigned *scope, unsigned count) {
        r->sample_time += step;
        for (unsigned k = 0, i; k < count && (i = scope ? scope[k] : k, true); k++)
            if (c->node[i].type == GC_SCOPE) {
                bool high = gr_circuit_signal(c, r, i, 0);
                if (high && !r->scope_previous[i]) {
                    if (r->scope_rise[i] > 0)
                        r->scope_period[i] = r->time - r->scope_rise[i];
                    r->scope_rise[i] = r->time;
                }
                r->scope_previous[i] = (uint8_t)high;
            }
        if (r->sample_time + 1e-10 >= 1.0 / 60) {
            r->sample_time -= 1.0 / 60;
            for (unsigned k = 0, i; k < count && (i = scope ? scope[k] : k, true); k++)
                if (c->node[i].type == GC_SCOPE)
                    r->wave[i] = (r->wave[i] << 1) | (uint64_t)gr_circuit_signal(c, r, i, 0);
        }
}
/* Advance the circuit in simulated time. */
static inline void gr_circuit_advance(const GrCircuit *c, GrCircuitRuntime *r, double dt) {
    if (r->fault || !isfinite(dt) || dt <= 0)
        return;
    while (dt > 0) {
        double step = dt < 1.0 / 240 ? dt : 1.0 / 240;
        dt -= step;
        if (!r->accepted_timepoint && !gr_circuit_settle(c, r))
            return;
        r->time += step;
        for (int i = 0; i < c->nodes; ++i)
            if (c->node[i].type == GC_CLOCK) {
                if(r->clock_folded[i]) {
                    if(!gr_circuit_signal(c,r,i,0)||r->clock_hz[i]<=0){r->phase[i]=0;r->output[i]=0;}
                    else {double half=.5/r->clock_hz[i],phase=r->phase[i]+step;
                        double edges=floor(phase/half+1e-10);
                        if(fmod(edges,2)>=1)r->output[i]^=1;
                        r->phase[i]=fmax(0,phase-edges*half);}
                    continue;
                }
                if (!gr_circuit_signal(c, r, i, 0) || r->clock_hz[i] <= 0) {
                    r->phase[i] = 0;
                    r->output[i] = 0;
                } else {
                    double half = .5 / r->clock_hz[i];
                    r->phase[i] += step;
                    if (r->phase[i] + half * 1e-10 >= half) {
                        r->phase[i] = fmax(0, r->phase[i] - half);
                        r->output[i] ^= 1;
                    }
                }
            }
        if (!gr_circuit_settle(c, r))
            return;
        uint8_t next[GR_CIRCUIT_NODES];
        memcpy(next, r->q, sizeof next);
        for (int i = 0; i < c->nodes; ++i) {
            int t = c->node[i].type;
            if ((t < GC_DFF || t > GC_JKA) && t != GC_TFF)
                continue;
            if (r->external_settle)
                continue;
            bool clk = gr_circuit_signal(c, r, i, 0), rise = clk && !r->previous[i];
            r->previous[i] = (uint8_t)clk;
            bool q = r->q[i] != 0;
            if (t == GC_DFFA || t == GC_JKA) {
                int p = t == GC_DFFA ? 2 : 3;
                if (gr_circuit_signal(c, r, i, p + 1))
                    q = false;
                else if (gr_circuit_signal(c, r, i, p))
                    q = true;
                else if (rise) {
                    if (t == GC_DFFA)
                        q = gr_circuit_signal(c, r, i, 1);
                    else {
                        bool j = gr_circuit_signal(c, r, i, 1), k = gr_circuit_signal(c, r, i, 2);
                        q = j && k ? !q : j ? true : k ? false : q;
                    }
                }
            } else if (rise) {
                if (t == GC_TFF) {
                    if (gr_circuit_signal(c, r, i, 1))
                        q = !q;
                } else if (t == GC_DFF)
                    q = gr_circuit_signal(c, r, i, 1);
                else {
                    bool j = gr_circuit_signal(c, r, i, 1), k = gr_circuit_signal(c, r, i, 2);
                    q = j && k ? !q : j ? true : k ? false : q;
                }
            }
            next[i] = (uint8_t)q;
        }
        for (int i = 0; i < c->nodes; ++i)
            if (!r->external_settle && ((c->node[i].type >= GC_DFF && c->node[i].type <= GC_JKA) ||
                                        c->node[i].type == GC_TFF)) {
                r->q[i] = next[i];
                r->output[i] = gr_circuit_q(next[i] != 0);
            }
        if (!gr_circuit_settle(c, r))
            return;
        if (!gr_circuit_settle(c, r))
            return;
        gr_circuit_scope_sample(c,r,step,NULL,c->nodes);
    }
}

#endif
