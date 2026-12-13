/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Loader and lookup tables for editor component models and defaults. */
#include "defaults.h"
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../include/parallel_model.h"
#include "../include/lm319_model.h"
#include "../include/ls_device_model.h"
typedef struct {
    unsigned count;
    EdModel model[ED_MAX_MODELS];
} Catalog;
static Catalog catalog;
static bool initialized;
/* Identify capacitor types supported by the defaults loader. */
static bool capacitor(cd_type t) { return t == CD_CAPACITOR || t == CD_CAPACITOR_POL; }
/* Identify components that use passive-value defaults. */
static bool passive(cd_type t) {
    return t == CD_INDUCTOR || t == CD_BATTERY || t == CD_CRYSTAL || cd_dip_positions(t) ||
           cd_is_resistor(t) || capacitor(t) || t == CD_SWITCH || t == CD_SWITCH2 ||
           t == CD_SWITCH3 || t == CD_SPDT || cd_is_push_button(t) || t == CD_VOLTMETER || t == CD_AMMETER;
}
/* Restore the initial defaults state. */
void ed_defaults_reset(void) {
    memset(&catalog, 0, sizeof catalog);
    initialized = true;
    const double vf[] = {1.8, 2.2, 1.8, 3, 2.8, 2.8, 1.8, 2.8};
    for (int type = 0; type < CD_TYPES; type++) {
        if (!ed_available((cd_type)type))
            continue;
        EdModel *m = &catalog.model[catalog.count++];
        m->type = (cd_type)type;
        cd_logic_generic(&m->logic);
        if(cd_is_parallel(type))pm_model(type,&m->logic);
        ls_device_model(type,&m->logic);
        if(type==CD_LM319)lm319_model(&m->logic);
        lt_default(&m->timer);
        em_default(&m->eeprom);
        m->crystal=cd_crystal_default(32768);
        m->crystal_min = 10e-12;
        m->crystal_max = 16e-12;
        if (type == CD_MCP7940N) {
            strcpy(m->eeprom.part, "MCP7940N");
            m->eeprom.vmin = 1.8;
        }
        lf_default(&m->ff);
        lb_default(&m->transistor, type == CD_BC547);
        if (cd_is_pnp(type))
            lb_pnp_default(&m->transistor, type == CD_BC557 ? 1 : type == CD_2N3906 ? 2 : 0);
        ld_generic(&m->diode, type == CD_SCHOTTKY, type == CD_ZENER);
        if (type == CD_1N4148)
            ld_4148(&m->diode);
        if (type == CD_RECTIFIER) {
            m->diode.imax = 1;
            m->diode.vr = 1000;
            m->diode.pmax = -1;
        }
        strcpy(m->name, "generic");
        m->inputs = ed_inputs(m->type);
        m->increment_control = cd_is_resistor(type) || capacitor(m->type) || type == CD_INDUCTOR;
        m->value = type == CD_INDUCTOR               ? .01
                   : type == CD_BATTERY              ? 3
                   : type == CD_CRYSTAL              ? 32768
                   : cd_dip_positions((cd_type)type) ? 0
                   : cd_is_resistor(type)            ? 10000
                   : capacitor(m->type)              ? 100e-9
                   : (type == CD_LED2 || type == CD_LED8 || cd_is_display7(type)) ? 0
                                                     : 1;
        memcpy(m->led_vf, vf, sizeof vf);
        m->supply = 5;
        m->pot_position = .5;
        m->led_max = .010;
        m->led_rs = 20;
    }
}
/* Initialise the model registry before its first use. */
static void ensure(void) {
    if (!initialized)
        ed_defaults_reset();
}
/* Return the indexed model for the given component type. */
const EdModel *ed_model_at(cd_type type, unsigned index) {
    ensure();
    for (unsigned i = 0; i < catalog.count; i++)
        if (catalog.model[i].type == type && index-- == 0)
            return &catalog.model[i];
    return NULL;
}
/* Count the available defaults for the requested component type. */
unsigned ed_model_count(cd_type type) {
    ensure();
    unsigned count = 0;
    for (unsigned i = 0; i < catalog.count; i++)
        count += catalog.model[i].type == type;
    return count;
}
/* Find the matching model. */
const EdModel *ed_model_find(cd_type type, const char *name) {
    ensure();
    for (unsigned i = 0; i < catalog.count; i++)
        if (catalog.model[i].type == type && !strcmp(catalog.model[i].name, name))
            return &catalog.model[i];
    return NULL;
}
/* Check whether the increment is supported. */
bool ed_increment_supported(cd_type type) {
    const EdModel *generic = ed_model_find(type, "generic");
    return (cd_is_resistor(type) || capacitor(type) || type == CD_INDUCTOR) && generic &&
           generic->increment_control;
}
/* Validate and apply model settings. */
void ed_model_apply(EdNode *n, const EdModel *m, bool keep_colour) {
    if (!n || !m || n->type != m->type)
        return;
    unsigned colour = keep_colour && n->type == CD_LED2 ? (unsigned)n->rate % 8 : m->colour;
    n->meter_mode=0;n->meter_span=.1;
    n->ac_rms=false;
    n->ac=cd_ac_default();n->transformer=cd_transformer_default();
    n->inputs = m->inputs;
    n->pot_position = m->pot_position;
    n->initial = cd_is_push_button(n->type) ? false : m->initial;
    memset(&n->logic, 0, sizeof n->logic);
    if (cd_is_logic(n->type)) {
        n->logic = m->logic;
        memset(n->logic.id, 0, sizeof n->logic.id);
        snprintf(n->logic.id, sizeof n->logic.id, "%s", m->name);
    }
    memset(&n->transistor, 0, sizeof n->transistor);
    if (cd_is_transistor(n->type))
        n->transistor = m->transistor;
    memset(&n->ff, 0, sizeof n->ff);
    if (cd_is_flipflop(n->type))
        n->ff = m->ff;
    memset(&n->eeprom, 0, sizeof n->eeprom);
    if (n->type == CD_EEPROM1026 || n->type == CD_MCP7940N)
        n->eeprom = m->eeprom;
    n->crystal_min = n->type == CD_CRYSTAL ? m->crystal_min : 0;
    n->crystal_max = n->type == CD_CRYSTAL ? m->crystal_max : 0;
    memset(&n->timer, 0, sizeof n->timer);
    if (n->type == CD_NE555)
        n->timer = m->timer;
    n->supply = n->type == CD_CLOCK && m->inputs == 3 ? 5 : m->supply;
    n->rate = n->type == CD_LED2 ? colour : m->value;
    n->crystal=m->crystal;
    if (cd_is_resistor(n->type) || capacitor(n->type) || n->type == CD_INDUCTOR)
        n->increment_unit = ed_value_unit(n->type, n->rate);
    memset(n->model, 0, sizeof n->model);
    snprintf(n->model, sizeof n->model, "%s", m->name);
    n->led_vf = m->led_vf[colour];
    n->led_max = m->led_max;
    n->led_rs = m->led_rs;
    memset(&n->diode, 0, sizeof n->diode);
    if (cd_is_diode(n->type)) {
        n->diode = m->diode;
        memset(n->diode.id, 0, sizeof n->diode.id);
        snprintf(n->diode.id, sizeof n->diode.id, "%s", m->name);
    }
}
/* Trim leading and trailing whitespace from a configuration field. */
static char *trim(char *s) {
    while (isspace((unsigned char)*s))
        s++;
    char *end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1]))
        *--end = 0;
    return s;
}
/* Parse a finite numeric value from the model configuration. */
static bool number(const char *s, double *v) {
    char *end;
    errno = 0;
    *v = strtod(s, &end);
    return end != s && !*trim(end) && !errno && isfinite(*v);
}
/* Check the syntax of a component model name. */
static bool name_ok(const char *s) {
    if (!*s || strlen(s) >= ED_MODEL_NAME)
        return false;
    for (; *s; s++)
        if (!isalnum((unsigned char)*s) && *s != '_' && *s != '-')
            return false;
    return true;
}
static const char *colour_keys[] = {"red_vf",        "green_vf", "yellow_vf", "ultra_violet_vf",
                                    "warm_white_vf", "white_vf", "orange_vf", "blue_vf"};
