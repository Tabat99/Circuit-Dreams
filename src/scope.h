/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Passive voltage observation: scope spans never constrain the circuit solver.
   Grid samples use zero-order hold between accepted solver observations. */
static bool ls_valid(const cd_circuit *c, unsigned n) {
    return c && n < c->circuit.nodes && c->circuit.node[n].type == GC_SCOPE;
}
/* Clear the scope state. */
static void ls_clear(CdScope *s) {
    cd_scope_info info = s->info;
    memset(s, 0, sizeof *s);
    s->info = info;
    s->info.count = 0;
    s->info.resolution = 0;
    s->info.held = s->info.capturing = false;
    if (s->info.span <= 0) {
        s->info.span = .1;
        s->info.level = 2.5;
    }
}
/* Publish a completed scope capture for display. */
static void ls_publish(CdScope *s) {
    s->info.count = s->used;
    unsigned start = (s->head + CD_SCOPE_SAMPLES - s->used) % CD_SCOPE_SAMPLES;
    for (unsigned k = 0; k < s->used; k++)
        s->trace[k] = s->ring[(start + k) % CD_SCOPE_SAMPLES];
}
/* Add an item to the scope. */
static void ls_push(CdScope *s, double time, double voltage) {
    s->ring[s->head] = (cd_scope_sample){time, voltage};
    s->head = (s->head + 1) % CD_SCOPE_SAMPLES;
    if (s->used < CD_SCOPE_SAMPLES)
        s->used++;
    if (s->info.capturing && --s->post == 0) {
        ls_publish(s);
        s->info.capturing = false;
        s->info.held = s->info.mode == CD_SCOPE_SINGLE;
    }
}
/* Fill a constant observed interval in bounded work, even at picosecond grid
   spacing over a seconds-long interval. Never skip an in-progress capture. */
static void ls_fill(CdScope *s, double limit, double voltage) {
    double period = s->info.span / (CD_SCOPE_SAMPLES - 1);
    for (unsigned work = 0; work < 2 * CD_SCOPE_SAMPLES && !s->info.held && s->next < limit;
         work++) {
        if (!s->info.capturing) {
            double overdue = floor((limit - s->next) / period);
            if (overdue > CD_SCOPE_SAMPLES)
                s->next += (overdue - CD_SCOPE_SAMPLES) * period;
        }
        if (s->next >= limit)
            break;
        double time = s->next;
        ls_push(s, time, voltage);
        s->next = time + period;
        if (s->next <= time)
            s->next = nextafter(time, INFINITY);
    }
}
/* Align pre-trigger history to the trigger's grid, preserving the requested
   total span even when an event falls between the old display sample times. */
