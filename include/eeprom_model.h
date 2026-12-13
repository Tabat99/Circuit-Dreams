/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* EEPROM model parameters and memory-record encoding. */
#ifndef CD_EEPROM_MODEL_H
#define CD_EEPROM_MODEL_H
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define CD_EEPROM_BYTES 131072u
#define CD_EEPROM_PAGE 128u
/* Microchip DS20002270F. SI voltages, Hz, milliseconds and nanoseconds. */
typedef struct {
    char part[48], manufacturer[48];
    double vmin, vmax, write_ms, max_hz, low_hz, taa_ns, low_taa_ns;
} cd_eeprom_model;
/* Return default EEPROM parameters. */
static inline void em_default(cd_eeprom_model *m) {
    memset(m, 0, sizeof *m);
    strcpy(m->part, "24LC1026");
    strcpy(m->manufacturer, "Microchip");
    m->vmin = 2.5;
    m->vmax = 5.5;
    m->write_ms = 3;
    m->max_hz = 400000;
    m->low_hz = 100000;
    m->taa_ns = 900;
    m->low_taa_ns = 3500;
}
/* Return the EEPROM word. */
static inline bool em_word(const char *s, size_t cap) {
    if (!memchr(s, 0, cap) || !*s)
        return false;
    for (; *s; s++)
        if (!((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') ||
              *s == '_' || *s == '-' || *s == '.'))
            return false;
    return true;
}
/* Check whether the EEPROM meets its limits. */
static inline bool em_valid(const cd_eeprom_model *m) {
    return em_word(m->part, sizeof m->part) && em_word(m->manufacturer, sizeof m->manufacturer) &&
           isfinite(m->vmin) && isfinite(m->vmax) && m->vmin > 0 && m->vmax >= m->vmin &&
           m->vmax <= 20 && isfinite(m->write_ms) && m->write_ms > 0 && m->write_ms <= 100 &&
           isfinite(m->max_hz) && m->max_hz > 0 && m->max_hz <= 1e7 && isfinite(m->low_hz) &&
           m->low_hz > 0 && m->low_hz <= 1e7 && isfinite(m->taa_ns) && m->taa_ns >= 0 &&
           m->taa_ns <= 1e6 && isfinite(m->low_taa_ns) && m->low_taa_ns >= 0 &&
           m->low_taa_ns <= 1e6;
}
/* Set the requested EEPROM value. */
static inline bool em_set(cd_eeprom_model *m, const char *k, const char *v) {
    if (!strcmp(k, "part") || !strcmp(k, "manufacturer")) {
        if (!*v || strlen(v) >= 48)
            return false;
        for (const char *p = v; *p; p++)
            if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
                  (*p >= '0' && *p <= '9') || *p == '_' || *p == '-' || *p == '.'))
                return false;
        strcpy(!strcmp(k, "part") ? m->part : m->manufacturer, v);
        return true;
    }
    char *end;
    double x = strtod(v, &end);
    if (!*v || *end || !isfinite(x))
        return false;
#define EM_FIELD(f)                                                                                \
    if (!strcmp(k, #f)) {                                                                          \
        m->f = x;                                                                                  \
        return true;                                                                               \
    }
    EM_FIELD(vmin)
    EM_FIELD(vmax) EM_FIELD(write_ms) EM_FIELD(max_hz) EM_FIELD(low_hz) EM_FIELD(taa_ns)
        EM_FIELD(low_taa_ns)
#undef EM_FIELD
            return false;
}
/* Write the EEPROM. */
static inline bool em_write(FILE *f, unsigned n, const cd_eeprom_model *m) {
    bool ok = fprintf(f, "eeprom %u part %s\neeprom %u manufacturer %s\n", n, m->part, n,
                      m->manufacturer) > 0;
#define EM_FIELD(k) ok &= fprintf(f, "eeprom %u " #k " %.17g\n", n, m->k) > 0;
    EM_FIELD(vmin)
    EM_FIELD(vmax) EM_FIELD(write_ms) EM_FIELD(max_hz) EM_FIELD(low_hz) EM_FIELD(taa_ns)
        EM_FIELD(low_taa_ns)
#undef EM_FIELD
            return ok;
}
/* Write the EEPROM data. */
static inline bool em_data_write(FILE *f, unsigned n, const unsigned char *data) {
    for (unsigned a = 0; a < CD_EEPROM_BYTES; a += 64) {
        bool used = false;
        for (unsigned j = 0; j < 64; j++)
            used |= data[a + j] != 255;
        if (!used)
            continue;
        if (fprintf(f, "eeprom-data %u %u ", n, a) < 0)
            return false;
        for (unsigned j = 0; j < 64; j++)
            if (fprintf(f, "%02x", data[a + j]) < 0)
                return false;
        if (fputc('\n', f) == EOF)
            return false;
    }
    return true;
}
/* Read the EEPROM data into caller-provided storage. */
static inline bool em_data_read(unsigned char *data, unsigned a, const char *hex) {
    size_t len = strlen(hex);
    if (!len || (len & 1) || len > 128 || a >= CD_EEPROM_BYTES || len / 2 > CD_EEPROM_BYTES - a)
        return false;
    for (size_t j = 0; j < len; j++)
        if (!((hex[j] >= '0' && hex[j] <= '9') || (hex[j] >= 'a' && hex[j] <= 'f') ||
              (hex[j] >= 'A' && hex[j] <= 'F')))
            return false;
    for (size_t j = 0; j < len / 2; j++) {
        char s[3] = {hex[2 * j], hex[2 * j + 1], 0};
        data[a + j] = (unsigned char)strtoul(s, NULL, 16);
    }
    return true;
}
#endif