/* Apply one configuration key and value to a component model. */
static bool property(EdModel *m, const char *key, char *value, char *reason, size_t cap) {
    if (!strcmp(key, "increment_control")) {
        double enabled;
        if ((!cd_is_resistor(m->type) && !capacitor(m->type) && m->type != CD_INDUCTOR) ||
            strcmp(m->name, "generic")) {
            snprintf(reason, cap,
                     "increment_control belongs to the resistor/capacitor TYPE.generic section");
            return false;
        }
        if (!number(value, &enabled) || (enabled != 0 && enabled != 1)) {
            snprintf(reason, cap, "increment_control must be 0 or 1");
            return false;
        }
        m->increment_control = enabled != 0;
        return true;
    }
    if (cd_is_transistor(m->type))
        return lb_set(&m->transistor, key, value);
    if (cd_is_flipflop(m->type) && lf_set(&m->ff, key, value))
        return true;
    if(m->type==CD_CRYSTAL){
        const char*keys[]={"rm_ohms","cm_ff","c0_pf","cl_pf"};
        double*fields[]={&m->crystal.rm,&m->crystal.cm,&m->crystal.c0,&m->crystal.cl};
        for(unsigned k=0;k<4;k++)if(!strcmp(key,keys[k])){double v;if(!number(value,&v)||v<0)return false;*fields[k]=v*(k==1?1e-15:k>=2?1e-12:1);return true;}
    }
    if (m->type == CD_CRYSTAL &&
        (!strcmp(key, "capacitor_min_pf") || !strcmp(key, "capacitor_max_pf"))) {
        double pf;
        if (!number(value, &pf) || pf <= 0 || pf > 1e6)
            return false;
        if (!strcmp(key, "capacitor_min_pf"))
            m->crystal_min = pf * 1e-12;
        else
            m->crystal_max = pf * 1e-12;
        return true;
    }
    if (m->type == CD_EEPROM1026 || m->type == CD_MCP7940N)
        return em_set(&m->eeprom, key, value);
    if (m->type == CD_NE555)
        return lt_set(&m->timer, key, value);
    if (cd_is_diode(m->type))
        return ld_set(&m->diode, key, value);
    double n;
    if (cd_is_logic(m->type)) {
        if (!strcmp(key, "thresholds_relative")) {
            if (!number(value, &n) || (n != 0 && n != 1))
                return false;
            m->logic.thresholds_relative = n != 0;
            return true;
        }
        char *field = NULL;
        size_t size = 0;
        if (!strcmp(key, "part")) {
            field = m->logic.part;
            size = sizeof m->logic.part;
        }
        if (!strcmp(key, "manufacturer")) {
            field = m->logic.manufacturer;
            size = sizeof m->logic.manufacturer;
        }
        if (!strcmp(key, "revision")) {
            field = m->logic.revision;
            size = sizeof m->logic.revision;
        }
        if (field) {
            m->logic_seen |= !strcmp(key, "part") ? 1u : !strcmp(key, "manufacturer") ? 2u : 4u;
            if (!*value || strlen(value) >= size)
                return false;
            memset(field, 0, size);
            snprintf(field, size, "%s", value);
            return true;
        }
        if (!strcmp(key, "vcc_nominal")) {
            if (!number(value, &n))
                return false;
            m->logic.vnom = n;
            m->logic_seen |= 128;
            return true;
        }
        if (!strcmp(key, "vcc_min") || !strcmp(key, "vcc_max") || !strcmp(key, "vil_max") ||
            !strcmp(key, "vih_min")) {
            if (!number(value, &n))
                return false;
            m->logic_seen |= !strcmp(key, "vcc_min")   ? 8u
                             : !strcmp(key, "vcc_max") ? 16u
                             : !strcmp(key, "vil_max") ? 32u
                                                       : 64u;
            if (!strcmp(key, "vcc_min"))
                m->logic.vmin = n;
            if (!strcmp(key, "vcc_max"))
                m->logic.vmax = n;
            if (!strcmp(key, "vil_max"))
                m->logic.vil = n;
            if (!strcmp(key, "vih_min"))
                m->logic.vih = n;
            return true;
        }
        if(m->type==CD_ADDER283) {
            const char *keys[]={"data_carry_rise_ns","cin_carry_rise_ns","data_carry_fall_ns","cin_carry_fall_ns"};
            for(unsigned k=0;k<4;k++)if(!strcmp(key,keys[k])){if(!number(value,&n)||n<0||n>1e9)return false;m->logic.compare_typ_ns[k]=n;return true;}
        }
        if(m->type==CD_ENCODER148) {
            const char *names[]={"DATA_CODE","DATA_GS","DATA_EO","EI_CODE","EI_GS","EI_EO"};
            for(unsigned k=0;k<6;k++) {
                char keyname[48];snprintf(keyname,sizeof keyname,"%s_typ_ns",names[k]);bool typ=!strcmp(key,keyname);
                snprintf(keyname,sizeof keyname,"%s_max_ns",names[k]);
                if(typ || !strcmp(key,keyname)) {if(!number(value,&n)||n<0||n>1e9)return false;
                    if(typ)m->logic.encoder_ns[k/3][k%3]=n;else m->logic.encoder_max_ns[k/3][k%3]=n;return true;}
            }
        }
        const char *disable_keys[]={"disable_low_ns","disable_low_max_ns","disable_high_ns","disable_high_max_ns"};
        for(unsigned k=0;k<4;k++)if(!strcmp(key,disable_keys[k])){if(!number(value,&n)||n<0||n>1e9)return false;m->logic.disable_ns[k/2][k%2]=n;return true;}
        const char *serial_keys[]={"stage_setup_ns","clear_pulse_ns","recovery_ns"};
        double *serial_fields[]={&m->logic.serial_stage_setup_ns,&m->logic.serial_clear_pulse_ns,&m->logic.serial_recovery_ns};
        for(unsigned k=0;k<3;k++)if(!strcmp(key,serial_keys[k])) {
            if(!number(value,&n) || n<0 || n>1e9)return false;
            *serial_fields[k]=n;return true;
        }
        const char *latch_keys[] = {"setup_ns", "hold_ns", "le_pulse_ns", "disable_ns"};
        double *latch_fields[] = {&m->logic.latch_setup_ns, &m->logic.latch_hold_ns,
                                  &m->logic.latch_pulse_ns, &m->logic.latch_disable_ns};
        for (unsigned k = 0; k < 4; k++)
            if (!strcmp(key, latch_keys[k])) {
                if (!cd_is_logic(m->type) || !number(value, &n) || n < 0 || n > 1e9)
                    return false;
                *latch_fields[k] = n;
                return true;
            }
        if (m->type == CD_COUNTER16X || m->type == CD_COUNTER19X) {
            if (!strcmp(key,"bcd") || !strcmp(key,"sync_clear")) {
                if (!number(value,&n) || (n!=0&&n!=1)) return false;
                if (!strcmp(key,"bcd"))m->logic.counter_bcd=n!=0; else m->logic.counter_sync_clear=n!=0;
                return true;
            }
            const char *keys[]={"counter_setup_ns","counter_hold_ns","clock_pulse_ns","clear_pulse_ns","clear_recovery_ns",
                                "rco_tplh_ns","rco_tphl_ns","rco_tplh_max_ns","rco_tphl_max_ns"};
            double *fields[]={&m->logic.counter_setup_ns,&m->logic.counter_hold_ns,&m->logic.counter_pulse_ns,
                              &m->logic.counter_clear_pulse_ns,&m->logic.counter_recovery_ns,
                              &m->logic.counter_rco_ns[0],&m->logic.counter_rco_ns[1],
                              &m->logic.counter_rco_max_ns[0],&m->logic.counter_rco_max_ns[1]};
            for(unsigned k=0;k<9;k++)if(!strcmp(key,keys[k])) {
                if(!number(value,&n)||n<0||n>1e9) return false;
                *fields[k]=n;
                return true;
            }
        }
        if(m->type==CD_COUNTER19X) {
            const char *keys[]={"load_recovery_ns","borrow_tplh_ns","borrow_tphl_ns","borrow_tplh_max_ns","borrow_tphl_max_ns"};
            double *fields[]={&m->logic.counter_load_recovery_ns,&m->logic.counter_borrow_ns[0],&m->logic.counter_borrow_ns[1],&m->logic.counter_borrow_max_ns[0],&m->logic.counter_borrow_max_ns[1]};
            for(unsigned k=0;k<5;k++)if(!strcmp(key,keys[k])) {
                if(!number(value,&n)||n<0||n>1e9)return false;
                *fields[k]=n;return true;
            }
        }
        if(m->type==CD_COMPARATOR684 || m->type==CD_COMPARATOR686) {
            if(!strcmp(key,"open_collector")) {
                if(!number(value,&n)||(n!=0&&n!=1))return false;
                m->logic.open_collector=n!=0;return true;
            }
            if(!strcmp(key,"q_pullup_ohms")) {
                if(!number(value,&n)||n<0||n>1e12)return false;
                m->logic.q_pullup_ohms=n;return true;
            }
        }
        if(m->type==CD_COMPARATOR684 || m->type==CD_COMPARATOR686) {
            const char *suffix[]={"tplh_typ_ns","tphl_typ_ns","tplh_max_ns","tphl_max_ns"};
            for(unsigned word=0;word<2;word++) for(unsigned k=0;k<4;k++) {
                char field[48];snprintf(field,sizeof field,"%c_GT_%s",word?'Q':'P',suffix[k]);
                if(!strcmp(key,field)) {
                    if(!number(value,&n)||n<0||n>1e9)return false;
                    if(k<2)m->logic.magnitude_ns[word][k]=n;
                    else m->logic.magnitude_max_ns[word][k-2]=n;
                    return true;
                }
            }
        }
        const char *compare_groups[] = {"data_magnitude", "data_equal", "cascade_magnitude", "cascade_equal"};
        if (m->type == CD_COMPARATOR85) for (unsigned k=0;k<4;k++) {
            char field[64];
            snprintf(field,sizeof field,"%s_typ_ns",compare_groups[k]);
            bool typical = !strcmp(key,field);
            snprintf(field,sizeof field,"%s_max_ns",compare_groups[k]);
            if (typical || !strcmp(key,field)) {
                if (!number(value,&n) || n < 0 || n > 1e9) return false;
                if (typical) m->logic.compare_typ_ns[k] = n;
                else m->logic.compare_max_ns[k] = n;
                return true;
            }
        }
        unsigned first = 0, last = CD_LOGIC_INPUTS;
        const char *timing = key;
        const char *decoder_paths[] = {"A_Y_", "B_Y_", "C_Y_", "G2A_Y_", "G2B_Y_", "G1_Y_"};
        if (m->type == CD_DECODER138) {
            for (unsigned k = 0; k < 6; k++) {
                size_t len = strlen(decoder_paths[k]);
                if (!strncmp(key, decoder_paths[k], len)) {
                    first = k; last = k + 1; timing = key + len; break;
                }
            }
        }
        unsigned index; int consumed = 0;
        if (timing == key && sscanf(key, "I%u_Y_%n", &index, &consumed) == 1 && consumed > 0) {
            if (index >= CD_LOGIC_INPUTS) return false;
            first = index; last = first + 1; timing = key + consumed;
        } else if (timing == key && key[0] >= 'A' && key[0] <= 'Z' && !strncmp(key + 1, "_Y_", 3)) {
            first = (unsigned)(key[0] - 'A');
            if (first >= CD_LOGIC_INPUTS) return false;
            last = first + 1; timing = key + 4;
        }
        if (!strcmp(timing, "tplh_typ_ns") || !strcmp(timing, "tphl_typ_ns") ||
            !strcmp(timing, "tplh_max_ns") || !strcmp(timing, "tphl_max_ns")) {
            if (!number(value, &n))
                return false;
            for (unsigned k = first; k < last; k++) {
                if (!strcmp(timing, "tplh_typ_ns")) {
                    m->rise_seen |= 1u << k;
                    m->logic.tplh_ns[k] = n;
                }
                if (!strcmp(timing, "tphl_typ_ns")) {
                    m->fall_seen |= 1u << k;
                    m->logic.tphl_ns[k] = n;
                }
                if (!strcmp(timing, "tplh_max_ns"))
                    m->logic.tplh_max_ns[k] = n;
                if (!strcmp(timing, "tphl_max_ns"))
                    m->logic.tphl_max_ns[k] = n;
            }
            return true;
        }
    }
    if (!strcmp(key, "value")) {
        if (m->type == CD_INDUCTOR || m->type == CD_CLOCK || cd_is_resistor(m->type) ||
            capacitor(m->type)) {
            if (!ed_parse_value(m->type, value, &n))
                return false;
        } else if (!number(value, &n))
            return false;
        m->value = n;
        return true;
    }
    if (!number(value, &n))
        return false;
    if (!strcmp(key,"wiper_percent")) {
        if(m->type!=CD_POTENTIOMETER || n<0 || n>100)return false;
        m->pot_position=n/100;return true;
    }
    if (!strcmp(key, "output_voltage")) {
        if (m->type != CD_CLOCK || n < -20 || n > 20)
            return false;
        m->supply = n;
        return true;
    }
    if (!strcmp(key, "voltage")) {
        if (m->type != CD_PWR || n < -20 || n > 20)
            return false;
        m->supply = n;
        return true;
    }
    if (!strcmp(key, "inputs")) {
        if (cd_is_logic(m->type)) {
            unsigned fixed = cd_type_signal_inputs(m->type);
            if (n != floor(n) || n < fixed || n > CD_LOGIC_INPUTS ||
                (!ed_variable(m->type) && n != fixed))
                return false;
            m->inputs = (unsigned)n + 2;
            return true;
        }
        if (n != floor(n) || n < 1 || n > CD_MAX_INPUTS || (!ed_variable(m->type) && n != ed_inputs(m->type)) ||
            (ed_variable(m->type) && n < 2))
            return false;
        m->inputs = (unsigned)n;
        return true;
    }
    if (!strcmp(key, "initial")) {
        if (n != 0 && n != 1)
            return false;
        m->initial = n != 0;
        return true;
    }
    if (m->type != CD_LED2 && m->type != CD_LED8 && !cd_is_display7(m->type))
        return false;
    if (!strcmp(key, "colour")) {
        if (n < 0 || n > 7 || n != floor(n))
            return false;
        m->colour = (unsigned)n;
        return true;
    }
    if (!strcmp(key, "max_current_ma")) {
        if (n <= 0 || n > 10000)
            return false;
        m->led_max = n / 1000;
        return true;
    }
    if (!strcmp(key, "series_resistance_ohms")) {
        if (n <= 0 || n > 1e9)
            return false;
        m->led_rs = n;
        return true;
    }
    if (!strcmp(key, "forward_voltage")) {
        if (n <= 0 || n > 1000)
            return false;
        for (unsigned i = 0; i < 8; i++)
            m->led_vf[i] = n;
        return true;
    }
    for (unsigned i = 0; i < 8; i++)
        if (!strcmp(key, colour_keys[i])) {
            if (n <= 0 || n > 1000)
                return false;
            m->led_vf[i] = n;
            return true;
        }
    return false;
}
/* Read the file into caller-provided storage. */
static bool read_file(const char *path, unsigned family, char *message, size_t cap) {
    FILE *f = fopen(path, "r");
    if (!f) {
        if (family >= 3)
            return true; /* Older config directories retain the built-in timer. */
        snprintf(message, cap, "Defaults: cannot read %s; using built-ins", path);
        return false;
    }
    Catalog before = catalog;
    EdModel *current = NULL;
    char line[512], reason[160] = "invalid section, key or value";
    unsigned lineno = 0;
    bool ok = true;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        if (!strchr(line, '\n') && !feof(f)) {
            ok = false;
            break;
        }
        char *comment = strpbrk(line, "#;");
        if (comment)
            *comment = 0;
        char *s = trim(line);
        if (!*s)
            continue;
        if (*s == '[') {
            char *end = strchr(s, ']');
            if (!end || *trim(end + 1)) {
                ok = false;
                break;
            }
            *end = 0;
            char *dot = strchr(s + 1, '.');
            if (!dot) {
                ok = false;
                break;
            }
            *dot = 0;
            char *type_name = trim(s + 1), *name = trim(dot + 1);
            int t = !strcmp(type_name, "LED") ? CD_LED2 : cd_type_parse(type_name);
            if (t < 0 || !name_ok(name) || (family == 0 && !passive((cd_type)t)) ||
                (family == 1 && (passive((cd_type)t) || t == CD_LED2 || t == CD_LED8 || cd_is_display7(t) || cd_is_diode((cd_type)t))) ||
                (family == 2 && t != CD_LED2 && t != CD_LED8 && !cd_is_display7(t) && !cd_is_diode((cd_type)t)) ||
                (family == 3 && t != CD_NE555) || (family != 3 && t == CD_NE555) ||
                (family == 4 && !cd_is_transistor((cd_type)t)) ||
                (family != 4 && cd_is_transistor((cd_type)t)) ||
                (family == 5 && t != CD_EEPROM1026 && t != CD_MCP7940N) ||
                (family != 5 && (t == CD_EEPROM1026 || t == CD_MCP7940N))) {
                ok = false;
                break;
            }
            current = (EdModel *)ed_model_find((cd_type)t, name);
            if (!current) {
                if (catalog.count == ED_MAX_MODELS) {
                    ok = false;
                    break;
                }
                current = &catalog.model[catalog.count++];
                *current = *ed_model_find((cd_type)t, "generic");
                snprintf(current->name, sizeof current->name, "%s", name);
                current->logic_seen = current->rise_seen = current->fall_seen = 0;
                for (unsigned k = 0; k < CD_LOGIC_INPUTS; k++)
                    current->logic.tplh_max_ns[k] = current->logic.tphl_max_ns[k] = -1;
            }
        } else {
            char *equal = strchr(s, '=');
            if (!current || !equal) {
                ok = false;
                break;
            }
            *equal = 0;
            if (!property(current, trim(s), trim(equal + 1), reason, sizeof reason)) {
                ok = false;
                break;
            }
        }
    }
    if (ferror(f))
        ok = false;
    fclose(f);
    if (ok) {
        cd_circuit *check = cd_create();
        if (!check)
            ok = false;
        else {
            for (unsigned k = 0; k < catalog.count; k++) {
                if (catalog.model[k].type == CD_BATTERY &&
                    (catalog.model[k].value < 1 || catalog.model[k].value > 9)) {
                    ok = false;
                    break;
                }
                if (catalog.model[k].type == CD_CRYSTAL &&
                    (catalog.model[k].value <= 0 || catalog.model[k].value > 1e9 ||
                     catalog.model[k].crystal_min > catalog.model[k].crystal_max || !cd_crystal_valid(&catalog.model[k].crystal))) {
                    ok = false;
                    break;
                }
                if (cd_is_transistor(catalog.model[k].type) &&
                    !lb_valid(&catalog.model[k].transistor)) {
                    ok = false;
                    break;
                }
                if (cd_is_flipflop(catalog.model[k].type) && !lf_valid(&catalog.model[k].ff)) {
                    ok = false;
                    break;
                }
                if ((catalog.model[k].type == CD_EEPROM1026 ||
                     catalog.model[k].type == CD_MCP7940N) &&
                    !em_valid(&catalog.model[k].eeprom)) {
                    ok = false;
                    break;
                }
                if (catalog.model[k].type == CD_NE555 && !lt_valid(&catalog.model[k].timer)) {
                    ok = false;
                    break;
                }
                if (cd_is_diode(catalog.model[k].type) &&
                    (!ld_valid(&catalog.model[k].diode) ||
                     ((catalog.model[k].type == CD_ZENER) != (catalog.model[k].diode.vz > 0)) ||
                     (strcmp(catalog.model[k].name, "generic") &&
                      (!strcmp(catalog.model[k].diode.manufacturer, "Generic") ||
                       !strcmp(catalog.model[k].diode.part, "Generic") ||
                       !strcmp(catalog.model[k].diode.url, "unspecified"))))) {
                    ok = false;
                    snprintf(reason, sizeof reason, "Invalid diode model");
                    break;
                }
            }
            for (unsigned k = 0; k < catalog.count && ok; k++)
                if (cd_is_logic(catalog.model[k].type)) {
                    EdModel *m = &catalog.model[k];
                    unsigned mask = (1u << (m->inputs - 2)) - 1;
                    if (strcmp(m->name, "generic") &&
                        ((m->logic_seen & 127) != 127 || (m->rise_seen & mask) != mask ||
                         (m->fall_seen & mask) != mask)) {
                        ok = false;
                        snprintf(reason, sizeof reason,
                                 "Named gate requires identity, revision, supply range, thresholds "
                                 "and typical delays for every path");
                        break;
                    }
                    if (!(m->logic_seen & 128) &&
                        (m->logic.vnom < m->logic.vmin || m->logic.vnom > m->logic.vmax))
                        m->logic.vnom = (m->logic.vmin + m->logic.vmax) / 2;
                    int id = cd_add(check, m->type, m->inputs, false, 1);
                    if (id < 0 || !cd_logic_configure(check, (unsigned)id, &m->logic)) {
                        ok = false;
                        snprintf(reason, sizeof reason,
                                 "Invalid logic model limits, identity or timing");
                        break;
                    }
                }
            cd_destroy(check);
        }
    }
    if (!ok) {
        catalog = before;
        snprintf(message, cap, "%s:%u: %s; file defaults restored", path, lineno, reason);
    }
    return ok;
}
/* Load the requested defaults. */
bool ed_defaults_load(const char *directory, char *message, size_t cap) {
    ed_defaults_reset();
    const char *files[] = {"defaults_passives.txt",    "defaults_logic.txt",
                           "defaults_diodes.txt",      "defaults_timers.txt",
                           "defaults_transistors.txt", "defaults_memory.txt"};
    bool ok = true;
    if (message && cap)
        *message = 0;
    for (unsigned i = 0; i < 6; i++) {
        char path[ED_PATH_MAX], error[ED_PATH_MAX + 192];
        int count = snprintf(path, sizeof path, "%s/%s", directory, files[i]);
        bool valid = count >= 0 && (size_t)count < sizeof path;
        if (!valid)
            snprintf(error, sizeof error, "Defaults directory path is too long");
        else
            valid = read_file(path, i, error, sizeof error);
        if (!valid) {
            if (ok && message && cap)
                snprintf(message, cap, "%s", error);
            ok = false;
        }
    }
    if (ok && message && cap)
        snprintf(message, cap, "Defaults loaded: %s (new components only)", directory);
    return ok;
}
