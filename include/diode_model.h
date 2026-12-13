/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Diode parameter defaults, validation, and serialisation. */
#ifndef CD_DIODE_MODEL_H
#define CD_DIODE_MODEL_H
#include <stddef.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
/* SI units except recovery in ns. -1 means unspecified, never zero. */
typedef struct {
    char id[48], part[48], manufacturer[48], revision[48], url[160], conditions[384];
    double vf, rs, imax, vr, pmax, cj, trr_ns, vz, rz, izt;
    double vf_max, vf_test_a, cj_bias, cj_hz, leak_a, leak_test_v, tj_max;
} cd_diode_model;
#define LD_NUMBERS(X)                                                                              \
    X(vf)                                                                                          \
    X(rs)                                                                                          \
    X(imax)                                                                                        \
    X(vr) X(pmax) X(cj) X(trr_ns) X(vz) X(rz) X(izt) X(vf_max) X(vf_test_a) X(cj_bias) X(cj_hz)    \
        X(leak_a) X(leak_test_v) X(tj_max)
#define LD_STRINGS(X) X(id) X(part) X(manufacturer) X(revision) X(url) X(conditions)
/* Set the requested diode value. */
static inline bool ld_set(cd_diode_model *m, const char *key, const char *value) {
#define LD_STRING(k)                                                                               \
    if (!strcmp(key, #k)) {                                                                        \
        if (!*value || strlen(value) >= sizeof m->k)                                               \
            return false;                                                                          \
        for (const char *p = value; *p; p++)                                                       \
            if ((unsigned char)*p <= 32 || (unsigned char)*p > 126)                                \
                return false;                                                                      \
        memset(m->k, 0, sizeof m->k);                                                              \
        strcpy(m->k, value);                                                                       \
        return true;                                                                               \
    }
    LD_STRINGS(LD_STRING)
#undef LD_STRING
    char *end;
    double v = strtod(value, &end);
    if (end == value || *end || !isfinite(v))
        return false;
#define LD_NUMBER(k)                                                                               \
    if (!strcmp(key, #k)) {                                                                        \
        m->k = v;                                                                                  \
        return true;                                                                               \
    }
    LD_NUMBERS(LD_NUMBER)
#undef LD_NUMBER
    return false;
}
/* Check whether the diode meets its limits. */
static inline bool ld_valid(const cd_diode_model *m) {
#define LD_CHECK(k)                                                                                \
    if (!isfinite(m->k) || m->k < -1 || m->k > 1e15)                                               \
        return false;
    LD_NUMBERS(LD_CHECK)
#undef LD_CHECK
#define LD_CHECK_STRING(k)                                                                         \
    if (!memchr(m->k, 0, sizeof m->k) || !*m->k)                                                   \
        return false;                                                                              \
    for (const char *p = m->k; *p; p++)                                                            \
        if ((unsigned char)*p <= 32 || (unsigned char)*p > 126)                                    \
            return false;
    LD_STRINGS(LD_CHECK_STRING)
#undef LD_CHECK_STRING
    return m->vf > 0 && m->vf < 100 && m->rs >= .001 && m->rs <= 1e9 && m->imax > 0 &&
           (m->vr > 0 || (m->vz > 0 && m->vr == -1)) && (m->pmax == -1 || m->pmax > 0) &&
           (m->cj == -1 || (m->cj >= 0 && m->cj <= 1)) && (m->trr_ns == -1 || m->trr_ns >= 0) &&
           m->vz >= 0 && m->rz >= .001 && m->izt >= 0;
}
/* Fill in a generic diode model. */
static inline void ld_generic(cd_diode_model *m, bool schottky, bool zener) {
    memset(m, 0, sizeof *m);
    strcpy(m->id, "generic");
    strcpy(m->part, "Generic");
    strcpy(m->manufacturer, "Generic");
    strcpy(m->revision, "1");
    strcpy(m->url, "unspecified");
    strcpy(m->conditions,
           "Generic_assumptions;_piecewise_linear;_capacitance/recovery_unspecified");
    m->vf = schottky ? .3 : .7;
    m->rs = 1;
    m->imax = zener ? .178 : schottky ? 1 : .15;
    m->vr = zener ? -1 : schottky ? 40 : 75;
    m->pmax = zener ? 1.3 : schottky ? -1 : .5;
    m->cj = -1;
    m->trr_ns = -1;
    m->vz = zener ? 5.1 : 0;
    m->rz = 7;
    m->izt = .049;
    m->vf_max = m->vf_test_a = m->cj_bias = m->cj_hz = m->leak_a = m->leak_test_v = m->tj_max = -1;
}
/* Initialise the predefined 1N4148 diode model. */
static inline void ld_4148(cd_diode_model *m) {
    ld_generic(m, false, false);
    strcpy(m->id, "Vishay_1N4148");
    strcpy(m->part, "1N4148");
    strcpy(m->manufacturer, "Vishay");
    strcpy(m->revision, "1.6_2024-11-07");
    strcpy(m->url, "https://www.vishay.com/docs/81857/1n4148.pdf");
    strcpy(m->conditions, "25C_VF_fit_assumed_0.7V_plus_30ohm_Cmax4pF_trr4ns_reference_only");
    m->vf = .7;
    m->rs = 30;
    m->vf_max = 1;
    m->vf_test_a = .01;
    m->imax = .15;
    m->vr = 75;
    m->pmax = .5;
    m->cj = 4e-12;
    m->cj_bias = 0;
    m->cj_hz = 1e6;
    m->trr_ns = 4;
    m->leak_a = 25e-9;
    m->leak_test_v = 20;
    m->tj_max = 175;
}
/* Write the diode. */
static inline bool ld_write(FILE *f, unsigned node, const cd_diode_model *m) {
    bool ok = true;
#define LD_WRITE_S(k) ok &= fprintf(f, "diode %u %s %s\n", node, #k, m->k) > 0;
    LD_STRINGS(LD_WRITE_S)
#undef LD_WRITE_S
#define LD_WRITE_N(k) ok &= fprintf(f, "diode %u %s %.17g\n", node, #k, m->k) > 0;
    LD_NUMBERS(LD_WRITE_N)
#undef LD_WRITE_N
    return ok;
}
#endif
