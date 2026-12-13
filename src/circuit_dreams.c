/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Simulator API implementation, stepping, and LG1 persistence. */
#include "record_scan.h"
#include "atomic_save.h"
#include "circuit_dreams.h"
#include "core.h"
#include <limits.h>
#include <float.h>
#include "electrical_state.h"
typedef struct CdAnalyser CdAnalyser;
struct cd_circuit {
    CdAnalyser *analyser;
    GrCircuit circuit;
    GrCircuitRuntime runtime;
    CdElectrical *electrical;
    bool ready;
    char error[192];
};
/* Save the failure message and return false. */
static bool fail(cd_circuit *c, const char *s) {
    if (c)
        snprintf(c->error, sizeof c->error, "%s", s);
    return false;
}
#include "logic_model.h"
#include "rails.h"
#include "vgm.h"
#include "audio_config.h"
#include "audio_io.h"
#include "parallel_config.h"
#include "../include/lm319_model.h"
#include "../include/ls_device_model.h"
/* Return the switch count of the specified DIP component. */
unsigned cd_dip_positions(cd_type t) {
    return t >= CD_DIP2 && t <= CD_DIP8 ? 2u << (t - CD_DIP2) : 0;
}
/* Set the simulated dip configuration. */
bool cd_dip_configure(cd_circuit *c, unsigned n, unsigned mask) {
    if (!c || n >= c->circuit.nodes)
        return fail(c, "Invalid DIP switch");
    unsigned count = cd_dip_positions((cd_type)c->circuit.node[n].type);
    if (!count || mask >= (1u << count))
        return fail(c, "Invalid DIP switch mask");
    c->electrical->parameter[n] = mask;
    c->electrical->settle_valid = false;
    return true;
}
/* Read the current DIP switch position bitmask. */
bool cd_dip_mask(const cd_circuit *c, unsigned n, unsigned *mask) {
    if (!c || !mask || n >= c->circuit.nodes || !cd_dip_positions((cd_type)c->circuit.node[n].type))
        return false;
    *mask = (unsigned)c->electrical->parameter[n];
    return true;
}
/* Return the element count of an isolated resistor network. */
unsigned cd_isolated_resistors(cd_type t) {
    return t >= CD_RISO4 && t <= CD_RISO8 ? (unsigned)(t - CD_RISO4 + 4) : 0;
}
/* Return the element count of a supported resistor component. */
unsigned cd_resistor_elements(cd_type t) {
    if (cd_isolated_resistors(t))
        return cd_isolated_resistors(t);
    return t >= CD_RNET4 && t <= CD_RNET8 ? (unsigned)(t - CD_RNET4 + 4) : 0;
}
/* Test whether the component is a resistor. */
bool cd_is_resistor(cd_type t) { return t == CD_RESISTOR || t == CD_POTENTIOMETER || cd_resistor_elements(t); }
/* Return the pin count of the specified header. */
unsigned cd_header_pins(cd_type t) {
    return t >= CD_HEADER1 && t <= CD_HEADER8
               ? (t == CD_HEADER8 ? 8u : (unsigned)(t - CD_HEADER1 + 1))
               : 0;
}
/* Set the simulated header configuration. */
bool cd_header_configure(cd_circuit *c, unsigned n, unsigned mask) {
    if (!c || n >= c->circuit.nodes)
        return fail(c, "Invalid header node");
    unsigned pins = cd_header_pins((cd_type)c->circuit.node[n].type);
    if (!pins || mask >= (1u << (pins - 1)) || (mask & (mask << 1)))
        return fail(c, "Invalid jumpers: adjacent pins only, one jumper per pin");
    c->electrical->header_jumpers[n] = mask;
    c->ready = false;
    return true;
}
/* Read the current header jumper bitmask. */
bool cd_header_jumpers(const cd_circuit *c, unsigned n, unsigned *mask) {
    if (!c || !mask || n >= c->circuit.nodes || !cd_header_pins((cd_type)c->circuit.node[n].type))
        return false;
    *mask = c->electrical->header_jumpers[n];
    return true;
}
/* Test whether the component is a flipflop. */
bool cd_is_flipflop(cd_type t) { return (t >= CD_DFF && t <= CD_JKA) || t == CD_TFF; }
/* Set the simulated flipflop configuration. */
bool cd_flipflop_configure(cd_circuit *c, unsigned n, const cd_flipflop_model *m) {
    if (!c || !m || n >= c->circuit.nodes || !cd_is_flipflop((cd_type)c->circuit.node[n].type) ||
        !lf_valid(m))
        return fail(c, "Invalid flip-flop model");
    c->electrical->ff[n] = *m;
    c->ready = false;
    return true;
}
/* Copy the configured flipflop parameters to the caller. */
bool cd_flipflop_parameters(const cd_circuit *c, unsigned n, cd_flipflop_model *m) {
    if (!c || !m || n >= c->circuit.nodes || !cd_is_flipflop((cd_type)c->circuit.node[n].type))
        return false;
    *m = c->electrical->ff[n];
    return true;
}
/* Test whether the component is a diode. */
bool cd_is_diode(cd_type t) { return (t >= CD_DIODE && t <= CD_ZENER) || t == CD_1N4148; }
/* Set the simulated diode configuration. */
bool cd_diode_configure(cd_circuit *c, unsigned n, const cd_diode_model *m) {
    if (!c || !m || n >= c->circuit.nodes || !cd_is_diode((cd_type)c->circuit.node[n].type) ||
        !ld_valid(m) || ((c->circuit.node[n].type == GC_ZENER) != (m->vz > 0)))
        return fail(c, "Invalid diode model");
    c->electrical->diode[n] = *m;
    c->ready = false;
    return true;
}
/* Copy the configured diode parameters to the caller. */
bool cd_diode_parameters(const cd_circuit *c, unsigned n, cd_diode_model *m) {
    if (!c || !m || n >= c->circuit.nodes || !cd_is_diode((cd_type)c->circuit.node[n].type))
        return false;
    *m = c->electrical->diode[n];
    return true;
}
/* Set the simulated timer configuration. */
bool cd_timer_configure(cd_circuit *c, unsigned n, const cd_timer_model *m) {
    if (!c || !m || n >= c->circuit.nodes || c->circuit.node[n].type != GC_NE555 || !lt_valid(m))
        return fail(c, "Invalid NE555 model");
    c->electrical->timer[n] = *m;
    c->ready = false;
    return true;
}
/* Copy the configured timer parameters to the caller. */
bool cd_timer_parameters(const cd_circuit *c, unsigned n, cd_timer_model *m) {
    if (!c || !m || n >= c->circuit.nodes || c->circuit.node[n].type != GC_NE555)
        return false;
    *m = c->electrical->timer[n];
    return true;
}
/* Identify PNP transistor types. */
bool cd_is_pnp(cd_type t) { return t >= CD_PNP && t <= CD_2N3906; }
/* Test whether the component is a transistor. */
bool cd_is_transistor(cd_type t) { return t == CD_NPN || t == CD_BC547 || cd_is_pnp(t); }
/* Set the simulated transistor configuration. */
bool cd_transistor_configure(cd_circuit *c, unsigned n, const cd_transistor_model *m) {
    if (!c || !m || n >= c->circuit.nodes || !cd_is_transistor((cd_type)c->circuit.node[n].type) ||
        !lb_valid(m))
        return fail(c, "Invalid transistor model");
    c->electrical->transistor[n] = *m;
    c->ready = false;
    return true;
}
/* Copy the configured transistor parameters to the caller. */
bool cd_transistor_parameters(const cd_circuit *c, unsigned n, cd_transistor_model *m) {
    if (!c || !m || n >= c->circuit.nodes || !cd_is_transistor((cd_type)c->circuit.node[n].type))
        return false;
    *m = c->electrical->transistor[n];
    return true;
}
/* Find the EEPROM runtime state for a circuit node. */
static LeEeprom *ei_node(const cd_circuit *c, unsigned n) {
    return c && n < c->circuit.nodes ? c->electrical->eeprom[n] : NULL;
}
/* Set the simulated EEPROM configuration. */
bool cd_eeprom_configure(cd_circuit *c, unsigned n, const cd_eeprom_model *m) {
    LeEeprom *s = ei_node(c, n);
    if (!s || !m || !em_valid(m))
        return fail(c, "Invalid EEPROM model");
    s->model = *m;
    c->ready = false;
    return true;
}
/* Copy the configured EEPROM parameters to the caller. */
bool cd_eeprom_parameters(const cd_circuit *c, unsigned n, cd_eeprom_model *m) {
    LeEeprom *s = ei_node(c, n);
    if (!s || !m)
        return false;
    *m = s->model;
    return true;
}
/* Copy the requested range of bytes from simulated memory. */
bool cd_eeprom_read_memory(const cd_circuit *c, unsigned n, unsigned a, void *data, size_t count) {
    if(pm_node(c,n))return pm_read(c,n,a,data,count,false);
    LeEeprom *s = ei_node(c, n);
    if (!s || !data || a > CD_EEPROM_BYTES || count > CD_EEPROM_BYTES - a)
        return false;
    memcpy(data, s->data + a, count);
    if (s->is_rtc) {
        unsigned char *out = data;
        for (size_t j = 0; j < count && a + j < 96; j++)
            out[j] = (unsigned char)rtc_read(s->data, a + (unsigned)j);
    }
    return true;
}
/* Write the supplied bytes into a valid simulated memory range. */
bool cd_eeprom_write_memory(cd_circuit *c, unsigned n, unsigned a, const void *data, size_t count) {
    if(pm_node(c,n))return pm_import(c,n,a,data,count);
    LeEeprom *s = ei_node(c, n);
    if (!s || !data || a > CD_EEPROM_BYTES || count > CD_EEPROM_BYTES - a || s->busy)
        return fail(c, "Invalid EEPROM memory update");
    if (memcmp(s->data + a, data, count)) {
        memcpy(s->data + a, data, count);
        s->revision++;
    }
    return true;
}
/* Report EEPROM busy state, address pointer, and revision. */
bool cd_eeprom_status(const cd_circuit *c, unsigned n, bool *busy, unsigned *pointer,
                      unsigned *revision) {
    CdParallel *pm=pm_node(c,n);
    if(pm){if(busy)*busy=pm->busy||pm->loading;if(pointer)*pointer=pm->address;if(revision)*revision=pm->revision;return true;}
    LeEeprom *s = ei_node(c, n);
    if (!s)
        return false;
    if (busy)
        *busy = s->busy;
    if (pointer)
        *pointer = s->pointer;
    if (revision)
        *revision = s->revision;
    return true;
}
/* Associate a persistent editor memory identity with the simulator node. */
bool cd_eeprom_identity(cd_circuit *c, unsigned n, unsigned id) {
    if(pm_node(c,n)){pm_node(c,n)->identity=id;return true;}
    LeEeprom *s = ei_node(c, n);
    if (!s)
        return false;
    s->identity = id;
    return true;
}
/* Return the persistent memory identity assigned to the simulator node. */
unsigned cd_eeprom_get_identity(const cd_circuit *c, unsigned n) {
    if(pm_node(c,n))return pm_node(c,n)->identity;
    LeEeprom *s = ei_node(c, n);
    return s ? s->identity : 0;
}
/* Copy the configured crystal parameters to the caller. */
bool cd_crystal_parameters(const cd_circuit*c,unsigned n,cd_crystal_model*m){if(!c||!m||n>=c->circuit.nodes||c->circuit.node[n].type!=GC_CRYSTAL)return false;*m=c->electrical->crystal[n];return true;}
/* Set the simulated crystal model configuration. */
bool cd_crystal_model_configure(cd_circuit*c,unsigned n,const cd_crystal_model*m){
 if(!c||n>=c->circuit.nodes||c->circuit.node[n].type!=GC_CRYSTAL||!cd_crystal_valid(m))return fail(c,"Invalid crystal Rm/Cm/C0/CL parameters");
 double w=6.283185307179586*cd_crystal_series_hz(c->electrical->parameter[n],m);
 if(1/(m->rm*m->cm*w)<10)return fail(c,"Crystal model requires Q >= 10");
 c->electrical->crystal[n]=*m;c->electrical->crystal_custom[n]=true;c->ready=false;return true;
}
/* Set the simulated crystal configuration. */
bool cd_crystal_configure(cd_circuit *c, unsigned n, double hz, double lo, double hi) {
    if (!c || n >= c->circuit.nodes || c->circuit.node[n].type != GC_CRYSTAL || !isfinite(hz) ||
        hz <= 0 || hz > 1e9 || !isfinite(lo) || !isfinite(hi) || lo <= 0 || hi < lo || hi > 1e-6)
        return fail(c, "Invalid crystal frequency/load capacitors");
    cd_crystal_model candidate=c->electrical->crystal_custom[n]?c->electrical->crystal[n]:cd_crystal_default(hz);
    if(1/(candidate.rm*candidate.cm*6.283185307179586*cd_crystal_series_hz(hz,&candidate))<10)
        return fail(c,"Crystal model requires Q >= 10 at this frequency");
    c->electrical->parameter[n] = hz;
    if(!c->electrical->crystal_custom[n])c->electrical->crystal[n]=cd_crystal_default(hz);
    c->ready=false;
    c->electrical->crystal_min[n] = lo;
    c->electrical->crystal_max[n] = hi;
    c->electrical->settle_valid = false;
    return true;
}
/* Queue a simulated I2C bus transfer. */
bool cd_i2c_transfer(cd_circuit *c, unsigned n, unsigned slave, unsigned address, unsigned width,
                     const unsigned char *data, unsigned count, bool read, double hz, bool log) {
    if (!c || !c->ready || n >= c->circuit.nodes || !c->electrical->master[n] || (!read && !data))
        return fail(c, "Invalid I2C transfer");
    bool ok = im_prepare(c->electrical->master[n], slave, address, width, data, count, read, hz,
                         log, c->runtime.time);
    c->electrical->settle_valid = false;
    return ok ? true : fail(c, "Invalid I2C transfer or utility busy");
}
/* Read the most recent simulated I2C transfer result and received bytes. */
bool cd_i2c_result(const cd_circuit *c, unsigned n, bool *busy, bool *failed, unsigned char *data,
                   unsigned *count, char *status, size_t cap) {
    if (!c || n >= c->circuit.nodes || !c->electrical->master[n])
        return false;
    LeMaster *m = c->electrical->master[n];
    if (busy)
        *busy = m->active;
    if (failed)
        *failed = m->failed;
    if (status && cap)
        snprintf(status, cap, "%s", m->status);
    if (data && count) {
        unsigned len = *count < m->bytes ? *count : m->bytes;
        memcpy(data, m->data, len);
        *count = len;
    }
    return true;
}
/* Return the number of I2C log entries. */
unsigned cd_i2c_log_count(const cd_circuit *c, unsigned n, bool *truncated) {
    if (!c || n >= c->circuit.nodes || !c->electrical->master[n])
        return 0;
    LeMaster *m = c->electrical->master[n];
    if (truncated)
        *truncated = m->truncated;
    return m->logs;
}
/* Read the requested I2C log value. */
bool cd_i2c_log_get(const cd_circuit *c, unsigned n, unsigned index, cd_i2c_log_entry *entry) {
    if (!entry || !c || n >= c->circuit.nodes || !c->electrical->master[n] ||
        index >= c->electrical->master[n]->logs)
        return false;
    *entry = c->electrical->master[n]->log[index];
    return true;
}
/* Cancel the pending I2C operation. */
void cd_i2c_cancel(cd_circuit *c, unsigned n) {
    if (c && n < c->circuit.nodes && c->electrical->master[n]) {
        LeMaster *m = c->electrical->master[n];
        m->active = m->scl = m->sda = false;
        strcpy(m->status, "Cancelled; bus released");
        c->electrical->settle_valid = false;
    }
}
#include "electrical.h"
/* Return the transistor currents. */
bool cd_transistor_currents(const cd_circuit *c, unsigned n, double *ib, double *ic, double *ie) {
    if (!c || !c->ready || !ib || !ic || !ie || c->electrical->fault || n >= c->circuit.nodes ||
        !cd_is_transistor((cd_type)c->circuit.node[n].type))
        return false;
    if (c->electrical->floating[c->electrical->parent[le_pin(n, false, 0)]]) {
        *ib = *ic = *ie = 0;
        return true;
    }
    le_bjt_currents(c, n, ib, ic, ie);
    return true;
}
/* Read the requested RTCC clock value. */
bool cd_rtcc_clock_get(const cd_circuit *c, unsigned n, cd_rtcc_clock *out) {
    LeEeprom *s = ei_node(c, n);
    if (!s || !s->is_rtc || !out)
        return false;
    LeRtc *r = &s->rtc;
    *out = (cd_rtcc_clock){r->fraction,
                           r->phase,
                           r->raw_phase,
                           r->startup,
                           r->failure,
                           (r->main ? 1u : 0) | (r->backup ? 2u : 0) | (r->initialized ? 4u : 0) |
                               (r->stamp_wait ? 8u : 0)};
    return true;
}
/* Set the requested RTCC clock value. */
bool cd_rtcc_clock_set(cd_circuit *c, unsigned n, const cd_rtcc_clock *v) {
    LeEeprom *s = ei_node(c, n);
    if (!s || !s->is_rtc || !v || !isfinite(v->fraction) || v->fraction < 0 || v->fraction >= 1 ||
        !isfinite(v->phase) || v->phase < 0 || v->phase > 1e12 || !isfinite(v->raw_phase) ||
        v->raw_phase < 0 || v->raw_phase > 1e12 || !isfinite(v->startup) || v->startup < 0 ||
        v->startup > 32 || !isfinite(v->failure) || v->failure < 0 || v->failure > .001 ||
        v->flags > 15)
        return fail(c, "Invalid RTCC clock state");
    LeRtc *r = &s->rtc;
    r->fraction = v->fraction;
    r->phase = v->phase;
    r->raw_phase = v->raw_phase;
    r->startup = v->startup;
    r->failure = v->failure;
    r->main = v->flags & 1;
    r->backup = v->flags & 2;
    r->initialized = v->flags & 4;
    r->stamp_wait = v->flags & 8;
    return true;
}
/* Advance wall-clock-driven RTC devices while simulation is paused. */
bool cd_rtcc_wall_tick(cd_circuit *c, double seconds) {
    if (!c || !c->ready || !isfinite(seconds) || seconds < 0)
        return false;
    for (unsigned n = 0; n < c->circuit.nodes; n++)
        if (c->electrical->eeprom[n] && c->electrical->eeprom[n]->is_rtc)
            le_rtc_update(c, n, seconds);
    c->electrical->settle_valid = false;
    return le_settle(&c->circuit, &c->runtime, c);
}
/* Check whether a real-time clock needs wall-clock updates. */
bool cd_rtcc_wall_active(const cd_circuit *c) {
    if (!c)
        return false;
    for (unsigned n = 0; n < c->circuit.nodes; n++)
        if (c->electrical->eeprom[n] && c->electrical->eeprom[n]->is_rtc)
            return true;
    return false;
}
/* Report whether the RTC oscillator and its backup supply are active. */
bool cd_rtcc_info(const cd_circuit *c, unsigned n, bool *osc, bool *backup) {
    LeEeprom *s = ei_node(c, n);
    if (!s || !s->is_rtc)
        return false;
    if (osc)
        *osc = s->rtc.oscillator;
    if (backup)
        *backup = s->rtc.backup;
    return true;
}
#include "ac_meter.h"
#include "scope.h"
#include "logic_analyser.h"
#include "logic_model_io.h"
/* Test whether the component is a push button. */
bool cd_is_push_button(cd_type t) { return t == CD_PUSH_NO || t == CD_PUSH_NC; }
/* Return the descriptive component name from the catalogue. */
const char *cd_type_description(cd_type t){return cd_component_valid(t)?cd_component_info[t].display:"?";}
/* Return the saved-file token for a component type. */
const char *cd_type_name(cd_type t) {
    return cd_component_valid(t) ? cd_component_info[t].token : "?";
}
/* Return the number of signal inputs, apart from power connections. */
unsigned cd_type_signal_inputs(cd_type t) { return (unsigned)gr_gate_inputs(t); }
/* Return the output-terminal count for a component type. */
unsigned cd_type_outputs(cd_type t) { return (unsigned)gr_gate_outputs(t); }
/* Check whether the component type supports a variable input count. */
bool cd_type_variable(cd_type t) { return gr_gate_variable(t); }
/* Check whether the type is available. */
bool cd_type_available(cd_type t) {
    return cd_component_valid(t) && t != CD_UNUSED7 && t != CD_UNUSED8 &&
           t != CD_UNUSED20 && t != CD_CMD && t != CD_QUERY;
}
/* Return the initial input count for a new component. */
unsigned cd_type_default_inputs(cd_type t) {
    return t == CD_CLOCK ? 3 : cd_type_signal_inputs(t) + (cd_is_logic(t) ? 2 : 0);
}
/* Parse the type from its stored form. */
int cd_type_parse(const char *s) {
    if (s)
        for (int i = 0; i < CD_TYPES; i++)
            if (cd_type_available((cd_type)i) && !strcmp(s, cd_type_name((cd_type)i)))
                return i;
    return -1;
}
/* Calculate the maximum analogue matrix size for a node limit. */
size_t cd_matrix_max_bytes(unsigned nodes) {
    size_t rows = nodes <= CD_MAX_NODES ? (size_t)nodes * 4 : 0;
    return rows * (rows + 1) * sizeof(double);
}
/* Allocate an empty simulator circuit. */
cd_circuit *cd_create(void) {
    return cd_create_with_matrix_limit(CD_MAX_NODES);
}
/* Allocate a circuit with a caller-selected analogue matrix limit. */
cd_circuit *cd_create_with_matrix_limit(unsigned nodes) {
    if (!nodes || nodes > CD_MAX_NODES)
        return NULL;
    cd_circuit *c = calloc(1, sizeof *c);
    if (!c)
        return NULL;
    c->electrical = calloc(1, sizeof *c->electrical);
    if (!c->electrical) {
        free(c);
        return NULL;
    }
    c->electrical->matrix_limit = (int)nodes * 4;
    c->electrical->fault_node = -1;
    gr_circuit_empty(&c->circuit);
    c->circuit.columns = 256;
    c->circuit.rows = 200;
    return c;
}
/* Release the circuit and all simulator-owned device state. */
void cd_destroy(cd_circuit *c) {
    if (c) {
        for (unsigned n = 0; n < c->circuit.nodes; n++) {
            free(c->electrical->eeprom[n]);
            pm_free(c->electrical->parallel[n]);
            if(c->electrical->audio[n]){cd_vgm_free(&c->electrical->audio[n]->program);free(c->electrical->audio[n]->file);free(c->electrical->audio[n]);}
            LeMaster *m = c->electrical->master[n];
            if (m) {
                free(m->ops);
                free(m->log);
                free(m);
            }
        }
        free(c->analyser);
        free(c->electrical->factor);
        free(c->electrical->matrix_data);
        free(c->electrical);
    }
    free(c);
}
/* Return the current simulator error message. */
const char *cd_error(const cd_circuit *c) { return c ? c->error : "Null circuit"; }
/* Return the number of nodes in the circuit. */
unsigned cd_node_count(const cd_circuit *c) { return c ? c->circuit.nodes : 0; }
/* Validate a component and add it to the circuit, returning its node index. */
int cd_add(cd_circuit *c, cd_type t, unsigned inputs, bool initial, double rate) {
    if (!c)
        return -1;
    if (!cd_type_available(t) || c->circuit.nodes >= CD_MAX_NODES) {
        fail(c, "Invalid type or node limit reached");
        return -1;
    }
    if (cd_is_push_button(t))
        initial = false;
    if (t == CD_SCOPE && inputs == 1) inputs = 2;
    if (t == CD_LED8 && inputs == 8) inputs = 9;
    unsigned minimum = (unsigned)gr_gate_inputs(t) + (cd_is_logic(t) ? 2 : 0);
    if (!inputs)
        inputs = minimum;
    if (inputs > CD_MAX_INPUTS || inputs < minimum ||
        (!gr_gate_variable(t) && inputs != minimum && !(t == CD_CLOCK && inputs == 3))) {
        fail(c, "Invalid input count (logic includes VCC and GND)");
        return -1;
    }
    if (t == CD_CLOCK && (!isfinite(rate) || rate < 0 || rate > 999e6)) {
        fail(c, "Clock frequency must be finite and between 0 and 999 MHz");
        return -1;
    }
    if (t == CD_LED2 && (!isfinite(rate) || rate < 0 || rate > 7 || rate != floor(rate))) {
        fail(c, "LED colour must be an integer from 0 to 7");
        return -1;
    }
    if ((cd_is_resistor(t) && (!isfinite(rate) || rate < 0 || rate > 1e12)) ||
        (le_capacitor(t) && (!isfinite(rate) || rate < 1e-15 || rate > 1000))) {
        fail(c, "Invalid R/C value (R: 0..1e12 ohms; C: 1e-15..1000 F)");
        return -1;
    }
    if (cd_dip_positions(t) && (!isfinite(rate) || rate < 0 || rate != floor(rate) ||
                                rate >= (1u << cd_dip_positions(t)))) {
        fail(c, "Invalid DIP switch mask");
        return -1;
    }
    if (t == CD_CRYSTAL && (!isfinite(rate) || rate <= 0 || rate > 1e9)) {
        fail(c, "Crystal frequency must be >0 and <=1 GHz");
        return -1;
    }
    if (t == CD_INDUCTOR && (!isfinite(rate) || rate < 1e-9 || rate > 1e3)) {
        fail(c, "Inductance must be 1 nH..1000 H");
        return -1;
    }
    unsigned i = c->circuit.nodes;
    if(cd_is_audio_device(t)) {
        c->electrical->audio[i]=calloc(1,sizeof(CdAudio));
        if(!c->electrical->audio[i]){fail(c,"Not enough memory for audio component");return -1;}
        CdAudio*a=c->electrical->audio[i];a->volume=.15;a->autoplay=true;a->clock=4000000;
        if(t==CD_PSG_PLAYER){size_t bytes;const unsigned char*d=cd_audio_demo(0,&bytes,NULL);
            if(!cd_vgm_parse(d,bytes,&a->program,c->error,sizeof c->error)){free(a);c->electrical->audio[i]=NULL;return -1;}}
    }
    if (t == CD_EEPROM1026 || t == CD_MCP7940N) {
        LeEeprom *s = calloc(1, sizeof *s);
        if (!s) {
            fail(c, "Not enough memory for EEPROM");
            return -1;
        }
        memset(s->data, 255, sizeof s->data);
        em_default(&s->model);
        if (t == CD_MCP7940N) {
            s->is_rtc = true;
            rtc_por(s->data);
            strcpy(s->model.part, "MCP7940N");
            s->model.vmin = 1.8;
        }
        ei_reset(s);
        c->electrical->eeprom[i] = s;
    }
    if (t == CD_I2CMASTER) {
        c->electrical->master[i] = calloc(1, sizeof(LeMaster));
        if (!c->electrical->master[i]) {
            fail(c, "Not enough memory for I2C utility");
            return -1;
        }
    }
    c->electrical->rail_external[i]=(t==CD_POWER_MARKER);
    c->electrical->meter_span[i]=.1;
    c->electrical->ac[i]=cd_ac_default();
    c->electrical->transformer[i]=cd_transformer_default();
    c->circuit.nodes++;
    if (t == CD_BATTERY && (!isfinite(rate) || rate < 1 || rate > 9)) {
        c->circuit.nodes--;
        fail(c, "Battery must be 1..9 V");
        return -1;
    }
    c->electrical->crystal[i]=cd_crystal_default(t==CD_CRYSTAL?rate:32768);
    c->electrical->crystal_min[i] = 10e-12;
    c->electrical->crystal_max[i] = 16e-12;
    c->electrical->parameter[i] = rate;
    c->electrical->pot_position[i] = .5;
    c->electrical->supply[i] = 5;
    cd_logic_generic(&c->electrical->logic[i]);
    ls_device_model(t,&c->electrical->logic[i]);
    if(t==CD_LM319)lm319_model(&c->electrical->logic[i]);
    if(cd_is_parallel(t)) {
        c->electrical->parallel[i]=pm_new(t);
        if(!c->electrical->parallel[i]){fail(c,"Not enough memory for parallel device");return -1;}
        pm_model(t,&c->electrical->logic[i]);
    }
    lt_default(&c->electrical->timer[i]);
    lf_default(&c->electrical->ff[i]);
    lb_default(&c->electrical->transistor[i], t == CD_BC547);
    if (cd_is_pnp(t))
        lb_pnp_default(&c->electrical->transistor[i], t == CD_BC557 ? 1 : t == CD_2N3906 ? 2 : 0);
    ld_generic(&c->electrical->diode[i], t == CD_SCHOTTKY, t == CD_ZENER);
    if (t == CD_1N4148)
        ld_4148(&c->electrical->diode[i]);
    if (t == CD_RECTIFIER) {
        c->electrical->diode[i].imax = 1;
        c->electrical->diode[i].vr = 1000;
        c->electrical->diode[i].pmax = -1;
    }
    if (t == CD_LED2 || t == CD_LED8 || cd_is_display7(t)) {
        static const double vf[] = {1.8, 2.2, 1.8, 3.0, 2.8, 2.8, 1.8, 2.8};
        c->electrical->led_vf[i] = vf[t == CD_LED2 ? (unsigned)rate : 0];
        c->electrical->led_max[i] = .010;
        c->electrical->led_rs[i] = 20;
    }
    c->circuit.node[i] =
        (GrGate){(uint16_t)((i % 16) * 12), (uint16_t)((i / 16) * 14), 100, (uint8_t)t,
                 (uint8_t)inputs,           (uint8_t)initial,          0};
    if (t == CD_CLOCK && rate >= .01 && rate <= 10)
        c->circuit.node[i].hz100 = (uint16_t)lround(rate * 100);
    if (t == CD_NET_LABEL) {
        unsigned suffix = 1;
        bool used;
        do {
            snprintf(c->electrical->net_label[i], 48, "NET_%u", suffix++);
            used = false;
            for (unsigned k = 0; k < i; k++)
                used |= c->circuit.node[k].type == GC_NET_LABEL &&
                        !strcmp(c->electrical->net_label[k], c->electrical->net_label[i]);
        } while (used);
    }
    c->ready = false;
    c->error[0] = 0;
    return (int)i;
}
/* Join two terminals after validating the endpoints and checking for duplicates. */
bool cd_join(cd_circuit *c, unsigned a, bool ao, unsigned ap, unsigned b, bool bo, unsigned bp) {
    if (!c)
        return false;
    if (c->circuit.wires >= CD_MAX_WIRES || !le_endpoint(c, a, ao, ap) ||
        !le_endpoint(c, b, bo, bp))
        return fail(c, "Invalid wire endpoint or wire limit reached");
    int ia = le_pin(a, ao, ap), ib = le_pin(b, bo, bp);
    if (ia == ib)
        return fail(c, "Cannot connect a terminal to itself");
    for (unsigned i = 0; i < c->circuit.wires; i++) {
        GrWire *w = &c->circuit.wire[i];
        int x = le_pin(w->source, !(w->flags & 1), w->output),
            y = le_pin(w->target, (w->flags & 2) != 0, w->input);
        if ((x == ia && y == ib) || (x == ib && y == ia))
            return fail(c, "Wire already exists");
    }
    c->circuit.wire[c->circuit.wires++] = (GrWire){(uint8_t)a, (uint8_t)ap, (uint8_t)b, (uint8_t)bp,
                                                   (uint8_t)((ao ? 0 : 1) | (bo ? 2 : 0))};
    c->ready = false;
    c->error[0] = 0;
    return true;
}
/* Connect a source output to a destination input. */
bool cd_connect(cd_circuit *c, unsigned s, unsigned o, unsigned t, unsigned i) {
    return cd_join(c, s, true, o, t, false, i);
}
/* Retain the deprecated callback registration entry point for source compatibility. */
void cd_callbacks(cd_circuit *c, cd_query_fn q, cd_command_fn cmd, void *ctx) {
    (void)c; (void)q; (void)cmd; (void)ctx;
}
/* Enable or disable the requirement for a valid ground reference. */
void cd_require_ground(cd_circuit *c, bool required) {
    if (c) {
        c->electrical->require_ground = required;
        c->ready = false;
    }
}
/* Reinitialise the runtime and solve the starting state from the circuit definition. */
bool cd_reset(cd_circuit *c) {
    if (!c)
        return false;
    da_reset(c);
    c->ready = false;
    c->electrical->net_cache_valid = false;
    c->electrical->groups_valid = false;
    for (unsigned n = 0; n < c->circuit.nodes; n++)
        if (c->electrical->master[n]) {
            LeMaster *m = c->electrical->master[n];
            m->active = m->scl = m->sda = false;
            strcpy(m->status, "Idle");
        }
    for (unsigned n = 0; n < c->circuit.nodes; n++)
        if (c->electrical->eeprom[n] && !em_valid(&c->electrical->eeprom[n]->model))
            return fail(c, "Invalid EEPROM model");
    for (unsigned n = 0; n < c->circuit.nodes; n++)
        if (c->electrical->eeprom[n]) {
            ei_reset(c->electrical->eeprom[n]);
            c->electrical->eeprom[n]->rtc.last_sim = 0;
        }
    c->electrical->settle_valid = false;
    memset(c->electrical->ff_seen, 0, sizeof c->electrical->ff_seen);
    memset(c->electrical->ff_pending, 0, sizeof c->electrical->ff_pending);
    memset(c->electrical->bjt_be, 0, sizeof c->electrical->bjt_be);
    memset(c->electrical->bjt_bc, 0, sizeof c->electrical->bjt_bc);
    memset(c->electrical->timer_latch, 0, sizeof c->electrical->timer_latch);
    memset(c->electrical->timer_dis_high, 0, sizeof c->electrical->timer_dis_high);
    memset(c->electrical->timer_reset, 0, sizeof c->electrical->timer_reset);
    memset(c->electrical->timer_pending, 0, sizeof c->electrical->timer_pending);
    memset(c->electrical->timer_target, 0, sizeof c->electrical->timer_target);
    memset(c->electrical->timer_due, 0, sizeof c->electrical->timer_due);
    memset(c->electrical->timer_on, 0, sizeof c->electrical->timer_on);
    memset(c->electrical->timer_ready, 0, sizeof c->electrical->timer_ready);
    memset(c->electrical->rail_ready, 0, sizeof c->electrical->rail_ready);
    memset(c->electrical->logic_pending, 0, sizeof c->electrical->logic_pending);
    for(unsigned n=0;n<c->circuit.nodes;n++)if(pm_node(c,n))pm_reset(pm_node(c,n),(cd_type)c->circuit.node[n].type);
    memset(c->electrical->serial, 0, sizeof c->electrical->serial);
    for (unsigned n=0;n<c->circuit.nodes;n++) {
        memset(c->electrical->serial[n].shift, CD_UNKNOWN, 8);
        memset(c->electrical->serial[n].store, CD_UNKNOWN, 8);
        c->electrical->serial[n].hold[0]=c->electrical->serial[n].hold[1]=-1e30;
    }
    memset(c->electrical->segment_on, 0, sizeof c->electrical->segment_on);
    memset(c->electrical->segment_failed, 0, sizeof c->electrical->segment_failed);
    memset(c->electrical->counter, 0, sizeof c->electrical->counter);
    memset(c->electrical->updown, 0, sizeof c->electrical->updown);
    memset(c->electrical->latch_seen, 0, sizeof c->electrical->latch_seen);
    memset(c->electrical->latch_data, CD_UNKNOWN, sizeof c->electrical->latch_data);
    memset(c->electrical->meter,0,sizeof c->electrical->meter);
    memset(c->electrical->winding_i,0,sizeof c->electrical->winding_i);
    memset(c->electrical->logic_hi, 0, sizeof c->electrical->logic_hi);
    memset(c->electrical->logic_lo, 0, sizeof c->electrical->logic_lo);
    memset(c->electrical->logic_state, CD_UNDRIVEN, sizeof c->electrical->logic_state);
    memset(c->electrical->logic_target, CD_UNDRIVEN, sizeof c->electrical->logic_target);
    memset(c->electrical->logic_input, CD_UNKNOWN, sizeof c->electrical->logic_input);
    for (unsigned n = 0; n < c->circuit.nodes; n++)
        ls_clear(&c->electrical->scope[n]);
    c->electrical->fault = false;
    c->electrical->fault_node = -1;
    memset(c->electrical->led_failed, 0, sizeof c->electrical->led_failed);
    c->electrical->dt = 0;
    memset(c->electrical->charge, 0, sizeof c->electrical->charge);
    memset(c->electrical->unbuffered_ideal_seen,0,sizeof c->electrical->unbuffered_ideal_seen);
    memset(c->electrical->unbuffered_ideal_value,0,sizeof c->electrical->unbuffered_ideal_value);
    memset(c->electrical->unbuffered_change_time,0,sizeof c->electrical->unbuffered_change_time);
    memset(c->electrical->unbuffered_gate,0,sizeof c->electrical->unbuffered_gate);
    memset(c->electrical->unbuffered_started,0,sizeof c->electrical->unbuffered_started);
    memset(c->electrical->unbuffered_slope,0,sizeof c->electrical->unbuffered_slope);
    memset(c->electrical->unbuffered_linear,0,sizeof c->electrical->unbuffered_linear);
    memset(c->electrical->unbuffered_charge,0,sizeof c->electrical->unbuffered_charge);
    memset(c->electrical->unbuffered_powered,0,sizeof c->electrical->unbuffered_powered);
    memset(c->electrical->crystal_state,0,sizeof c->electrical->crystal_state);
    memset(c->electrical->rtc_pin_v,0,sizeof c->electrical->rtc_pin_v);
    memset(c->electrical->rtc_pin_i,0,sizeof c->electrical->rtc_pin_i);
    memset(c->electrical->rtc_drive,0,sizeof c->electrical->rtc_drive);
    memset(c->electrical->rtc_linear,0,sizeof c->electrical->rtc_linear);
    memset(c->electrical->rtc_bias,0,sizeof c->electrical->rtc_bias);
    for(unsigned n=0;n<c->circuit.nodes;n++)if(c->electrical->eeprom[n]&&c->electrical->eeprom[n]->is_rtc){LeRtc*r=&c->electrical->eeprom[n]->rtc;r->ext_seen=r->sample_valid=false;r->ext_period=r->ext_last=0;}
    memset(c->electrical->inductor_i, 0, sizeof c->electrical->inductor_i);
    memset(c->electrical->led_on, 0, sizeof c->electrical->led_on);
    memset(c->electrical->diode_mode, 0, sizeof c->electrical->diode_mode);
    memset(c->electrical->regulator_mode, 0, sizeof c->electrical->regulator_mode);
    memset(c->electrical->regulator_bias_high, 0, sizeof c->electrical->regulator_bias_high);
    memset(c->circuit.source, 0xff, sizeof c->circuit.source);
    c->circuit.ordered = 0;
    for (unsigned n = 0; n < c->circuit.nodes; n++)
        if (!gr_gate_memory(c->circuit.node[n].type))
            c->circuit.order[c->circuit.ordered++] = (uint8_t)n;
    la_reset(c);
    memset(&c->runtime, 0, sizeof c->runtime);
    gr_circuit_reset(&c->circuit, &c->runtime);
    for (unsigned n = 0; n < c->circuit.nodes; n++)
        if (c->circuit.node[n].type == GC_CLOCK)
            c->runtime.clock_hz[n] = c->electrical->parameter[n];
    c->runtime.external_inputs = true;
    c->runtime.external_settle = le_settle;
    c->runtime.electrical_context = c;
    if (!le_settle(&c->circuit, &c->runtime, c)) {
        c->ready = true;
        return false;
    }
    la_fold_clocks(c);
    le_accept(c);
    c->ready = true;
    c->error[0] = 0;
    return true;
}
/* Set the power state and reset simulation. */
bool cd_reset_power(cd_circuit *c, bool powered) {
    if (!c)
        return false;
    c->electrical->power_off = !powered;
    return cd_reset(c);
}
/* Set the requested input value. */
bool cd_set_input(cd_circuit *c, unsigned n, bool v) {
    if (!c)
        return false;
    if (n >= c->circuit.nodes ||
        (c->circuit.node[n].type != GC_SWITCH2 && c->circuit.node[n].type != GC_SWITCH3 &&
         c->circuit.node[n].type != GC_SWITCH && c->circuit.node[n].type != GC_SPDT &&
         !cd_is_push_button((cd_type)c->circuit.node[n].type)))
        return fail(c, "Node is not a manual switch");
    c->runtime.input[n] = (uint8_t)v;
    return true;
}
/* Return the displayed brightness of a seven-segment output. */
double cd_segment_brightness(const cd_circuit *c,unsigned n,unsigned p) {
    if (!c || !c->ready || n>=c->circuit.nodes || p>=8 || !le_segments(c->circuit.node[n].type) || c->electrical->power_off) return 0;
    const CdElectrical *e=c->electrical;
    int a=e->parent[n*CD_PIN_STRIDE+p],b=e->parent[n*CD_PIN_STRIDE+8];
    if(e->floating[a] || e->floating[b] || e->unknown[a] || e->unknown[b] || (e->segment_failed[n]&(1u<<p))) return 0;
    return fmin(1,fmax(0,((c->circuit.node[n].type==GC_DISPLAY7_CA?-1:1)*(e->voltage[a]-e->voltage[b])-e->led_vf[n])/e->led_rs[n]/e->led_max[n]));
}
/* Set the simulated potentiometer wiper position. */
bool cd_potentiometer_position(cd_circuit *c, unsigned n, double position) {
    if (!c || n >= c->circuit.nodes || c->circuit.node[n].type != GC_POTENTIOMETER ||
        !isfinite(position) || position < 0 || position > 1) return fail(c,"Invalid potentiometer position");
    c->electrical->pot_position[n] = position;
    c->electrical->settle_valid = false;
    return true;
}
/* Copy the configured potentiometer parameters to the caller. */
bool cd_potentiometer_parameters(const cd_circuit *c,unsigned n,double *position) {
    if (!c || !position || n>=c->circuit.nodes || c->circuit.node[n].type!=GC_POTENTIOMETER) return false;
    *position=c->electrical->pot_position[n]; return true;
}
/* Change the value of a supported passive component. */
bool cd_passive_value(cd_circuit *c, unsigned n, double value) {
    if (!c || n >= c->circuit.nodes)
        return fail(c, "Invalid passive node");
    cd_type t = (cd_type)c->circuit.node[n].type;
    if ((!cd_is_resistor(t) && !le_capacitor(t) && t != CD_INDUCTOR) || !isfinite(value) ||
        (cd_is_resistor(t) ? value < 0 || value > 1e12
                           : value < (t == CD_INDUCTOR ? 1e-9 : 1e-15) || value > 1000))
        return fail(c, "Invalid live R/C value");
    c->electrical->parameter[n] = value;
    c->electrical->settle_valid = false;
    return true;
}
/* Set the frequency of a simulated clock source. */
bool cd_clock_frequency(cd_circuit *c, unsigned n, double hz) {
    if (!c || n >= c->circuit.nodes || c->circuit.node[n].type != GC_CLOCK || !isfinite(hz) ||
        hz < 0 || hz > 999e6)
        return fail(c, "Invalid live clock frequency");
    double old = c->electrical->parameter[n];
    if (c->ready) {
        double fraction = old > 0 ? fmax(0, fmin(1, c->runtime.phase[n] * 2 * old)) : 0;
        c->runtime.phase[n] = hz > 0 ? fraction * .5 / hz : 0;
        c->runtime.clock_hz[n] = hz;
    }
    c->electrical->parameter[n] = hz;
    return true;
}
/* Estimate the next useful simulation interval from active circuit events. */
double cd_step_quantum(const cd_circuit *c) {
    double h = c && c->ready ? le_step_size(c) : 1.0 / 240;
    if(c&&c->analyser&&c->analyser->info.running) {
      for(unsigned n=0;n<c->circuit.nodes;++n) {
        double rate=c->circuit.node[n].type==GC_CLOCK?c->runtime.clock_hz[n]:
          c->circuit.node[n].type==GC_PSG_PLAYER&&c->electrical->audio[n]?c->electrical->audio[n]->program.clock:0;
        if(rate>0)h=fmin(h,.5/rate);
      }
    }
    if(c&&c->analyser&&c->analyser->info.running&&c->analyser->info.triggered) {
      double remaining=c->analyser->info.trigger_time+c->analyser->info.span/2-c->runtime.time;
      if(remaining>0)h=fmin(h,remaining);
    }
    if (c && c->ready && !c->electrical->net_cache_allowed)
        for (unsigned n = 0; n < c->circuit.nodes; n++) {
            for (unsigned output = 0; output < (unsigned)gr_gate_outputs(c->circuit.node[n].type);
                 output++)
                if (c->electrical->logic_pending[n][output]) {
                    double until = c->electrical->logic_due[n][output] - c->runtime.time;
                    if (until > 0)
                        h = fmin(h, until);
                }
            const LeMaster *master = c->electrical->master[n];
            if (master && master->active && master->due > c->runtime.time)
                h = fmin(h, master->due - c->runtime.time);
            const CdParallel*pm=c->electrical->parallel[n];
            if(pm){double due=pm->loading?pm->load_until:pm->busy?pm->busy_until:0;
                if(due>c->runtime.time)h=fmin(h,due-c->runtime.time);}
            const LeEeprom *ee = c->electrical->eeprom[n];
            if (ee) {
                if (ee->is_rtc && ee->rtc.oscillator && !(ee->data[7] & 8) &&
                    ((ee->data[0] & 128) || (ee->data[7] & 8)) &&
                    (ee->rtc.main || ee->rtc.backup)) {
                    double rate = fmax(
                        .000001, ee->rtc.rate + (ee->data[8] & 127) * 2.0 *
                                                    ((ee->data[8] & 128) ? 1 : -1) *
                                                    ((ee->data[7] & 4) ? 128 : 1.0 / 60) / 32768);
                    h = fmin(h, fmax(1e-12, (1 - ee->rtc.fraction) / rate));
                    if (ee->rtc.startup < 32)
                        h = fmin(h, fmax(1e-12, (32 - ee->rtc.startup) /
                                                    (32768 * fmax(.000001, ee->rtc.rate))));
                }
                if (ee->is_rtc && (ee->data[3] & 32) &&
                    (!ee->rtc.oscillator || (!(ee->data[0] & 128) && !(ee->data[7] & 8))) &&
                    ee->rtc.failure < .001)
                    h = fmin(h, fmax(1e-12, .001 - ee->rtc.failure));
                if (ee->pending && ee->due > c->runtime.time)
                    h = fmin(h, ee->due - c->runtime.time);
                if (ee->busy && ee->busy_due > c->runtime.time)
                    h = fmin(h, ee->busy_due - c->runtime.time);
            }
            if (c->electrical->ff_pending[n]) {
                double until = c->electrical->ff_due[n] - c->runtime.time;
                if (until > 0)
                    h = fmin(h, until);
            }
            for (unsigned channel = 0; channel < 2; channel++)
                if (c->electrical->timer_pending[n][channel]) {
                    double until = c->electrical->timer_due[n][channel] - c->runtime.time;
                    if (until > 0)
                        h = fmin(h, until);
                }
        }
    return h;
}
/* Settle the circuit or advance it by the requested simulated interval. */
bool cd_step(cd_circuit *c, double dt) {
    return cd_step_limited(c, dt, NULL);
}
/* Advance simulation while consuming an optional substep budget. */
bool cd_step_limited(cd_circuit *c, double dt, unsigned *remaining_steps) {
    if (!c)
        return false;
    if (!c->ready)
        return fail(c, "Call cd_reset after constructing or changing the circuit");
    if (!isfinite(dt) || dt < 0)
        return fail(c, "Time must be finite and nonnegative");
    for (unsigned n = 0; n < c->circuit.nodes; n++)
        if (c->electrical->led_failed[n])
            return false;
    if (c->runtime.fault)
        return fail(c, "Circuit fault: reset required");
    c->electrical->dt = 0;
    if (!le_settle(&c->circuit, &c->runtime, c))
        return false;
    ls_sample(c);
    da_sample(c);
    if (dt == 0) {
        le_accept(c);
        c->error[0] = 0;
        return true;
    }
    c->runtime.accepted_timepoint=false;
    for(unsigned n=0;n<c->circuit.nodes;n++)if(c->circuit.node[n].type==GC_CRYSTAL||c->circuit.node[n].type==GC_MCP7940N||au_node(c,n))c->runtime.accepted_timepoint=true;
    while (dt > 0) {
        if (remaining_steps) {
            if (!*remaining_steps)
                return fail(c, "Simulation work limit reached");
            --*remaining_steps;
        }
        double h = fmin(dt, cd_step_quantum(c));
        double remaining = dt - h;
        /* Event boundaries can leave a sub-ULP residue. Integrating a capacitor
           over that fictitious interval produces enormous companion gains. */
        if(remaining>0 && remaining<=8*DBL_EPSILON*fmax(fabs(c->runtime.time)+dt,dt)) {
            h=dt;remaining=0;
        }
        if (!isfinite(h) || h <= 0 || !(remaining < dt))
            return fail(c, "Time step cannot make floating-point progress; use smaller chunks");
        dt = remaining;
        c->electrical->dt = h;
        c->electrical->fault = false;
        if (c->electrical->net_cache_allowed) {
            /* Fixed analogue/audio networks have no legacy clock or latch
               advance. Solve at the new time, once, from accepted history. */
            c->runtime.time += h;
            if (!le_settle(&c->circuit, &c->runtime, c)) return false;
            gr_circuit_scope_sample(&c->circuit,&c->runtime,h,
                c->electrical->node_list[LE_SCOPE_NODES],c->electrical->group_count[LE_SCOPE_NODES]);
        } else {
            gr_circuit_advance(&c->circuit, &c->runtime, h);
        }
        if (c->runtime.fault || c->electrical->fault)
            return false;
        le_accept(c);
        bool timer_present = false;
        for (unsigned n = 0; !c->electrical->net_cache_allowed && n < c->circuit.nodes; n++)
            timer_present |= c->circuit.node[n].type == GC_NE555 ||
                             cd_is_flipflop((cd_type)c->circuit.node[n].type);
        if (timer_present) {
            c->electrical->dt = 0;
            if (!le_settle(&c->circuit, &c->runtime, c))
                return false;
        }
        ls_sample(c);
    da_sample(c);
    }
    c->electrical->dt = 0;
    if (c->electrical->net_cache_allowed) {
        /* Accepted fixed-network voltages already describe this zero-time
           boundary. Live edits invalidate settle_valid through their APIs. */
        c->electrical->settle_valid = true;
        c->electrical->settle_dt = 0;
    }
    c->error[0] = 0;
    return true;
}
/* Read the simulated voltage at a component terminal. */
bool cd_get_voltage(const cd_circuit *c, unsigned n, bool out, unsigned p, double *v) {
    if (!c || !v || !c->ready || c->electrical->fault || !le_endpoint(c, n, out, p))
        return false;
    if (c->electrical->unknown[c->electrical->parent[le_pin(n, out, p)]]) {
        *v = NAN;
        return true;
    }
    *v = c->electrical->voltage[c->electrical->parent[le_pin(n, out, p)]];
    return true;
}
/* Check whether a resolved terminal belongs to a floating net. */
bool cd_is_floating(const cd_circuit *c, unsigned n, bool out, unsigned p) {
    return c && c->ready && le_endpoint(c, n, out, p) &&
           c->electrical->floating[c->electrical->parent[le_pin(n, out, p)]];
}
/* Return the simulator net identifier for a resolved terminal. */
int cd_terminal_net(const cd_circuit*c,unsigned n,bool out,unsigned p){
 if(!c||!c->ready||!le_endpoint(c,n,out,p))return -1;
 return c->electrical->parent[le_pin(n,out,p)];
}
/* Return the electrical ground section associated with a terminal. */
int cd_ground_section(const cd_circuit *c,unsigned n,bool out,unsigned p,bool *grounded) {
    if(grounded) *grounded=false;
    if(!c || !c->ready || !le_endpoint(c,n,out,p)) return -1;
    const CdElectrical *e=c->electrical;
    int root=e->parent[le_pin(n,out,p)];
    while(e->island[root]!=root) root=e->island[root];
    if(grounded) *grounded=e->grounded[root]!=0;
    return root;
}
/* Read the current through a supported component. */
bool cd_component_current(const cd_circuit *c, unsigned n, double *v) {
    if (!c || !v || !c->ready || c->electrical->fault || n >= c->circuit.nodes ||
        !le_branch(c->circuit.node[n].type))
        return false;
    if (c->circuit.node[n].type == GC_RESISTOR && c->electrical->parameter[n] == 0)
        return false;
    *v = c->electrical->current[n];
    return true;
}
/* Set the simulated AC configuration. */
bool cd_ac_configure(cd_circuit*c,unsigned n,const cd_ac_model*m){
 if(!c||n>=c->circuit.nodes||c->circuit.node[n].type!=GC_AC_SOURCE||!cd_ac_valid(m))return fail(c,"Invalid AC source settings");
 c->electrical->ac[n]=*m;c->ready=false;return true;
}
/* Copy the configured AC parameters to the caller. */
bool cd_ac_parameters(const cd_circuit*c,unsigned n,cd_ac_model*m){if(!c||!m||n>=c->circuit.nodes||c->circuit.node[n].type!=GC_AC_SOURCE)return false;*m=c->electrical->ac[n];return true;}
/* Set the simulated transformer configuration. */
bool cd_transformer_configure(cd_circuit*c,unsigned n,const cd_transformer_model*m){
 if(!c||n>=c->circuit.nodes||c->circuit.node[n].type!=GC_TRANSFORMER||!cd_transformer_valid(m))return fail(c,"Invalid linear transformer settings");
 c->electrical->transformer[n]=*m;c->ready=false;return true;
}
/* Copy the configured transformer parameters to the caller. */
bool cd_transformer_parameters(const cd_circuit*c,unsigned n,cd_transformer_model*m){if(!c||!m||n>=c->circuit.nodes||c->circuit.node[n].type!=GC_TRANSFORMER)return false;*m=c->electrical->transformer[n];return true;}
/* Read the simulated currents in both transformer windings. */
bool cd_transformer_currents(const cd_circuit*c,unsigned n,double*p,double*s){if(!c||!p||!s||!c->ready||c->electrical->fault||n>=c->circuit.nodes||c->circuit.node[n].type!=GC_TRANSFORMER)return false;*p=c->electrical->winding_i[n][0];*s=c->electrical->winding_i[n][1];return true;}
/* Set the simulated power configuration. */
bool cd_power_configure(cd_circuit *c, unsigned n, double volts) {
    if (!c || n >= c->circuit.nodes || c->circuit.node[n].type != GC_PWR)
        return fail(c, "Node is not a PWR supply");
    if (!isfinite(volts) || volts < -20 || volts > 20)
        return fail(c, "Supply voltage must be finite and between -20 and +20 V");
    c->electrical->supply[n] = volts;
    c->ready = false;
    return true;
}
/* Read the configured voltage of a power source. */
bool cd_power_voltage(const cd_circuit *c, unsigned n, double *volts) {
    if (!c || !volts || n >= c->circuit.nodes || c->circuit.node[n].type != GC_PWR)
        return false;
    *volts = c->electrical->supply[n];
    return true;
}
/* Check whether the clock is powered. */
bool cd_clock_powered(const cd_circuit *c, unsigned n) {
    return c && c->ready && n < c->circuit.nodes && c->circuit.node[n].type == GC_CLOCK &&
           c->circuit.node[n].inputs == 3 && c->electrical->clock_powered[n];
}
/* Set the simulated clock output configuration. */
bool cd_clock_output_configure(cd_circuit *c, unsigned n, double volts) {
    if (!c || n >= c->circuit.nodes ||
        (c->circuit.node[n].type != GC_CLOCK || c->circuit.node[n].inputs != 1))
        return fail(c, "Clock voltage comes from V+ and GND; fixed voltage is legacy-only");
    if (!isfinite(volts) || volts < -20 || volts > 20)
        return fail(c, "Clock output voltage must be finite and between -20 and +20 V");
    c->electrical->supply[n] = volts;
    c->ready = false;
    return true;
}
/* Read the configured high-level voltage of the clock output. */
bool cd_clock_output_voltage(const cd_circuit *c, unsigned n, double *volts) {
    if (!c || !volts || n >= c->circuit.nodes ||
        (c->circuit.node[n].type != GC_CLOCK || c->circuit.node[n].inputs != 1))
        return false;
    *volts = c->electrical->supply[n];
    return true;
}
/* Set the simulated LED configuration. */
bool cd_led_configure(cd_circuit *c, unsigned n, double vf, double limit, double resistance) {
    if (!c || n >= c->circuit.nodes || (c->circuit.node[n].type != GC_LED2 && !le_segments(c->circuit.node[n].type)) || !isfinite(vf) ||
        vf <= 0 || vf > 1000 || !isfinite(limit) || limit <= 0 || limit > 10 ||
        !isfinite(resistance) || resistance <= 0 || resistance > 1e9)
        return fail(c, "Invalid LED model (Vf > 0, max 0..10 A, series resistance > 0)");
    c->electrical->led_vf[n] = vf;
    c->electrical->led_max[n] = limit;
    c->electrical->led_rs[n] = resistance;
    c->ready = false;
    return true;
}
/* Copy the configured LED parameters to the caller. */
bool cd_led_parameters(const cd_circuit *c, unsigned n, double *vf, double *limit,
                       double *resistance) {
    if (!c || n >= c->circuit.nodes || (c->circuit.node[n].type != GC_LED2 && !le_segments(c->circuit.node[n].type)) || !vf || !limit ||
        !resistance)
        return false;
    *vf = c->electrical->led_vf[n];
    *limit = c->electrical->led_max[n];
    *resistance = c->electrical->led_rs[n];
    return true;
}
/* Check whether an LED or display suffered a simulated electrical failure. */
bool cd_led_failed(const cd_circuit *c, unsigned n) {
    return c && n < c->circuit.nodes && (c->electrical->led_failed[n] != 0 || c->electrical->segment_failed[n] != 0);
}
/* Return the node associated with the most recent electrical fault. */
int cd_fault_node(const cd_circuit *c) { return c ? c->electrical->fault_node : -1; }
/* Calculate the LED brightness from the accepted branch current. */
double cd_led_brightness(const cd_circuit *c, unsigned n) {
    if (!c || !c->ready || c->electrical->fault || n >= c->circuit.nodes ||
        c->circuit.node[n].type != GC_LED2)
        return 0;
    const CdElectrical*e=c->electrical;
    int a=e->parent[le_pin(n,false,0)],b=e->parent[le_pin(n,true,0)];
    if(e->unknown[a]||e->unknown[b]||
       ((e->floating[a]||e->floating[b])&&
        (le_root_read(e->island,a)!=le_root_read(e->island,b)||!le_analogue_island(c,a))))return 0;
    return fmax(0, fmin(1, le_branch_current(c, n) / e->led_max[n]));
}
/* Return the component type stored at a node index. */
cd_type cd_node_type(const cd_circuit *c, unsigned n) {
    return c && n < c->circuit.nodes ? (cd_type)c->circuit.node[n].type : CD_TYPES;
}
/* Read the meter's current value before AC averaging. */
bool cd_meter_instantaneous(const cd_circuit*c,unsigned n,double*v){return v&&le_meter_value(c,n,v);}
/* Set the simulated meter configuration. */
bool cd_meter_configure(cd_circuit*c,unsigned n,cd_meter_mode mode,double span){
 if(!c||n>=c->circuit.nodes||(c->circuit.node[n].type!=GC_VOLTMETER&&c->circuit.node[n].type!=GC_AMMETER)||mode<CD_METER_INSTANT||mode>CD_METER_TOTAL_RMS||!isfinite(span)||span<.0001||span>1000)return fail(c,"Invalid meter mode or RMS window");
 c->electrical->meter_mode[n]=(unsigned)mode;c->electrical->meter_span[n]=span;c->ready=false;return true;
}
/* Copy the configured meter parameters to the caller. */
bool cd_meter_parameters(const cd_circuit*c,unsigned n,cd_meter_mode*mode,double*span){if(!c||!mode||!span||n>=c->circuit.nodes||(c->circuit.node[n].type!=GC_VOLTMETER&&c->circuit.node[n].type!=GC_AMMETER))return false;*mode=(cd_meter_mode)c->electrical->meter_mode[n];*span=c->electrical->meter_span[n];return true;}
/* Return the meter value using its selected measurement mode. */
bool cd_meter_reading(const cd_circuit*c,unsigned n,double*value){
 double instant;if(!value||!le_meter_value(c,n,&instant))return false;
 if(!c->electrical->meter_mode[n]){*value=instant;return true;}
 if(c->electrical->power_off){*value=c->electrical->meter_mode[n]==CD_METER_AC_RMS?0:fabs(instant);return true;}
 const CdMeter*s=&c->electrical->meter[n];double time=c->electrical->meter_span[n];
 if(!s->observed||s->used<256)return false;
 double fraction=s->part_time/(time/256);
 double mean=(s->sum+s->part-fraction*s->bins[s->head])/time;
 double square=(s->sum_sq+s->part_sq-fraction*s->squares[s->head])/time;
 *value=sqrt(fmax(0,square-(c->electrical->meter_mode[n]==CD_METER_AC_RMS?mean*mean:0)));return true;
}

