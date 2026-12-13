/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* NE555 model defaults, validation, and LG1 field handling. */
#ifndef CD_TIMER_MODEL_H
#define CD_TIMER_MODEL_H
/* TI NE555 behavioural model. Electrical fields use SI units; event delays use ns. Fitted
 * quantities are documented in TIMERS.md. */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
typedef struct {
    double vmin;
    double vmax;
    double divider;
    double reset;
    double drop;
    double rsource;
    double rsink;
    double rdischarge;
    double imax;
    double iquiescent;
    /* Nominal event delays, ns. Zero means ideal/uncharacterised. */
    double trigger_ns;
    double threshold_ns;
    double reset_ns;
    double discharge_on_ns;
    double discharge_off_ns;

} cd_timer_model;
/* Return default timer parameters. */
static inline void lt_default(cd_timer_model *m) {
    memset(m, 0, sizeof *m);
    m->vmin = 4.5;
    m->vmax = 16;
    m->divider = 5000;
    m->reset = 0.7;
    m->drop = 1.2;
    m->rsource = 5;
    m->rsink = 20;
    m->rdischarge = 20;
    m->imax = 0.2;
    m->iquiescent = 0.003;
}
/* Check whether the timer meets its limits. */
static inline bool lt_valid(const cd_timer_model *m) {
    if (!isfinite(m->vmin) || m->vmin <= 0)
        return false;
    if (!isfinite(m->vmax) || m->vmax <= 0)
        return false;
    if (!isfinite(m->divider) || m->divider <= 0)
        return false;
    if (!isfinite(m->reset) || m->reset <= 0)
        return false;
    if (!isfinite(m->drop) || m->drop <= 0)
        return false;
    if (!isfinite(m->rsource) || m->rsource <= 0)
        return false;
    if (!isfinite(m->rsink) || m->rsink <= 0)
        return false;
    if (!isfinite(m->rdischarge) || m->rdischarge <= 0)
        return false;
    if (!isfinite(m->imax) || m->imax <= 0)
        return false;
    if (!isfinite(m->iquiescent) || m->iquiescent <= 0)
        return false;
    if (!isfinite(m->trigger_ns) || m->trigger_ns < 0 || m->trigger_ns > 1e9)
        return false;
    if (!isfinite(m->threshold_ns) || m->threshold_ns < 0 || m->threshold_ns > 1e9)
        return false;
    if (!isfinite(m->reset_ns) || m->reset_ns < 0 || m->reset_ns > 1e9)
        return false;
    if (!isfinite(m->discharge_on_ns) || m->discharge_on_ns < 0 || m->discharge_on_ns > 1e9)
        return false;
    if (!isfinite(m->discharge_off_ns) || m->discharge_off_ns < 0 || m->discharge_off_ns > 1e9)
        return false;
    return m->vmin < m->vmax && m->vmax <= 20 && m->divider >= 1 && m->reset < m->vmin &&
           m->drop < m->vmin && m->imax <= 1 && m->rsource >= .01 && m->rsink >= .01 &&
           m->rdischarge >= .01;
}
/* Set the requested timer value. */
static inline bool lt_set(cd_timer_model *m, const char *key, const char *value) {
    char *end;
    double v = strtod(value, &end);
    if (end == value || *end || !isfinite(v))
        return false;
    if (!strcmp(key, "vmin")) {
        m->vmin = v;
        return true;
    }
    if (!strcmp(key, "vmax")) {
        m->vmax = v;
        return true;
    }
    if (!strcmp(key, "divider")) {
        m->divider = v;
        return true;
    }
    if (!strcmp(key, "reset")) {
        m->reset = v;
        return true;
    }
    if (!strcmp(key, "drop")) {
        m->drop = v;
        return true;
    }
    if (!strcmp(key, "rsource")) {
        m->rsource = v;
        return true;
    }
    if (!strcmp(key, "rsink")) {
        m->rsink = v;
        return true;
    }
    if (!strcmp(key, "rdischarge")) {
        m->rdischarge = v;
        return true;
    }
    if (!strcmp(key, "imax")) {
        m->imax = v;
        return true;
    }
    if (!strcmp(key, "iquiescent")) {
        m->iquiescent = v;
        return true;
    }
    if (!strcmp(key, "trigger_ns")) {
        m->trigger_ns = v;
        return true;
    }
    if (!strcmp(key, "threshold_ns")) {
        m->threshold_ns = v;
        return true;
    }
    if (!strcmp(key, "reset_ns")) {
        m->reset_ns = v;
        return true;
    }
    if (!strcmp(key, "discharge_on_ns")) {
        m->discharge_on_ns = v;
        return true;
    }
    if (!strcmp(key, "discharge_off_ns")) {
        m->discharge_off_ns = v;
        return true;
    }
    return false;
}
/* Write the timer. */
static inline bool lt_write(FILE *f, unsigned n, const cd_timer_model *m) {
    bool ok = true;
    ok &= fprintf(f, "timer %u vmin %.17g\n", n, m->vmin) > 0;
    ok &= fprintf(f, "timer %u vmax %.17g\n", n, m->vmax) > 0;
    ok &= fprintf(f, "timer %u divider %.17g\n", n, m->divider) > 0;
    ok &= fprintf(f, "timer %u reset %.17g\n", n, m->reset) > 0;
    ok &= fprintf(f, "timer %u drop %.17g\n", n, m->drop) > 0;
    ok &= fprintf(f, "timer %u rsource %.17g\n", n, m->rsource) > 0;
    ok &= fprintf(f, "timer %u rsink %.17g\n", n, m->rsink) > 0;
    ok &= fprintf(f, "timer %u rdischarge %.17g\n", n, m->rdischarge) > 0;
    ok &= fprintf(f, "timer %u imax %.17g\n", n, m->imax) > 0;
    ok &= fprintf(f, "timer %u iquiescent %.17g\n", n, m->iquiescent) > 0;
    ok &= fprintf(f, "timer %u trigger_ns %.17g\n", n, m->trigger_ns) > 0;
    ok &= fprintf(f, "timer %u threshold_ns %.17g\n", n, m->threshold_ns) > 0;
    ok &= fprintf(f, "timer %u reset_ns %.17g\n", n, m->reset_ns) > 0;
    ok &= fprintf(f, "timer %u discharge_on_ns %.17g\n", n, m->discharge_on_ns) > 0;
    ok &= fprintf(f, "timer %u discharge_off_ns %.17g\n", n, m->discharge_off_ns) > 0;
    return ok;
}
#endif
