/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Flip-flop timing parameters and LG1 model records. */
#ifndef CD_FLIPFLOP_MODEL_H
#define CD_FLIPFLOP_MODEL_H
#include <stdbool.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* Generic nominal timing, ns; zero = ideal/uncharacterised. */
typedef struct {
    char part[48], manufacturer[48], revision[32];
    bool async_active_low, k_inverted, reject_both_async;
    double vmin, vmax, vil, vih;
    double clock_pulse_ns, async_pulse_ns;
    double clock_q_ns;
    double async_ns;
    double setup_ns;
    double hold_ns;
    double recovery_ns;
    double removal_ns;
} cd_flipflop_model;
/* Return default flip-flop parameters. */
static inline void lf_default(cd_flipflop_model *m) {
    memset(m, 0, sizeof *m);
    m->vmin = 4.5;
    m->vmax = 5.5;
    m->vil = 2.5;
    m->vih = 2.5;
}
/* Check whether the flip-flop meets its limits. */
static inline bool lf_valid(const cd_flipflop_model *m) {
    if (!isfinite(m->vmin) || !isfinite(m->vmax) || m->vmin <= 0 || m->vmax < m->vmin ||
        m->vmax > 20 || !isfinite(m->vil) || !isfinite(m->vih) || m->vil < 0 || m->vih < m->vil ||
        m->vih > m->vmin || !isfinite(m->clock_pulse_ns) || m->clock_pulse_ns < 0 ||
        m->clock_pulse_ns > 1e9 || !isfinite(m->async_pulse_ns) || m->async_pulse_ns < 0 ||
        m->async_pulse_ns > 1e9)
        return false;
    if (!isfinite(m->clock_q_ns) || m->clock_q_ns < 0 || m->clock_q_ns > 1e9)
        return false;
    if (!isfinite(m->async_ns) || m->async_ns < 0 || m->async_ns > 1e9)
        return false;
    if (!isfinite(m->setup_ns) || m->setup_ns < 0 || m->setup_ns > 1e9)
        return false;
    if (!isfinite(m->hold_ns) || m->hold_ns < 0 || m->hold_ns > 1e9)
        return false;
    if (!isfinite(m->recovery_ns) || m->recovery_ns < 0 || m->recovery_ns > 1e9)
        return false;
    if (!isfinite(m->removal_ns) || m->removal_ns < 0 || m->removal_ns > 1e9)
        return false;
    return true;
}
/* Set the requested flip-flop value. */
static inline bool lf_set(cd_flipflop_model *m, const char *key, const char *value) {
    char *field = !strcmp(key, "part")           ? m->part
                  : !strcmp(key, "manufacturer") ? m->manufacturer
                  : !strcmp(key, "revision")     ? m->revision
                                                 : NULL;
    size_t size = !strcmp(key, "revision") ? sizeof m->revision : sizeof m->part;
    if (field) {
        if (!*value || strlen(value) >= size || strpbrk(value, " \t\r\n"))
            return false;
        memset(field, 0, size);
        strcpy(field, value);
        return true;
    }
    char *end;
    double v = strtod(value, &end);
    if (end == value || *end || !isfinite(v))
        return false;
    bool *flag = !strcmp(key, "async_active_low")    ? &m->async_active_low
                 : !strcmp(key, "k_inverted")        ? &m->k_inverted
                 : !strcmp(key, "reject_both_async") ? &m->reject_both_async
                                                     : NULL;
    if (flag) {
        if (v != 0 && v != 1)
            return false;
        *flag = v != 0;
        return true;
    }
    double *number = !strcmp(key, "vcc_min")          ? &m->vmin
                     : !strcmp(key, "vcc_max")        ? &m->vmax
                     : !strcmp(key, "vil_max")        ? &m->vil
                     : !strcmp(key, "vih_min")        ? &m->vih
                     : !strcmp(key, "clock_pulse_ns") ? &m->clock_pulse_ns
                     : !strcmp(key, "async_pulse_ns") ? &m->async_pulse_ns
                                                      : NULL;
    if (number) {
        *number = v;
        return true;
    }
    if (!strcmp(key, "clock_q_ns")) {
        m->clock_q_ns = v;
        return true;
    }
    if (!strcmp(key, "async_ns")) {
        m->async_ns = v;
        return true;
    }
    if (!strcmp(key, "setup_ns")) {
        m->setup_ns = v;
        return true;
    }
    if (!strcmp(key, "hold_ns")) {
        m->hold_ns = v;
        return true;
    }
    if (!strcmp(key, "recovery_ns")) {
        m->recovery_ns = v;
        return true;
    }
    if (!strcmp(key, "removal_ns")) {
        m->removal_ns = v;
        return true;
    }
    return false;
}
/* Write the flip-flop. */
static inline bool lf_write(FILE *f, unsigned n, const cd_flipflop_model *m) {
    bool ok = true;
    if (*m->part)
        ok &= fprintf(f, "flipflop %u part %s\n", n, m->part) > 0;
    if (*m->manufacturer)
        ok &= fprintf(f, "flipflop %u manufacturer %s\n", n, m->manufacturer) > 0;
    if (*m->revision)
        ok &= fprintf(f, "flipflop %u revision %s\n", n, m->revision) > 0;
    ok &= fprintf(f, "flipflop %u async_active_low %u\n", n, m->async_active_low) > 0;
    ok &= fprintf(f, "flipflop %u k_inverted %u\n", n, m->k_inverted) > 0;
    ok &= fprintf(f, "flipflop %u reject_both_async %u\n", n, m->reject_both_async) > 0;
    ok &= fprintf(f, "flipflop %u vcc_min %.17g\n", n, m->vmin) > 0;
    ok &= fprintf(f, "flipflop %u vcc_max %.17g\n", n, m->vmax) > 0;
    ok &= fprintf(f, "flipflop %u vil_max %.17g\n", n, m->vil) > 0;
    ok &= fprintf(f, "flipflop %u vih_min %.17g\n", n, m->vih) > 0;
    ok &= fprintf(f, "flipflop %u clock_pulse_ns %.17g\n", n, m->clock_pulse_ns) > 0;
    ok &= fprintf(f, "flipflop %u async_pulse_ns %.17g\n", n, m->async_pulse_ns) > 0;
    ok &= fprintf(f, "flipflop %u clock_q_ns %.17g\n", n, m->clock_q_ns) > 0;
    ok &= fprintf(f, "flipflop %u async_ns %.17g\n", n, m->async_ns) > 0;
    ok &= fprintf(f, "flipflop %u setup_ns %.17g\n", n, m->setup_ns) > 0;
    ok &= fprintf(f, "flipflop %u hold_ns %.17g\n", n, m->hold_ns) > 0;
    ok &= fprintf(f, "flipflop %u recovery_ns %.17g\n", n, m->recovery_ns) > 0;
    ok &= fprintf(f, "flipflop %u removal_ns %.17g\n", n, m->removal_ns) > 0;
    return ok;
}
#endif