/* Read a node's simulated digital output state. */
bool cd_get_output(const cd_circuit *c, unsigned n, unsigned p, bool *v) {
    if (!c || !v || !c->ready || c->electrical->fault || n >= c->circuit.nodes)
        return false;
    int outputs = gr_gate_outputs(c->circuit.node[n].type);
    if (c->circuit.node[n].type == GC_UNUSED8 || c->circuit.node[n].type == GC_SCOPE ||
        c->circuit.node[n].type == GC_LED)
        outputs = 1;
    if (le_segments(c->circuit.node[n].type))
        outputs = 8;
    if (p >= (unsigned)outputs)
        return false;
    if(cd_is_logic((cd_type)c->circuit.node[n].type) && c->electrical->logic[n].open_collector) {
        cd_signal_state state=cd_terminal_state(c,n,true,p);
        *v=state==CD_HIGH;return state<CD_UNKNOWN;
    }
    *v = ((c->runtime.output[n] >> p) & 1) != 0;
    return true;
}
/* Return the packed scope waveform collected by the runtime. */
uint64_t cd_scope_wave(const cd_circuit *c, unsigned n) {
    return c && c->ready && n < c->circuit.nodes && c->circuit.node[n].type == GC_SCOPE
               ? c->runtime.wave[n]
               : 0;
}
/* Return the measured scope period in simulated seconds. */
double cd_scope_period(const cd_circuit*c,unsigned n) {
 if(!c||!c->ready||n>=c->circuit.nodes||c->circuit.node[n].type!=GC_SCOPE)return 0;
 const CdScope*s=&c->electrical->scope[n];double period=s->frequency_period;
 if(!s->frequency_seen||!isfinite(period)||period<=0||s->frequency_previous<=0||
    fabs(s->frequency_previous-period)>period*.15||
    (!s->info.held&&c->runtime.time-s->frequency_rise>2*period)||
    s->info.resolution>period/8||s->info.span/(CD_SCOPE_SAMPLES-1)>period/8)return 0;
 return period;
}

