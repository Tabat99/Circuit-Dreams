/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Logic model persistence and legacy multiplexer conversion. */
#include "record_scan.h"
/* Shared LG1 snapshot records. Caller validates complete model via configure. */
#ifndef CD_MODEL_IO_H
#define CD_MODEL_IO_H
#include <stdio.h>
#include <string.h>
/* Convert legacy multiplexer parameters to the expanded pin layout. */
static inline void lm_expand_mux(cd_logic_model *m) {
    cd_logic_model old = *m;
    for (unsigned p = 0; p < 10; p++) {
        unsigned source = p < 8 ? p % 2 : p - 6;
        m->tplh_ns[p] = old.tplh_ns[source];
        m->tphl_ns[p] = old.tphl_ns[source];
        m->tplh_max_ns[p] = old.tplh_max_ns[source];
        m->tphl_max_ns[p] = old.tphl_max_ns[source];
    }
}
/* Write the logic model. */
static bool lm_write(FILE *f, unsigned n, const cd_logic_model *m) {
    bool ok = fprintf(f, "logic-device %u %s %s %s %s %.17g %.17g %.17g %.17g\n", n, m->id, m->part,
                      m->manufacturer, m->revision, m->vmin, m->vmax, m->vil, m->vih) > 0;
    ok &= fprintf(f, "logic-latch %u %.17g %.17g %.17g %.17g\n", n, m->latch_setup_ns,
                  m->latch_hold_ns, m->latch_pulse_ns, m->latch_disable_ns) > 0;
    if(m->serial_stage_setup_ns>0 || m->serial_clear_pulse_ns>0 || m->serial_recovery_ns>0)
        ok &= fprintf(f,"logic-serial %u %.17g %.17g %.17g\n",n,m->serial_stage_setup_ns,m->serial_clear_pulse_ns,m->serial_recovery_ns)>0;
    for(unsigned p=0;p<2;p++)for(unsigned q=0;q<3;q++)
        if(m->encoder_ns[p][q]>=0 || m->encoder_max_ns[p][q]>=0)
            ok &= fprintf(f,"logic-encoder %u %u %u %.17g %.17g\n",n,p,q,m->encoder_ns[p][q],m->encoder_max_ns[p][q])>0;
    if(m->analogue_unbuffered)ok &= fprintf(f,"logic-unbuffered %u 1\n",n)>0;
    if (m->schmitt_trigger)
        ok &= fprintf(f, "logic-schmitt %u 1\n", n) > 0;
    ok &= fprintf(f, "logic-relative %u %u\n", n, m->thresholds_relative) > 0;
    ok &= fprintf(f, "logic-nominal %u %.17g\n", n, m->vnom) > 0;
    if (m->counter_rco_ns[0] >= 0 || m->counter_rco_ns[1] >= 0 || m->counter_rco_max_ns[0] >= 0 ||
        m->counter_rco_max_ns[1] >= 0 || m->counter_setup_ns > 0 || m->counter_hold_ns > 0 ||
        m->counter_pulse_ns > 0 || m->counter_clear_pulse_ns > 0 || m->counter_recovery_ns > 0 ||
        m->counter_bcd || m->counter_sync_clear)
        ok &=
            fprintf(
                f, "logic-counter %u %u %u %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g\n",
                n, m->counter_bcd, m->counter_sync_clear, m->counter_setup_ns, m->counter_hold_ns,
                m->counter_pulse_ns, m->counter_clear_pulse_ns, m->counter_recovery_ns,
                m->counter_rco_ns[0], m->counter_rco_ns[1], m->counter_rco_max_ns[0],
                m->counter_rco_max_ns[1]) > 0;
    if (m->counter_load_recovery_ns > 0 || m->counter_borrow_ns[0] >= 0 ||
        m->counter_borrow_ns[1] >= 0 || m->counter_borrow_max_ns[0] >= 0 ||
        m->counter_borrow_max_ns[1] >= 0)
        ok &= fprintf(f, "logic-updown %u %.17g %.17g %.17g %.17g %.17g\n", n,
                      m->counter_load_recovery_ns, m->counter_borrow_ns[0], m->counter_borrow_ns[1],
                      m->counter_borrow_max_ns[0], m->counter_borrow_max_ns[1]) > 0;
    if (m->open_collector || m->q_pullup_ohms > 0)
        ok &=
            fprintf(f, "logic-topology %u %u %.17g\n", n, m->open_collector, m->q_pullup_ohms) > 0;
    bool have_magnitude = false;
    for (unsigned word = 0; word < 2; word++)
        for (unsigned edge = 0; edge < 2; edge++)
            have_magnitude |=
                m->magnitude_ns[word][edge] >= 0 || m->magnitude_max_ns[word][edge] >= 0;
    if (have_magnitude)
        ok &= fprintf(f, "logic-magnitude %u %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g\n", n,
                      m->magnitude_ns[0][0], m->magnitude_ns[0][1], m->magnitude_max_ns[0][0],
                      m->magnitude_max_ns[0][1], m->magnitude_ns[1][0], m->magnitude_ns[1][1],
                      m->magnitude_max_ns[1][0], m->magnitude_max_ns[1][1]) > 0;
    if(m->disable_ns[0][0]>=0||m->disable_ns[1][0]>=0)
        ok &= fprintf(f,"logic-disable %u %.17g %.17g %.17g %.17g\n",n,m->disable_ns[0][0],m->disable_ns[0][1],m->disable_ns[1][0],m->disable_ns[1][1])>0;
    bool have_compare = false;
    for (unsigned k = 0; k < 4; k++)
        have_compare |= m->compare_typ_ns[k] >= 0 || m->compare_max_ns[k] >= 0;
    if (have_compare)
        ok &= fprintf(f, "logic-compare %u %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g\n", n,
                      m->compare_typ_ns[0], m->compare_max_ns[0], m->compare_typ_ns[1],
                      m->compare_max_ns[1], m->compare_typ_ns[2], m->compare_max_ns[2],
                      m->compare_typ_ns[3], m->compare_max_ns[3]) > 0;
    for (unsigned k = 0; k < CD_LOGIC_INPUTS; k++)
        ok &= fprintf(f, "logic-path %u %u %.17g %.17g %.17g %.17g\n", n, k, m->tplh_ns[k],
                      m->tphl_ns[k], m->tplh_max_ns[k], m->tphl_max_ns[k]) > 0;
    return ok;
}
/* Read the logic model into caller-provided storage. */
static bool lm_read(cd_logic_model *m, const char *line) {
    unsigned n, k;
    char tail;
    if(!strncmp(line,"logic-disable ",14))return cd_record_scan(line,"logic-disable %u %lf %lf %lf %lf %c",&n,&m->disable_ns[0][0],&m->disable_ns[0][1],&m->disable_ns[1][0],&m->disable_ns[1][1],&tail)==5;
    if(!strncmp(line,"logic-unbuffered ",17)) {
        unsigned enabled;
        if(cd_record_scan(line,"logic-unbuffered %u %u %c",&n,&enabled,&tail)!=2||enabled>1)return false;
        m->analogue_unbuffered=enabled!=0;return true;
    }
    if (!strncmp(line, "logic-schmitt ", 14)) {
        unsigned enabled;
        if (cd_record_scan(line, "logic-schmitt %u %u %c", &n, &enabled, &tail) != 2 || enabled > 1)
            return false;
        m->schmitt_trigger = enabled != 0;
        return true;
    }
    if(!strncmp(line,"logic-encoder ",14)) {
        unsigned a,b;double t,v;
        if(cd_record_scan(line,"logic-encoder %u %u %u %lf %lf %c",&n,&a,&b,&t,&v,&tail)!=5 || a>=2 || b>=3)return false;
        m->encoder_ns[a][b]=t;m->encoder_max_ns[a][b]=v;return true;
    }
    if(!strncmp(line,"logic-serial ",13))return cd_record_scan(line,"logic-serial %u %lf %lf %lf %c",&n,&m->serial_stage_setup_ns,&m->serial_clear_pulse_ns,&m->serial_recovery_ns,&tail)==4;
    if (!strncmp(line, "logic-topology ", 15)) {
        char oc[4];
        if (cd_record_scan(line, "logic-topology %u %3s %lf %c", &n, oc, &m->q_pullup_ohms, &tail) != 3 ||
            (strcmp(oc, "0") && strcmp(oc, "1")))
            return false;
        m->open_collector = oc[0] == '1';
        return true;
    }
    if (!strncmp(line, "logic-updown ", 13))
        return cd_record_scan(line, "logic-updown %u %lf %lf %lf %lf %lf %c", &n,
                      &m->counter_load_recovery_ns, &m->counter_borrow_ns[0],
                      &m->counter_borrow_ns[1], &m->counter_borrow_max_ns[0],
                      &m->counter_borrow_max_ns[1], &tail) == 6;
    if (!strncmp(line, "logic-magnitude ", 16))
        return cd_record_scan(line, "logic-magnitude %u %lf %lf %lf %lf %lf %lf %lf %lf %c", &n,
                      &m->magnitude_ns[0][0], &m->magnitude_ns[0][1], &m->magnitude_max_ns[0][0],
                      &m->magnitude_max_ns[0][1], &m->magnitude_ns[1][0], &m->magnitude_ns[1][1],
                      &m->magnitude_max_ns[1][0], &m->magnitude_max_ns[1][1], &tail) == 9;
    if (!strncmp(line, "logic-counter ", 14)) {
        unsigned bcd, sync;
        if (cd_record_scan(line, "logic-counter %u %u %u %lf %lf %lf %lf %lf %lf %lf %lf %lf %c", &n, &bcd,
                   &sync, &m->counter_setup_ns, &m->counter_hold_ns, &m->counter_pulse_ns,
                   &m->counter_clear_pulse_ns, &m->counter_recovery_ns, &m->counter_rco_ns[0],
                   &m->counter_rco_ns[1], &m->counter_rco_max_ns[0], &m->counter_rco_max_ns[1],
                   &tail) != 12 ||
            bcd > 1 || sync > 1)
            return false;
        m->counter_bcd = bcd != 0;
        m->counter_sync_clear = sync != 0;
        return true;
    }
    if (!strncmp(line, "logic-compare ", 14))
        return cd_record_scan(line, "logic-compare %u %lf %lf %lf %lf %lf %lf %lf %lf %c", &n,
                      &m->compare_typ_ns[0], &m->compare_max_ns[0], &m->compare_typ_ns[1],
                      &m->compare_max_ns[1], &m->compare_typ_ns[2], &m->compare_max_ns[2],
                      &m->compare_typ_ns[3], &m->compare_max_ns[3], &tail) == 9;
    if (!strncmp(line, "logic-device ", 13)) {
        memset(m->id, 0, sizeof m->id);
        memset(m->part, 0, sizeof m->part);
        memset(m->manufacturer, 0, sizeof m->manufacturer);
        memset(m->revision, 0, sizeof m->revision);
        return cd_record_scan(line, "logic-device %u %47s %47s %47s %31s %lf %lf %lf %lf %c", &n, m->id,
                      m->part, m->manufacturer, m->revision, &m->vmin, &m->vmax, &m->vil, &m->vih,
                      &tail) == 9;
    }
    if (!strncmp(line, "logic-relative ", 15)) {
        unsigned relative;
        if (cd_record_scan(line, "logic-relative %u %u %c", &n, &relative, &tail) != 2 || relative > 1)
            return false;
        m->thresholds_relative = relative != 0;
        return true;
    }
    if (!strncmp(line, "logic-latch ", 12))
        return cd_record_scan(line, "logic-latch %u %lf %lf %lf %lf %c", &n, &m->latch_setup_ns,
                      &m->latch_hold_ns, &m->latch_pulse_ns, &m->latch_disable_ns, &tail) == 5;
    double a, b, am, bm;
    if (cd_record_scan(line, "logic-path %u %u %lf %lf %lf %lf %c", &n, &k, &a, &b, &am, &bm, &tail) != 6 ||
        k >= CD_LOGIC_INPUTS)
        return false;
    m->tplh_ns[k] = a;
    m->tphl_ns[k] = b;
    m->tplh_max_ns[k] = am;
    m->tphl_max_ns[k] = bm;
    return true;
}
#endif