static void ls_trigger(CdScope *s, double now, double voltage) {
    cd_scope_sample old[CD_SCOPE_SAMPLES], pre[CD_SCOPE_SAMPLES / 2];
    unsigned count = s->used, start = (s->head + CD_SCOPE_SAMPLES - count) % CD_SCOPE_SAMPLES;
    for (unsigned k = 0; k < count; k++)
        old[k] = s->ring[(start + k) % CD_SCOPE_SAMPLES];
    double period = s->info.span / (CD_SCOPE_SAMPLES - 1);
    unsigned at = 0;
    for (unsigned k = 0; k < CD_SCOPE_SAMPLES / 2; k++) {
        double time = now - (CD_SCOPE_SAMPLES / 2 - k) * period;
        while (at + 1 < count && old[at + 1].time <= time)
            at++;
        pre[k] = (cd_scope_sample){time, count && old[at].time <= time ? old[at].voltage : NAN};
    }
    s->head = s->used = 0;
    for (unsigned k = 0; k < CD_SCOPE_SAMPLES / 2; k++)
        ls_push(s, pre[k].time, pre[k].voltage);
    s->info.capturing = true;
    s->post = CD_SCOPE_SAMPLES / 2;
    ls_push(s, now, voltage);
    s->next = now + period;
}
/* Sample the scope at the current timepoint. */
static void ls_sample(cd_circuit *c) {
    lmeter_sample(c);
    for (unsigned n = 0; n < c->circuit.nodes; n++) {
        if (!ls_valid(c, n))
            continue;
        CdScope *s = &c->electrical->scope[n];
        if (s->info.held)
            continue;
        double now = c->runtime.time, v = NAN;
        cd_get_voltage(c, n, false, 0, &v);
        bool negative=false;
        for(unsigned w=0;w<c->circuit.wires;w++){const GrWire*x=&c->circuit.wire[w];negative|=(x->target==n&&!(x->flags&2)&&x->input==1)||(x->source==n&&(x->flags&1)&&x->output==1);}
        if(negative) {
            int a=c->electrical->parent[le_pin(n,false,0)],b=c->electrical->parent[le_pin(n,false,1)];
            v=!c->electrical->unknown[a]&&!c->electrical->unknown[b]&&(le_root(c->electrical->island,a)==le_root(c->electrical->island,b)||(!c->electrical->floating[a]&&!c->electrical->floating[b]))?c->electrical->voltage[a]-c->electrical->voltage[b]:NAN;
        } else if (cd_is_floating(c, n, false, 0)) v=NAN;
        if (!s->observed) {
            s->observed = true;
            s->previous = v;
            s->previous_valid = isfinite(v);
            s->previous_time = now;
            s->next = now;
        }
        s->info.resolution = fmax(s->info.resolution, now - s->previous_time);
        bool cross = isfinite(v) && s->previous_valid &&
                     (s->info.falling ? s->previous > s->info.level && v <= s->info.level
                                      : s->previous < s->info.level && v >= s->info.level);
        /* Track real solver observations rather than a potentially aliased
           display trace. An adaptive envelope and hysteresis reject DC/noise. */
        if(isfinite(v)) {
            if(!s->frequency_seen){s->frequency_min=s->frequency_max=v;s->frequency_seen=true;}
            double elapsed=fmax(0,now-s->previous_time);
            double decay=exp(-elapsed/fmax(.01,s->info.span));
            s->frequency_min=fmin(v,v+(s->frequency_min-v)*decay);
            s->frequency_max=fmax(v,v+(s->frequency_max-v)*decay);
            double range=s->frequency_max-s->frequency_min;
            if(range>1e-6) {
                double high=s->frequency_min+.6*range,low=s->frequency_min+.4*range;
                if(!s->frequency_high&&v>=high) {
                    double edge=now;
                    if(s->previous_valid&&v>s->previous&&s->previous<high)
                        edge=s->previous_time+(now-s->previous_time)*(high-s->previous)/(v-s->previous);
                    if(s->frequency_started){s->frequency_previous=s->frequency_period;s->frequency_period=edge-s->frequency_rise;}
                    s->frequency_rise=edge;s->frequency_started=true;s->frequency_high=true;
                } else if(s->frequency_high&&v<=low)s->frequency_high=false;
            }
        } else {s->frequency_seen=s->frequency_high=s->frequency_started=false;s->frequency_period=s->frequency_previous=0;}
        ls_fill(s, now, s->previous);
        if (s->info.held)
            continue;
        if (s->info.mode != CD_SCOPE_AUTO && !s->info.capturing &&
            s->used >= CD_SCOPE_SAMPLES / 2 && cross) {
            ls_trigger(s, now, v);
        } else
            ls_fill(s, nextafter(now, INFINITY), v);
        s->previous = v;
        s->previous_valid = isfinite(v);
        s->previous_time = now;
        if (s->info.mode == CD_SCOPE_AUTO)
            ls_publish(s);
    }
}
/* Set the simulated oscilloscope configuration. */
bool cd_scope_configure(cd_circuit *c, unsigned n, cd_scope_mode mode, double level, bool falling,
                        double span) {
    if (!ls_valid(c, n) || mode < CD_SCOPE_AUTO || mode > CD_SCOPE_SINGLE || !isfinite(level) ||
        !isfinite(span) || span < 1e-9 || span > 100)
        return false;
    CdScope *s = &c->electrical->scope[n];
    s->info.mode = mode;
    s->info.level = level;
    s->info.falling = falling;
    s->info.span = span;
    ls_clear(s);
    return true;
}
/* Set whether the scope holds its current capture. */
bool cd_scope_hold(cd_circuit *c, unsigned n, bool hold) {
    if (!ls_valid(c, n))
        return false;
    CdScope *s = &c->electrical->scope[n];
    if (hold && !s->info.count)
        ls_publish(s);
    s->info.held = hold;
    if (!hold) {
        s->info.capturing = false;
        s->previous_valid = s->observed = false;
        s->head = s->used = s->post = 0;
        s->next = 0;
        s->info.resolution = 0;
    }
    return true;
}
/* Arm the scope for a new triggered capture. */
bool cd_scope_arm(cd_circuit *c, unsigned n) {
    if (!ls_valid(c, n))
        return false;
    ls_clear(&c->electrical->scope[n]);
    return true;
}
/* Read the oscilloscope into caller-provided storage. */
unsigned cd_scope_read(const cd_circuit *c, unsigned n, cd_scope_sample *out, unsigned capacity,
                       cd_scope_info *info) {
    if (!ls_valid(c, n))
        return 0;
    const CdScope *s = &c->electrical->scope[n];
    if (info)
        *info = s->info;
    unsigned count = s->info.count < capacity ? s->info.count : capacity;
    if (out)
        memcpy(out, s->trace, count * sizeof *out);
    return count;
}