/* Serialise the circuit to LG1 and atomically replace the destination. */
bool cd_save(const cd_circuit *c, const char *path) {
    if (!c || !path || !c->ready)
        return false;
    if (!*path) return false;
    const char suffix[] = ".circuit-dreams-tmp";
    size_t length = strlen(path);
    if (length > SIZE_MAX - sizeof suffix) return false;
    char *temporary = malloc(length + sizeof suffix);
    if (!temporary) return false;
    memcpy(temporary, path, length);
    memcpy(temporary + length, suffix, sizeof suffix);
    FILE *f = fopen(temporary, "wbx");
    if (!f) {
        free(temporary);
        return false;
    }
    bool ok = fprintf(f, "LG1\n") > 0;
    for (unsigned i = 0; i < c->circuit.nodes; i++) {
        const GrGate *g = &c->circuit.node[i];
        unsigned rate = g->hz100;
        ok &=
            fprintf(f, "node %s %u %u %.17g\n", cd_type_name((cd_type)g->type), g->inputs, g->value,
                    (g->type == GC_CLOCK || cd_is_resistor((cd_type)g->type) ||
                     le_capacitor(g->type) || g->type == GC_LED2 ||
                     g->type == GC_BATTERY || g->type == GC_CRYSTAL || g->type == GC_INDUCTOR ||
                     cd_dip_positions((cd_type)g->type))
                        ? c->electrical->parameter[i]
                        : rate / 100.0) > 0;
    }
    for(unsigned i=0;i<c->circuit.nodes;i++) {
        if(pm_node(c,i))ok &= pm_write(f,i,pm_node(c,i),(cd_type)c->circuit.node[i].type);
        if(c->electrical->audio[i]){const CdAudio*a=c->electrical->audio[i];ok &= av_write(f,i,a->volume,a->mute,a->loop,a->autoplay,a->demo,a->file,a->file_size);}
        if(c->circuit.node[i].type==GC_VOLTMETER||c->circuit.node[i].type==GC_AMMETER)ok &= cm_write(f,i,c->electrical->meter_mode[i],c->electrical->meter_span[i]);
        if(c->circuit.node[i].type==GC_AC_SOURCE)ok &= ca_write(f,i,&c->electrical->ac[i]);
        if(c->circuit.node[i].type==GC_TRANSFORMER)ok &= ct_write(f,i,&c->electrical->transformer[i]);
    }
    for (unsigned i = 0; i < c->circuit.nodes; i++)
        if (cd_header_pins((cd_type)c->circuit.node[i].type))
            ok &= fprintf(f, "jumpers %u %u\n", i, c->electrical->header_jumpers[i]) > 0;
    for (unsigned i = 0; i < c->circuit.nodes; i++)
        if (c->circuit.node[i].type == GC_CLOCK && c->circuit.node[i].inputs == 1)
            ok &= fprintf(f, "clock-voltage %u %.17g\n", i, c->electrical->supply[i]) > 0;
    for (unsigned i = 0; i < c->circuit.nodes; i++)
        if (c->circuit.node[i].type == GC_CRYSTAL) {ok &= cx_write(f,i,&c->electrical->crystal[i]);
        if (c->circuit.node[i].type == GC_CRYSTAL)
            ok &= fprintf(f, "crystal %u %.17g %.17g\n", i, c->electrical->crystal_min[i],
                          c->electrical->crystal_max[i]) > 0;}
    for (unsigned i = 0; i < c->circuit.nodes; i++)
        if (c->circuit.node[i].type == GC_PWR)
            ok &= fprintf(f, "power-voltage %u %.17g\n", i, c->electrical->supply[i]) > 0;
    for (unsigned i = 0; i < c->circuit.nodes; i++)
        if (c->electrical->eeprom[i]) {
            ok &= em_write(f, i, &c->electrical->eeprom[i]->model);
            ok &= em_data_write(f, i, c->electrical->eeprom[i]->data);
            cd_rtcc_clock state;
            if (cd_rtcc_clock_get(c, i, &state))
                ok &= fprintf(f, "rtc-state %u %.17g %.17g %.17g %.17g %.17g %u\n", i,
                              state.fraction, state.phase, state.raw_phase, state.startup,
                              state.failure, state.flags) > 0;
        }
    for (unsigned i = 0; i < c->circuit.nodes; i++)
        if (c->circuit.node[i].type == GC_NET_LABEL)
            ok &= fprintf(f, "net-label %u %s\n", i, c->electrical->net_label[i]) > 0;
    for (unsigned i = 0; i < c->circuit.nodes; i++)
        if (c->circuit.node[i].type == GC_POTENTIOMETER)
            ok &= fprintf(f,"pot-position %u %.17g\n",i,c->electrical->pot_position[i])>0;
    for (unsigned i = 0; i < c->circuit.nodes; i++)
        if (c->circuit.node[i].type == GC_LED2 || le_segments(c->circuit.node[i].type))
            ok &= fprintf(f, "led-model %u %.17g %.17g %.17g\n", i, c->electrical->led_vf[i],
                          c->electrical->led_max[i], c->electrical->led_rs[i]) > 0;
    for (unsigned i = 0; i < c->circuit.nodes; i++)
        if (cd_is_transistor((cd_type)c->circuit.node[i].type))
            ok &= lb_write(f, i, &c->electrical->transistor[i]);
    for (unsigned i = 0; i < c->circuit.nodes; i++)
        if (cd_is_flipflop((cd_type)c->circuit.node[i].type))
            ok &= lf_write(f, i, &c->electrical->ff[i]);
    for (unsigned i = 0; i < c->circuit.nodes; i++)
        if (c->circuit.node[i].type == GC_NE555)
            ok &= lt_write(f, i, &c->electrical->timer[i]);
    for (unsigned i = 0; i < c->circuit.nodes; i++)
        if (cd_is_diode((cd_type)c->circuit.node[i].type))
            ok &= ld_write(f, i, &c->electrical->diode[i]);
    for (unsigned i = 0; i < c->circuit.nodes; i++)
        if (cd_is_logic((cd_type)c->circuit.node[i].type))
            ok &= lm_write(f, i, &c->electrical->logic[i]);
    for (unsigned i = 0; i < c->circuit.nodes; i++) {
        if (c->electrical->rail_id[i])
            ok &= fprintf(f, "rail %u %u %s\n", i, c->electrical->rail_id[i],
                          c->electrical->rail_label[i]) > 0;
        if (c->electrical->rail_external[i])
            ok &= fprintf(f, "rail-external %u 1\n", i) > 0;
        if (c->electrical->rail_managed[i])
            ok &= fprintf(f, "rail-bind %u %u %u\n", i, c->electrical->power_id[i],
                          c->electrical->ground_id[i]) > 0;
    }
    if (c->electrical->rail_next)
        ok &= fprintf(f, "rail-next %u\n", c->electrical->rail_next) > 0;
    for (unsigned i = 0; i < c->circuit.wires; i++) {
        const GrWire *w = &c->circuit.wire[i];
        if (w->flags)
            ok &= fprintf(f, "join %u %u %u %u %u %u\n", w->source, !(w->flags & 1), w->output,
                          w->target, (w->flags & 2) != 0, w->input) > 0;
        else
            ok &= fprintf(f, "wire %u %u %u %u\n", w->source, w->output, w->target, w->input) > 0;
    }
    ok = cd_finish_save(f, temporary, path, ok);
    free(temporary);
    return ok;
}
/* Read one bounded record, rejecting NULs even after a valid prefix. */
static int cd_read_record(FILE *stream, char *line, size_t cap, size_t *total) {
    size_t used = 0;
    int ch;
    while ((ch = fgetc(stream)) != EOF) {
        if (++*total > CD_DESIGN_MAX_BYTES || !ch || used + 1 >= cap)
            return -1;
        if (ch == '\n') {
            if (used && line[used - 1] == '\r') --used;
            line[used++] = '\n';
            break;
        }
        line[used++] = (char)ch;
    }
    if (ferror(stream)) return -1;
    line[used] = 0;
    return used != 0;
}

