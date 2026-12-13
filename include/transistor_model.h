/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Transistor model parameters, defaults, and LG1 field handling. */
#ifndef CD_TRANSISTOR_MODEL_H
#define CD_TRANSISTOR_MODEL_H
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
typedef struct {
    char id[48], part[48], manufacturer[48], revision[48], url[160];
    double beta, reverse_beta, saturation_current, thermal_voltage;
    double vce_max, vcb_max, veb_max, ic_max, power_max;
    double gain_min, gain_max;
} cd_transistor_model;
#define LB_NUMBERS(X)                                                                              \
    X(beta)                                                                                        \
    X(reverse_beta)                                                                                \
    X(saturation_current) X(thermal_voltage) X(vce_max) X(vcb_max) X(veb_max) X(ic_max)            \
        X(power_max) X(gain_min) X(gain_max)
#define LB_STRINGS(X) X(id) X(part) X(manufacturer) X(revision) X(url)
/* Set the requested transistor value. */
static inline bool lb_set(cd_transistor_model *m, const char *key, const char *value) {
#define LB_STRING(k)                                                                               \
    if (!strcmp(key, #k)) {                                                                        \
        if (!*value || strlen(value) >= sizeof m->k)                                               \
            return false;                                                                          \
        for (const char *c = value; *c; c++)                                                       \
            if ((unsigned char)*c <= 32 || (unsigned char)*c > 126)                                \
                return false;                                                                      \
        memset(m->k, 0, sizeof m->k);                                                              \
        strcpy(m->k, value);                                                                       \
        return true;                                                                               \
    }
    LB_STRINGS(LB_STRING)
#undef LB_STRING
    char *end;
    double v = strtod(value, &end);
    if (end == value || *end || !isfinite(v))
        return false;
#define LB_NUMBER(k)                                                                               \
    if (!strcmp(key, #k)) {                                                                        \
        m->k = v;                                                                                  \
        return true;                                                                               \
    }
    LB_NUMBERS(LB_NUMBER)
#undef LB_NUMBER
    return false;
}
/* Check whether the transistor meets its limits. */
static inline bool lb_valid(const cd_transistor_model *m) {
#define LB_CHECK(k)                                                                                \
    if (!isfinite(m->k) || m->k <= 0)                                                              \
        return false;
    LB_NUMBERS(LB_CHECK)
#undef LB_CHECK
#define LB_CHECK_STRING(k)                                                                         \
    if (!memchr(m->k, 0, sizeof m->k) || !*m->k)                                                   \
        return false;
    LB_STRINGS(LB_CHECK_STRING)
#undef LB_CHECK_STRING
    return m->beta >= 1 && m->beta <= 2000 && m->reverse_beta <= 100 &&
           m->saturation_current >= 1e-25 && m->saturation_current <= 1e-6 &&
           m->thermal_voltage >= .01 && m->thermal_voltage <= .1 && m->gain_min <= m->gain_max &&
           m->beta >= m->gain_min && m->beta <= m->gain_max && m->ic_max <= 10 &&
           m->power_max <= 100;
}
/* Return default transistor parameters. */
static inline void lb_default(cd_transistor_model *m, bool bc547) {
    memset(m, 0, sizeof *m);
    strcpy(m->id, "generic");
    strcpy(m->part, bc547 ? "BC547" : "Generic_NPN");
    strcpy(m->manufacturer, bc547 ? "onsemi" : "Generic");
    strcpy(m->revision, bc547 ? "BC550D_Rev6_2026-02" : "nominal_1");
    strcpy(m->url, bc547 ? "https://www.onsemi.com/pdf/datasheet/bc550-d.pdf" : "unspecified");
    m->beta = bc547 ? 200 : 100;
    m->reverse_beta = 3; /* assumed reverse gain; not specified by the datasheet */
    m->thermal_voltage = .025692579;
    m->saturation_current = .002 / ((m->beta / (m->beta + 1)) * expm1(.66 / m->thermal_voltage));
    m->vce_max = 45;
    m->vcb_max = 50;
    m->veb_max = 6;
    m->ic_max = .1;
    m->power_max = .5;
    m->gain_min = bc547 ? 110 : 1;
    m->gain_max = bc547 ? 800 : 2000;
}
/* PNP uses the same positive parameter magnitudes; the circuit type reverses
   junction voltages and terminal currents. kind: 0 generic, 1 BC557B, 2 2N3906. */
static inline void lb_pnp_default(cd_transistor_model *m, unsigned kind) {
    lb_default(m, false);
    strcpy(m->part, kind == 1 ? "BC557B" : kind == 2 ? "2N3906" : "Generic_PNP");
    m->veb_max = 5;
    if (!kind)
        return;
    strcpy(m->manufacturer, "onsemi");
    strcpy(m->id, kind == 1 ? "onsemi_BC557B" : "onsemi_2N3906");
    strcpy(m->revision, kind == 1 ? "BC556B_D_Rev3_2007-03" : "2N3906_D_Rev4_2010-02");
    strcpy(m->url, kind == 1 ? "https://www.onsemi.com/pdf/datasheet/bc556b-d.pdf"
                             : "https://www.onsemi.com/pdf/datasheet/2n3906-d.pdf");
    m->beta = kind == 1 ? 290 : 200;
    m->gain_min = kind == 1 ? 180 : 100;
    m->gain_max = kind == 1 ? 460 : 300;
    m->vce_max = kind == 1 ? 45 : 40;
    m->vcb_max = kind == 1 ? 50 : 40;
    m->ic_max = kind == 1 ? .1 : .2;
    m->power_max = .625;
    double vbe = kind == 1 ? .62 : .70, current = kind == 1 ? .002 : .01;
    m->saturation_current = current / ((m->beta / (m->beta + 1)) * expm1(vbe / m->thermal_voltage));
}
/* Write the transistor. */
static inline bool lb_write(FILE *f, unsigned n, const cd_transistor_model *m) {
    bool ok = true;
#define LB_WRITE_STRING(k) ok &= fprintf(f, "transistor %u " #k " %s\n", n, m->k) > 0;
    LB_STRINGS(LB_WRITE_STRING)
#undef LB_WRITE_STRING
#define LB_WRITE_NUMBER(k) ok &= fprintf(f, "transistor %u " #k " %.17g\n", n, m->k) > 0;
    LB_NUMBERS(LB_WRITE_NUMBER)
#undef LB_WRITE_NUMBER
    return ok;
}
#endif