/* Parse a circuit from a caller-owned stream and prepare it for simulation. */
cd_circuit *cd_load_stream(FILE *f, char *error, size_t cap) {
    cd_circuit *c = NULL;
    char line[1024], message[256] = "Cannot open circuit file";
    unsigned lineno = 0;
    size_t total = 0;
    bool legacy_mux[CD_MAX_NODES] = {false};
    if (!f)
        goto bad;
    c = cd_create();
    if (!c) {
        snprintf(message, sizeof message, "Out of memory");
        goto bad;
    }
    if (cd_read_record(f, line, sizeof line, &total) != 1 || strcmp(line, "LG1\n")) {
        snprintf(message, sizeof message, "Expected LG1 header");
        goto bad;
    }
    lineno = 1;
    int record;
    while ((record = cd_read_record(f, line, sizeof line, &total)) > 0) {
        lineno++;
        char kind[32], name[32], tail;
        unsigned a, b, d, e, ap, bp;
        double rate, vf, limit, resistance;
        char *p = line;
        while (*p == ' ' || *p == '\t')
            p++;
        if (*p == '#' || *p == '\n' || !*p)
            continue;
        if (cd_record_scan(p, "%31s", kind) != 1)
            goto syntax;
        if (!strcmp(kind, "node") &&
            cd_record_scan(p, "node %31s %u %u %lf %c", name, &a, &b, &rate, &tail) == 4) {
            int t = cd_type_parse(name);
            if (t == CD_MUX2 && a == 6 && c->circuit.nodes < CD_MAX_NODES) {
                legacy_mux[c->circuit.nodes] = true;
                a = 12;
            }
            if (b > 1 || cd_add(c, (cd_type)t, a, b != 0, rate) < 0)
                goto syntax;
            if (t ==
                CD_LED2) { /* Old files predate per-device snapshots. Preserve their old models. */
                static const double old_vf[] = {1.8, 2.1, 2.0, 3.0, 3.0, 3.0, 2.0, 3.0};
                if (!cd_led_configure(c, c->circuit.nodes - 1, old_vf[(unsigned)rate], .030, 20))
                    goto syntax;
            }
        } else if(!strcmp(kind,"parallel-size")||!strcmp(kind,"parallel-data")||!strcmp(kind,"parallel-protect")) {
            if(!pm_record(c,p,kind))goto syntax;
        } else if(!strcmp(kind,"audio-config")) {
            unsigned mute,loop,autoplay,demo;
            if(cd_record_scan(p,"audio-config %u %lf %u %u %u %u %c",&a,&rate,&mute,&loop,&autoplay,&demo,&tail)!=6||mute>1||loop>1||autoplay>1||!cd_audio_configure(c,a,rate,mute,loop,autoplay,demo))goto syntax;
        } else if(!strcmp(kind,"vgm-size")) {
            if(cd_record_scan(p,"vgm-size %u %u %c",&a,&b,&tail)!=2||!aa_node(c,a)||c->circuit.node[a].type!=GC_PSG_PLAYER||b<64||b>CD_VGM_MAX_BYTES||c->electrical->audio[a]->file)goto syntax;
            CdAudio*audio=c->electrical->audio[a];audio->file=malloc(b);if(!audio->file)goto syntax;audio->file_size=b;audio->file_used=0;
        } else if(!strcmp(kind,"vgm-data")) {
            char hex[130];if(cd_record_scan(p,"vgm-data %u %u %129s %c",&a,&b,hex,&tail)!=3||!aa_node(c,a)||!c->electrical->audio[a]->file)goto syntax;
            CdAudio*audio=c->electrical->audio[a];if(!av_hex_chunk(audio->file,audio->file_size,&audio->file_used,b,hex))goto syntax;
        } else if (!strcmp(kind, "transistor")) {
            char key[48], value[192];
            if (cd_record_scan(p, "transistor %u %47s %191s %c", &a, key, value, &tail) != 3 ||
                a >= c->circuit.nodes || !cd_is_transistor((cd_type)c->circuit.node[a].type) ||
                !lb_set(&c->electrical->transistor[a], key, value))
                goto syntax;
        } else if (!strcmp(kind, "net-label")) {
            char name[48];
            if (cd_record_scan(p, "net-label %u %47s %c", &a, name, &tail) != 2 ||
                !cd_net_label_configure(c, a, name))
                goto syntax;
        } else if (!strcmp(kind, "jumpers")) {
            if (cd_record_scan(p, "jumpers %u %u %c", &a, &b, &tail) != 2 || !cd_header_configure(c, a, b))
                goto syntax;
        } else if (!strcmp(kind, "flipflop")) {
            char key[48], value[64];
            if (cd_record_scan(p, "flipflop %u %47s %63s %c", &a, key, value, &tail) != 3 ||
                a >= c->circuit.nodes || !cd_is_flipflop((cd_type)c->circuit.node[a].type) ||
                !lf_set(&c->electrical->ff[a], key, value) || !lf_valid(&c->electrical->ff[a]))
                goto syntax;
        } else if (!strcmp(kind, "rtc-state")) {
            cd_rtcc_clock state;
            if (cd_record_scan(p, "rtc-state %u %lf %lf %lf %lf %lf %u %c", &a, &state.fraction,
                       &state.phase, &state.raw_phase, &state.startup, &state.failure, &state.flags,
                       &tail) != 7 ||
                !cd_rtcc_clock_set(c, a, &state))
                goto syntax;
        } else if (!strcmp(kind,"pot-position")) {
            if(cd_record_scan(p,"pot-position %u %lf %c",&a,&rate,&tail)!=2 || !cd_potentiometer_position(c,a,rate)) goto syntax;
        } else if(!strcmp(kind,"crystal-model")){
            cd_crystal_model m;
            if(cd_record_scan(p,"crystal-model %u %lf %lf %lf %lf %c",&a,&m.rm,&m.cm,&m.c0,&m.cl,&tail)!=5||!cd_crystal_model_configure(c,a,&m))goto syntax;
        } else if (!strcmp(kind, "crystal")) {
            double lo, hi;
            if (cd_record_scan(p, "crystal %u %lf %lf %c", &a, &lo, &hi, &tail) != 3 ||
                a >= c->circuit.nodes ||
                !cd_crystal_configure(c, a, c->electrical->parameter[a], lo, hi))
                goto syntax;
        } else if (!strcmp(kind, "eeprom")) {
            char key[48], value[64];
            if (cd_record_scan(p, "eeprom %u %47s %63s %c", &a, key, value, &tail) != 3 || !ei_node(c, a) ||
                !em_set(&ei_node(c, a)->model, key, value))
                goto syntax;
        } else if (!strcmp(kind, "eeprom-data")) {
            char hex[130];
            if (cd_record_scan(p, "eeprom-data %u %u %129s %c", &a, &b, hex, &tail) != 3 ||
                !ei_node(c, a) || !em_data_read(ei_node(c, a)->data, b, hex))
                goto syntax;
        } else if (!strcmp(kind, "timer")) {
            char key[48], value[64];
            if (cd_record_scan(p, "timer %u %47s %63s %c", &a, key, value, &tail) != 3 ||
                a >= c->circuit.nodes || c->circuit.node[a].type != GC_NE555 ||
                !lt_set(&c->electrical->timer[a], key, value))
                goto syntax;
        } else if (!strcmp(kind, "diode")) {
            char key[48], value[384];
            if (cd_record_scan(p, "diode %u %47s %383s %c", &a, key, value, &tail) != 3 ||
                a >= c->circuit.nodes || !cd_is_diode((cd_type)c->circuit.node[a].type) ||
                !ld_set(&c->electrical->diode[a], key, value))
                goto syntax;
        } else if (!strcmp(kind, "rail")) {
            char label[48];
            if (cd_record_scan(p, "rail %u %u %47s %c", &a, &b, label, &tail) != 3 ||
                !cd_rail_define(c, a, b, label))
                goto syntax;
        } else if (!strcmp(kind, "rail-external")) {
            if (cd_record_scan(p, "rail-external %u %u %c", &a, &b, &tail) != 2 || b > 1 ||
                !cd_rail_external(c, a, b != 0))
                goto syntax;
        } else if (!strcmp(kind, "rail-bind")) {
            if (cd_record_scan(p, "rail-bind %u %u %u %c", &a, &b, &d, &tail) != 3 ||
                !cd_rail_assign(c, a, b, d))
                goto syntax;
        } else if (!strcmp(kind, "rail-next")) {
            if (cd_record_scan(p, "rail-next %u %c", &a, &tail) != 1 || a < c->electrical->rail_next)
                goto syntax;
            c->electrical->rail_next = a;
        } else if(!strcmp(kind,"meter-mode")) {
            unsigned mode;double span;if(cd_record_scan(p,"%*s %u",&a)!=1||!cm_read(&mode,&span,p)||!cd_meter_configure(c,a,(cd_meter_mode)mode,span))goto syntax;
        } else if (!strcmp(kind,"ac-source")) {
            cd_ac_model m;if(cd_record_scan(p,"%*s %u",&a)!=1||!ca_read(&m,p)||!cd_ac_configure(c,a,&m))goto syntax;
        } else if (!strcmp(kind,"transformer")) {
            cd_transformer_model m;if(cd_record_scan(p,"%*s %u",&a)!=1||!ct_read(&m,p)||!cd_transformer_configure(c,a,&m))goto syntax;
        } else if (!strcmp(kind, "logic-nominal")) {
            if (cd_record_scan(p, "logic-nominal %u %lf %c", &a, &rate, &tail) != 2 ||
                a >= c->circuit.nodes)
                goto syntax;
            cd_logic_model m = c->electrical->logic[a];
            m.vnom = rate;
            if (!cd_logic_configure(c, a, &m))
                goto syntax;
        } else if (!strcmp(kind, "logic-device") || !strcmp(kind, "logic-path") || !strcmp(kind, "logic-compare") || !strcmp(kind, "logic-magnitude") || !strcmp(kind, "logic-counter") || !strcmp(kind, "logic-updown") || !strcmp(kind, "logic-topology") ||
                   !strcmp(kind, "logic-encoder") || !strcmp(kind, "logic-disable") || !strcmp(kind, "logic-serial") || !strcmp(kind, "logic-relative") || !strcmp(kind, "logic-unbuffered") || !strcmp(kind, "logic-schmitt") || !strcmp(kind, "logic-latch")) {
            if (cd_record_scan(p, "%*s %u", &a) != 1 || a >= c->circuit.nodes ||
                !cd_is_logic((cd_type)c->circuit.node[a].type))
                goto syntax;
            cd_logic_model m = c->electrical->logic[a];
            if (!lm_read(&m, p))
                goto syntax;
            if (m.vnom < m.vmin || m.vnom > m.vmax)
                m.vnom = (m.vmin + m.vmax) / 2;
            if (!cd_logic_configure(c, a, &m))
                goto syntax;
        } else if (!strcmp(kind, "clock-voltage") &&
                   cd_record_scan(p, "clock-voltage %u %lf %c", &a, &rate, &tail) == 2) {
            if (!cd_clock_output_configure(c, a, rate))
                goto syntax;
        } else if (!strcmp(kind, "power-voltage") &&
                   cd_record_scan(p, "power-voltage %u %lf %c", &a, &rate, &tail) == 2) {
            if (!cd_power_configure(c, a, rate))
                goto syntax;
        } else if (!strcmp(kind, "led-model") && cd_record_scan(p, "led-model %u %lf %lf %lf %c", &a, &vf,
                                                        &limit, &resistance, &tail) == 4) {
            if (!cd_led_configure(c, a, vf, limit, resistance))
                goto syntax;
        } else if (!strcmp(kind, "wire") &&
                   cd_record_scan(p, "wire %u %u %u %u %c", &a, &b, &d, &e, &tail) == 4) {
            if (!cd_connect(c, a, b, d, e))
                goto syntax;
        } else if (!strcmp(kind, "join") &&
                   cd_record_scan(p, "join %u %u %u %u %u %u %c", &a, &b, &ap, &d, &e, &bp, &tail) == 6) {
            if (b > 1 || e > 1 || !cd_join(c, a, b != 0, ap, d, e != 0, bp))
                goto syntax;
        } else
            goto syntax;
    }
    if (record < 0) {
        snprintf(message, sizeof message,
                 "Circuit read failed (I/O error, NUL, oversized record, or over 512 MiB)");
        goto bad;
    }
    for (unsigned n = 0; n < c->circuit.nodes; n++) {
        if (cd_is_transistor((cd_type)c->circuit.node[n].type) &&
            !cd_transistor_configure(c, n, &c->electrical->transistor[n]))
            goto syntax;
        if (c->circuit.node[n].type == GC_NE555 &&
            !cd_timer_configure(c, n, &c->electrical->timer[n]))
            goto syntax;
        if (cd_is_diode((cd_type)c->circuit.node[n].type) &&
            !cd_diode_configure(c, n, &c->electrical->diode[n]))
            goto syntax;
    }
    if (ferror(f)) {
        snprintf(message, sizeof message, "File read failed");
        goto bad;
    }
    for (unsigned n = 0; n < c->circuit.nodes; n++)
        if (legacy_mux[n])
            lm_expand_mux(&c->electrical->logic[n]);
    for (unsigned i = 0; i < c->circuit.wires; i++) {
        GrWire *w = &c->circuit.wire[i];
        if (legacy_mux[w->source]) {
            if (w->flags & 1) {
                if (w->output >= 6)
                    goto syntax;
                if (w->output >= 2)
                    w->output += 6;
            } else if (w->output)
                goto syntax;
        }
        if (legacy_mux[w->target]) {
            if (!(w->flags & 2)) {
                if (w->input >= 6)
                    goto syntax;
                if (w->input >= 2)
                    w->input += 6;
            } else if (w->input)
                goto syntax;
        }
    }
    for(unsigned n=0;n<c->circuit.nodes;n++)if(pm_node(c,n)&&pm_node(c,n)->file_used!=pm_node(c,n)->image_bytes)goto syntax;
    for(unsigned n=0;n<c->circuit.nodes;n++)if(c->electrical->audio[n]&&c->circuit.node[n].type==GC_PSG_PLAYER){CdAudio*a=c->electrical->audio[n];
        if(a->demo==4||a->file){cd_vgm_program program={0};if(a->file_used!=a->file_size||!cd_vgm_parse(a->file,a->file_size,&program,message,sizeof message))goto bad;cd_vgm_free(&a->program);a->program=program;a->demo=4;}}
    if (!cd_reset(c)) {
        snprintf(message, sizeof message, "%s", cd_error(c));
        goto bad;
    }
    if (error && cap)
        *error = 0;
    return c;
syntax:
    snprintf(message, sizeof message, "Invalid circuit record at line %u", lineno);
bad:
    cd_destroy(c);
    if (error && cap)
        snprintf(error, cap, "%s", message);
    return NULL;
}

/* Open a design file and delegate to the stream parser. */
cd_circuit *cd_load(const char *path, char *error, size_t cap) {
    FILE *stream = path ? fopen(path, "r") : NULL;
    cd_circuit *c = cd_load_stream(stream, error, cap);
    if (stream) fclose(stream);
    return c;
}
