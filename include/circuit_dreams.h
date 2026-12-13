/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Public C API for constructing, simulating, and saving circuits. */
#ifndef CIRCUIT_DREAMS_H
#define CIRCUIT_DREAMS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include "diode_model.h"
#include "eeprom_model.h"
#include "timer_model.h"
#include "flipflop_model.h"
#include "transistor_model.h"
#include "ac_model.h"
#include "audio_model.h"
#include "crystal_model.h"
#ifdef __cplusplus
extern "C" {
#endif
#define CD_DESIGN_MAX_BYTES (512u * 1024u * 1024u)
#define CD_MAX_NODES 256
#define CD_MAX_WIRES 1024
#define CD_MAX_INPUTS 32
#define CD_MAX_OUTPUTS 16
#define CD_PIN_STRIDE (CD_MAX_INPUTS + CD_MAX_OUTPUTS)
#define CD_PIN_OUTPUT CD_MAX_INPUTS
typedef enum {
#define CD_COMPONENT(id, token, display, inputs, outputs, variable) CD_##id,
#include "component_catalog.def"
#undef CD_COMPONENT
    CD_TYPES
} cd_type;
/* Test whether the component is a power rail. */
static inline bool cd_is_power_rail(cd_type t) { return t==CD_PWR || t==CD_POWER_MARKER; }
/* Test whether the component is a ground rail. */
static inline bool cd_is_ground_rail(cd_type t) { return t==CD_GND || t==CD_GROUND_MARKER; }
/* Test whether the component is a marker. */
static inline bool cd_is_marker(cd_type t) { return t==CD_POWER_MARKER || t==CD_GROUND_MARKER; }
/* Test whether the component is a regulator. */
static inline bool cd_is_regulator(cd_type t) { return t>=CD_REG7805 && t<=CD_REG7912; }
/* Return the regulator voltage. */
static inline double cd_regulator_voltage(cd_type t) {
    static const double v[]={5,9,12,-5,-9,-12};
    return cd_is_regulator(t)?v[t-CD_REG7805]:0;
}
/* Test whether the component is a display7. */
static inline bool cd_is_display7(cd_type t) { return t == CD_DISPLAY7 || t == CD_DISPLAY7_CA; }
/* Test whether the component is a opamp section. */
static inline bool cd_is_opamp_section(cd_type t){return t>=CD_OPAMP_LM358&&t<=CD_OPAMP_TL072;}
/* Test whether the component is a opamp. */
static inline bool cd_is_opamp(cd_type t){return t==CD_LM358||t==CD_MCP6002||cd_is_opamp_section(t);}
/* Return the number of amplifier sections in the specified device. */
static inline unsigned cd_opamp_sections(cd_type t){return t==CD_LM358||t==CD_MCP6002?2:1;}
/* Representative room-temperature behavioural values, per amplifier section.
   TL072 means the classic TI part, not TL072H. See docs/AUDIO.md. */
typedef struct {const char *name; double vmin,vmax,gbw,slew,out_low,out_high,cm_low,cm_high,current,iq;} cd_opamp_model;
/* Return the built-in electrical parameters for an op-amp type. */
static inline const cd_opamp_model *cd_opamp_spec(cd_type t){
    static const cd_opamp_model models[]={
        {"LM358",3,30,700000,.3e6,.005,1.5,0,1.5,.030,.000350},
        {"MCP6002",1.8,6,1000000,.6e6,.025,.025,-.3,-.3,.023,.000100},
        {"LM324",3,30,1200000,.5e6,.005,2,0,1.5,.040,.000175},
        {"TL072",7,30,3000000,13e6,1.5,1.5,3,0,.010,.001400}};
    unsigned m=t==CD_MCP6002?1:cd_is_opamp_section(t)?(unsigned)(t-CD_OPAMP_LM358):0;
    return &models[m];
}
/* Test whether the component is a audio device. */
static inline bool cd_is_audio_device(cd_type t){return (t>=CD_LM358&&t<=CD_AUDIO_OUTPUT)||cd_is_opamp_section(t)||t==CD_SPEAKER;}
/* Check whether an audio component needs supply rails. */
static inline bool cd_audio_rails(cd_type t){return cd_is_audio_device(t)&&t!=CD_AUDIO_OUTPUT&&t!=CD_SPEAKER;}
typedef struct cd_circuit cd_circuit;
/* Monitor volume/mute affect listening only; VGM transport is saved by the editor. */
bool cd_audio_configure(cd_circuit*,unsigned,double volume,bool mute,bool loop,bool autoplay,unsigned demo);
/* Set the simulated VGM configuration. */
bool cd_vgm_configure(cd_circuit*,unsigned,const void*,size_t);
/* Start, stop, or restart the simulated audio player. */
bool cd_psg_player_control(cd_circuit*,unsigned,bool play,bool restart);
/* Return the PSG player status. */
bool cd_psg_player_status(const cd_circuit*,unsigned,bool*,unsigned*,double*);
/* Read the tone, attenuation, noise, and ready state of a PSG. */
bool cd_psg_registers(const cd_circuit*,unsigned,unsigned tone[3],unsigned volume[4],unsigned*noise,bool*ready);
/* Read the audio into caller-provided storage. */
unsigned cd_audio_read(cd_circuit*,float*,unsigned);
/* 100ms exponential average of actual terminal V^2/8, including DC. Invalid or
   unpowered terminals return false and zero outputs. Mute/volume do not affect
   measurement. Warning has +/-1% hysteresis around the 0.5W rating. */
bool cd_speaker_status(const cd_circuit*,unsigned,double *watts,bool *overloaded);

/* Test whether the component is a push button. */
bool cd_is_push_button(cd_type type);
/* Labels with equal, case-sensitive names join one electrical net in this circuit.
   Name: 1..47 ASCII letters/digits or _ - . / +. Configure before reset. */
bool cd_net_name_valid(const char *name);
/* Set the simulated named net label configuration. */
bool cd_net_label_configure(cd_circuit *, unsigned node, const char *name);
/* Return the name stored on a net label component. */
const char *cd_net_label_name(const cd_circuit *, unsigned node);
/* I2C utility logs: line 0=SCL,1=SDA; state 0=LOW,1=HIGH,2=released;
   owner 0=MASTER,1=external device/SLAVE,2=pull-up. Times are simulated seconds. */
typedef struct {
    double seconds;
    unsigned line, state, owner;
} cd_i2c_log_entry;
/* Queue a simulated I2C bus transfer. */
bool cd_i2c_transfer(cd_circuit *, unsigned node, unsigned slave, unsigned address,
                     unsigned address_bytes, const unsigned char *data, unsigned count, bool read,
                     double hz, bool log);
/* Read the most recent simulated I2C transfer result and received bytes. */
bool cd_i2c_result(const cd_circuit *, unsigned node, bool *busy, bool *failed, unsigned char *data,
                   unsigned *count, char *status, size_t capacity);
/* Return the number of I2C log entries. */
unsigned cd_i2c_log_count(const cd_circuit *, unsigned node, bool *truncated);
/* Read the requested I2C log value. */
bool cd_i2c_log_get(const cd_circuit *, unsigned node, unsigned index, cd_i2c_log_entry *);
/* Cancel the pending I2C operation. */
void cd_i2c_cancel(cd_circuit *, unsigned node);
/* RTC terminals SCL0 SDA1 X1=2 X2=3 VBAT4 NC5(hidden) VCC6 GND7, MFP output0.
   I2C master terminals SCL0 SDA1 VCC2 GND3. Battery negative=input0 positive=output0. */
bool cd_crystal_model_configure(cd_circuit *, unsigned node, const cd_crystal_model *);
/* Copy the configured crystal parameters to the caller. */
bool cd_crystal_parameters(const cd_circuit *, unsigned node, cd_crystal_model *);
/* Set the simulated crystal configuration. */
bool cd_crystal_configure(cd_circuit *, unsigned node, double hz, double cmin, double cmax);
typedef struct {
    double fraction, phase, raw_phase, startup, failure;
    unsigned flags;
} cd_rtcc_clock;
/* Read the requested RTCC clock value. */
bool cd_rtcc_clock_get(const cd_circuit *, unsigned node, cd_rtcc_clock *);
/* Set the requested RTCC clock value. */
bool cd_rtcc_clock_set(cd_circuit *, unsigned node, const cd_rtcc_clock *);
/* Advance wall-clock-driven RTC devices while simulation is paused. */
bool cd_rtcc_wall_tick(cd_circuit *, double seconds);
/* Check whether a real-time clock needs wall-clock updates. */
bool cd_rtcc_wall_active(const cd_circuit *);
/* Report whether the RTC oscillator and its backup supply are active. */
bool cd_rtcc_info(const cd_circuit *, unsigned node, bool *oscillator, bool *backup);
/* EEPROM terminals: SCL=0, SDA=1 (bidirectional), A1=2, A2=3, WP=4,
   NC=5, VCC=6, GND=7. No separate SDA output: connect to terminal 1. */
bool cd_eeprom_configure(cd_circuit *, unsigned node, const cd_eeprom_model *);
/* Copy the configured EEPROM parameters to the caller. */
bool cd_eeprom_parameters(const cd_circuit *, unsigned node, cd_eeprom_model *);
/* Copy the requested range of bytes from simulated memory. */
bool cd_eeprom_read_memory(const cd_circuit *, unsigned node, unsigned address, void *, size_t);
/* Write the supplied bytes into a valid simulated memory range. */
bool cd_eeprom_write_memory(cd_circuit *, unsigned node, unsigned address, const void *, size_t);
/* Report EEPROM busy state, address pointer, and revision. */
bool cd_eeprom_status(const cd_circuit *, unsigned node, bool *busy, unsigned *pointer,
                      unsigned *revision);
/* Associate a persistent editor memory identity with the simulator node. */
bool cd_eeprom_identity(cd_circuit *, unsigned node, unsigned identity);
/* Return the persistent memory identity assigned to the simulator node. */
unsigned cd_eeprom_get_identity(const cd_circuit *, unsigned node);

#define CD_LOGIC_INPUTS (CD_MAX_INPUTS - 2)
/* Signal inputs precede VCC and GND; CD_LOGIC_INPUTS signal inputs maximum. ns fields
   describe OUTPUT transitions. max=-1 means unspecified, never invented. */
typedef struct {
    char id[48], part[48], manufacturer[48], revision[32];
    double vmin, vmax, vil, vih, vnom;
    double encoder_ns[2][3], encoder_max_ns[2][3]; /* data/EI to code, GS, EO; -1 unspecified */
    double serial_stage_setup_ns, serial_clear_pulse_ns, serial_recovery_ns;
    double latch_setup_ns, latch_hold_ns, latch_pulse_ns, latch_disable_ns;
    double disable_ns[2][2]; /* from LOW/HIGH: working/max; -1 uses legacy disable */
    bool open_collector; /* HIGH releases the output; external pull-up required. */
    double q_pullup_ohms; /* 68x internal Q0-Q7 to VCC pull-ups; 0=absent. */
    bool analogue_unbuffered; /* NOT only: typical 74HCU04-like analogue section. */
    bool schmitt_trigger; /* Per-input hysteresis for ordinary gates. */
    bool thresholds_relative; /* vil/vih are fractions of actual VCC-GND when true */
    /* 85 groups: data->magnitude, data->equal, cascade->magnitude, cascade->equal.
       -1 selects the ordinary per-input path instead. */
    double compare_typ_ns[4], compare_max_ns[4];
    /* 684 P/Q -> active-LOW greater output: [word P=0,Q=1][rise=0,fall=1].
       -1 selects the ordinary per-input path. */
    double magnitude_ns[2][2], magnitude_max_ns[2][2];
    bool counter_bcd, counter_sync_clear;
    double counter_setup_ns, counter_hold_ns, counter_pulse_ns;
    double counter_clear_pulse_ns, counter_recovery_ns;
    double counter_rco_ns[2], counter_rco_max_ns[2];
    double counter_borrow_ns[2], counter_borrow_max_ns[2];
    double counter_load_recovery_ns;
    double tplh_ns[CD_LOGIC_INPUTS], tphl_ns[CD_LOGIC_INPUTS];
    double tplh_max_ns[CD_LOGIC_INPUTS], tphl_max_ns[CD_LOGIC_INPUTS];
} cd_logic_model;
typedef enum { CD_LOW, CD_HIGH, CD_UNKNOWN, CD_UNDRIVEN } cd_signal_state;
/* Test whether the component is a flipflop. */
bool cd_is_flipflop(cd_type type);
/* Set the simulated flipflop configuration. */
bool cd_flipflop_configure(cd_circuit *, unsigned, const cd_flipflop_model *);
/* Copy the configured flipflop parameters to the caller. */
bool cd_flipflop_parameters(const cd_circuit *, unsigned, cd_flipflop_model *);
/* Test whether the component is a diode. */
bool cd_is_diode(cd_type type);
/* Set the simulated diode configuration. */
bool cd_diode_configure(cd_circuit *c, unsigned node, const cd_diode_model *model);
/* Copy the configured diode parameters to the caller. */
bool cd_diode_parameters(const cd_circuit *c, unsigned node, cd_diode_model *model);
/* Set the simulated AC configuration. */
bool cd_ac_configure(cd_circuit *,unsigned,const cd_ac_model *);
/* Copy the configured AC parameters to the caller. */
bool cd_ac_parameters(const cd_circuit *,unsigned,cd_ac_model *);
/* Set the simulated transformer configuration. */
bool cd_transformer_configure(cd_circuit *,unsigned,const cd_transformer_model *);
/* Copy the configured transformer parameters to the caller. */
bool cd_transformer_parameters(const cd_circuit *,unsigned,cd_transformer_model *);
/* Read the simulated currents in both transformer windings. */
bool cd_transformer_currents(const cd_circuit *,unsigned,double *,double *);
/* Test whether the component needs rails. */
bool cd_needs_rails(cd_type type);
/* Define the identifier and display name of a power rail. */
bool cd_rail_define(cd_circuit *c, unsigned node, unsigned id, const char *label);
/* Configure whether a rail is supplied externally. */
bool cd_rail_external(cd_circuit *c, unsigned node, bool external);
/* Bind a component to the specified power and ground rails. */
bool cd_rail_assign(cd_circuit *c, unsigned node, unsigned power_id, unsigned ground_id);
/* Return the stored rail identifier for the node. */
unsigned cd_rail_id(const cd_circuit *c, unsigned node);
/* Return the displayed rail label. */
const char *cd_rail_label(const cd_circuit *c, unsigned node);
/* Read the power and ground IDs assigned to the node. */
bool cd_rail_assignment(const cd_circuit *c, unsigned node, unsigned *power_id,
                        unsigned *ground_id);
/* Fixed signal counts exclude hidden VCC/GND. Default counts include them;
   OSCILLATOR defaults to its three-pin powered form (legacy one-pin is loadable). */
unsigned cd_type_signal_inputs(cd_type type);
/* Return the initial input count for a new component. */
unsigned cd_type_default_inputs(cd_type type);
/* Return the output-terminal count for a component type. */
unsigned cd_type_outputs(cd_type type);
/* Check whether the component type supports a variable input count. */
bool cd_type_variable(cd_type type);
/* Check whether the type is available. */
bool cd_type_available(cd_type type);
/* Test whether the component is a logic. */
bool cd_is_logic(cd_type type);
/* Parallel images are embedded in .lg; SRAM reset restores only its seed. */
bool cd_is_parallel(cd_type t);
/* Return the byte capacity of a parallel memory type. */
unsigned cd_parallel_capacity(cd_type t);
/* Return the number of address bits of a parallel memory type. */
unsigned cd_parallel_address_bits(cd_type t);
/* Copy the stored image for a parallel memory node. */
bool cd_parallel_image(const cd_circuit *, unsigned node, void *data, size_t count, unsigned *used);
/* Copy the known-bit masks for a parallel memory range. */
bool cd_parallel_known(const cd_circuit *, unsigned node, unsigned address, void *masks, size_t count);
/* Set the parallel memory chip-select mask. */
bool cd_parallel_cs(cd_circuit *, unsigned node, unsigned active_high_mask);
/* Enable or disable EEPROM write protection. */
bool cd_parallel_protect(cd_circuit *, unsigned node, bool enabled);
/* Report whether the parallel EEPROM write protection is active. */
bool cd_parallel_protected(const cd_circuit *, unsigned node);
/* Read the configured parallel memory chip-select mask. */
unsigned cd_parallel_get_cs(const cd_circuit *, unsigned node);

/* Check whether the specified logic type supports Schmitt-trigger inputs. */
bool cd_schmitt_supported(cd_type type);
/* Fill in a generic logic model. */
void cd_logic_generic(cd_logic_model *model);
/* Set the simulated logic configuration. */
bool cd_logic_configure(cd_circuit *c, unsigned node, const cd_logic_model *model);
/* Copy the configured logic parameters to the caller. */
bool cd_logic_parameters(const cd_circuit *c, unsigned node, cd_logic_model *model);
/* Internal HCT573 stored bit, independent of /OE and external bus voltage. */
cd_signal_state cd_latch_state(const cd_circuit *, unsigned node, unsigned bit);
/* Read the logic model's output state for a node. */
cd_signal_state cd_logic_output_state(const cd_circuit *c, unsigned node);
/* Read the resolved logic level or unknown state at a terminal. */
cd_signal_state cd_terminal_state(const cd_circuit *c, unsigned node, bool output, unsigned pin);

/* Deprecated callback types retained for source compatibility only.
   CMD/QUERY are reserved IDs and cannot be constructed. */
typedef bool (*cd_query_fn)(void *context, unsigned node);
typedef void (*cd_command_fn)(void *context, unsigned node);
/* NE555 inputs: 0 TRIG(2), 1 RESET(4), 2 THRES(6), 3 CONT(5),
   4 VCC(8), 5 GND(1). Outputs: 0 OUT(3), 1 DISCH(7).
   CONT and DISCH are electrical terminals, not digital buffers. */
/* NPN/PNP BJT terminals: input 0 B, output 0 C, output 1 E.
   Outputs here denote connector sides; all three are analogue electrical terminals. */
bool cd_is_pnp(cd_type);
/* Test whether the component is a transistor. */
bool cd_is_transistor(cd_type);
/* Set the simulated transistor configuration. */
bool cd_transistor_configure(cd_circuit *, unsigned, const cd_transistor_model *);
/* Copy the configured transistor parameters to the caller. */
bool cd_transistor_parameters(const cd_circuit *, unsigned, cd_transistor_model *);
/* Terminal currents positive into the device; ib + ic + ie = 0. */
bool cd_transistor_currents(const cd_circuit *, unsigned, double *ib, double *ic, double *ie);
/* Set the simulated timer configuration. */
bool cd_timer_configure(cd_circuit *, unsigned, const cd_timer_model *);
/* Copy the configured timer parameters to the caller. */
bool cd_timer_parameters(const cd_circuit *, unsigned, cd_timer_model *);
/* Return the saved-file token for a component type. */
const char *cd_type_name(cd_type type);
/* Return the descriptive component name from the catalogue. */
const char *cd_type_description(cd_type type);
/* Parse the type from its stored form. */
int cd_type_parse(const char *name);
/* Allocate an empty simulator circuit. */
cd_circuit *cd_create(void);
/* Bound the analogue solve by the same four unknowns per configured node. */
cd_circuit *cd_create_with_matrix_limit(unsigned nodes);
/* Calculate the maximum analogue matrix size for a node limit. */
size_t cd_matrix_max_bytes(unsigned nodes);
/* Release the circuit and all simulator-owned device state. */
void cd_destroy(cd_circuit *c);
/* Append a node, returning its zero-based ID or -1. inputs=0 selects default.
   initial is a logic level (shared open/closed actuator for any SWITCH).
   SWITCH2 and SWITCH3 route 2 or 3 independent inputs to matching outputs when
   closed; open terminals are isolated and may be biased by external pulls. LED has one observed
   input and no driving output. rate is CLOCK Hz, RESISTOR ohms, CAPACITOR farads (otherwise
   ignored). CLOCK accepts 0..999e6 Hz (0 stops it). Logic inputs include VCC/GND. LED2 uses rate as
   a colour index (0..7): red, green, yellow, ultra violet, warm white, white, orange, blue. */
int cd_add(cd_circuit *c, cd_type type, unsigned inputs, bool initial, double rate);
/* Electrical wires are bidirectional. Multiple wires may meet at a terminal. */
bool cd_connect(cd_circuit *c, unsigned source, unsigned output, unsigned target, unsigned input);
/* Join two terminals after validating the endpoints and checking for duplicates. */
bool cd_join(cd_circuit *c, unsigned a, bool a_output, unsigned a_pin, unsigned b, bool b_output,
             unsigned b_pin);
/* Terminal voltage relative to GND. Check cd_is_floating for unreferenced nets. */
bool cd_get_voltage(const cd_circuit *c, unsigned node, bool output, unsigned pin, double *volts);
/* Check whether a resolved terminal belongs to a floating net. */
bool cd_is_floating(const cd_circuit *c, unsigned node, bool output, unsigned pin);
/* Ground-reference section for a terminal in the current solved topology.
   Open contacts remain separate; passive devices can carry a reference.
   Returns -1 before reset or for an invalid terminal. Section IDs are transient,
   0..CD_MAX_NODES*CD_PIN_STRIDE-1; never persist them. Unlike floating state,
   this specifically reports a GROUND reference, independent of driver state. */
/* Current conductive-net ID, independent of reference/voltage; transient. */
int cd_terminal_net(const cd_circuit *,unsigned node,bool output,unsigned pin);
/* Return the electrical ground section associated with a terminal. */
int cd_ground_section(const cd_circuit *, unsigned node, bool output, unsigned pin,
                      bool *grounded);
/* Header pins are bidirectional terminals, addressed as input pins (0-based). */
unsigned cd_dip_positions(cd_type type);
/* Bit p closes only contact p. All contacts are bidirectional, no shared bus. */
bool cd_dip_configure(cd_circuit *, unsigned node, unsigned closed_mask);
/* Read the current DIP switch position bitmask. */
bool cd_dip_mask(const cd_circuit *, unsigned node, unsigned *closed_mask);
/* Bussed networks: common input pin 0 (physical 1), branch outputs 0..N-1
   (physical 2..N+1). All terminals are electrically bidirectional. */
unsigned cd_isolated_resistors(cd_type);
/* Return the element count of a supported resistor component. */
unsigned cd_resistor_elements(cd_type type);
/* Test whether the component is a resistor. */
bool cd_is_resistor(cd_type type);
/* Return the pin count of the specified header. */
unsigned cd_header_pins(cd_type type);
/* Set the simulated header configuration. */
bool cd_header_configure(cd_circuit *c, unsigned node, unsigned jumpers);
/* Read the current header jumper bitmask. */
bool cd_header_jumpers(const cd_circuit *c, unsigned node, unsigned *jumpers);
/* Return the component type, or CD_TYPES for an invalid node. */
cd_type cd_node_type(const cd_circuit *c, unsigned node);
/* PWR is an ideal signed supply, default +5 V. Reset after changing it.
   Valid range is -20..+20 V. Ordinary logic outputs remain 0/5 V; CLOCK has its own setting. */
bool cd_power_configure(cd_circuit *c, unsigned node, double volts);
/* Read the configured voltage of a power source. */
bool cd_power_voltage(const cd_circuit *c, unsigned node, double *volts);
/* Pin-powered CLOCK: explicitly pass inputs=3 to cd_add, with EN=0, V+=1, GND=2.
   Output connects to V+ during HIGH and GND during LOW. Missing supplies stop it.
   CLOCK inputs=0/1 retain the legacy API's independent 0/5 V output model. */
bool cd_clock_powered(const cd_circuit *c, unsigned node);
/* Live frequency update: retain elapsed time, captures and other device state.
   Preserve this clock's fractional half-cycle phase; zero stops its edges. */
bool cd_clock_frequency(cd_circuit *c, unsigned node, double hz);
/* Change R/C/L value live (ohms/farads/henries). Retains time, capacitor voltage,
   inductor current and
   scheduled device state. No reset required; next step solves the new network. */
/* Potentiometer position: 0 at A, 1 at B. Live, does not restart time. */
bool cd_potentiometer_position(cd_circuit *c, unsigned node, double position);
/* Copy the configured potentiometer parameters to the caller. */
bool cd_potentiometer_parameters(const cd_circuit *c, unsigned node, double *position);
/* LED8/display channels have individual LED junctions and a common cathode. */
double cd_segment_brightness(const cd_circuit *c, unsigned node, unsigned segment);
/* Change the value of a supported passive component. */
bool cd_passive_value(cd_circuit *c, unsigned node, double value);
/* Legacy one-input CLOCK output HIGH voltage, default +5 V; LOW remains 0 V. Reset afterwards.
   Range -20..+20 V, independent of its frequency and EN input voltage. */
bool cd_clock_output_configure(cd_circuit *c, unsigned node, double high_volts);
/* Read the configured high-level voltage of the clock output. */
bool cd_clock_output_voltage(const cd_circuit *c, unsigned node, double *high_volts);
/* Configure a physical LED snapshot; amps and ohms use SI units. Reset afterwards. */
bool cd_led_configure(cd_circuit *c, unsigned node, double forward_volts, double max_amps,
                      double series_ohms);
/* Copy the configured LED parameters to the caller. */
bool cd_led_parameters(const cd_circuit *c, unsigned node, double *forward_volts, double *max_amps,
                       double *series_ohms);
/* Calculate the LED brightness from the accepted branch current. */
double cd_led_brightness(const cd_circuit *c, unsigned node); /* 0..1, current/rated current */
bool cd_led_failed(const cd_circuit *c, unsigned node);
/* Return the node associated with the most recent electrical fault. */
int cd_fault_node(const cd_circuit *c); /* -1 for faults without a specific component */
/* Signed meter reading: volts (+ minus -), or amps (+ to -). */
typedef enum { CD_METER_INSTANT, CD_METER_AC_RMS, CD_METER_TOTAL_RMS } cd_meter_mode;
/* Set the simulated meter configuration. */
bool cd_meter_configure(cd_circuit *,unsigned,cd_meter_mode,double span);
/* Copy the configured meter parameters to the caller. */
bool cd_meter_parameters(const cd_circuit *,unsigned,cd_meter_mode *,double *span);
/* Read the meter's current value before AC averaging. */
bool cd_meter_instantaneous(const cd_circuit *,unsigned,double *);
/* Return the meter value using its selected measurement mode. */
bool cd_meter_reading(const cd_circuit *c, unsigned node, double *value);
/* Signed branch current (+ to -) for R, C, LED2 and meters. */
bool cd_component_current(const cd_circuit *c, unsigned node, double *amps);
/* Editor/CLI enable this rule. Legacy C clients retain the previous default (false).
   Changing it requires cd_reset before simulation. */
void cd_require_ground(cd_circuit *c, bool required);
/* Validate and reset after constructing or changing topology. */
bool cd_reset(cd_circuit *c);
/* Reset all state and select whether ideal supply/digital sources are energised.
   Configured voltages/models are unchanged. A depowered reset clears stored
   charge; this is STOP/RESET, not a physical power-off discharge transient. */
bool cd_reset_power(cd_circuit *c, bool powered);
/* Compatibility no-op: removed game devices never invoke callbacks. */
void cd_callbacks(cd_circuit *c, cd_query_fn query, cd_command_fn command, void *context);
/* Set a manual switch closed/open. For PUSH_NO/PUSH_NC, value means pressed;
   reset releases the button. Operating a contact does not change its saved rest state. */
bool cd_set_input(cd_circuit *c, unsigned node, bool value);
/* dt=0 settles combinational gates. Positive dt advances simulation. */
bool cd_step(cd_circuit *c, double dt);
/* Optional substep budget. A failed call may have advanced part of the interval. */
bool cd_step_limited(cd_circuit *c, double seconds, unsigned *remaining_steps);
/* Next recommended chunk, in simulated seconds; use for responsive high-frequency UI.
   cd_step still integrates every edge, so large dt at MHz rates can be expensive. */
double cd_step_quantum(const cd_circuit *c);
/* SCOPE and LED expose observed pin 0; LED8 and DISPLAY7 expose observations 0..7.
   These observations cannot drive wires. */
bool cd_get_output(const cd_circuit *c, unsigned node, unsigned output, bool *value);
/* Oscilloscope acquisition is session state, cleared by reset. Auto is free-running.
   Samples are simulated seconds and volts; NAN denotes a floating input. */
#define CD_SCOPE_SAMPLES 256
typedef enum { CD_SCOPE_AUTO, CD_SCOPE_NORMAL, CD_SCOPE_SINGLE } cd_scope_mode;
typedef struct {
    double time, voltage;
} cd_scope_sample;
typedef struct {
    cd_scope_mode mode;
    double level, span;
    double resolution; /* largest solver observation gap since configure/re-arm */
    bool falling, held, capturing;
    unsigned count;
} cd_scope_info;
/* Set the simulated oscilloscope configuration. */
bool cd_scope_configure(cd_circuit *c, unsigned node, cd_scope_mode mode, double level,
                        bool falling, double span);
/* Set whether the scope holds its current capture. */
bool cd_scope_hold(cd_circuit *c, unsigned node, bool hold);
/* Arm the scope for a new triggered capture. */
bool cd_scope_arm(cd_circuit *c, unsigned node);
/* Read the oscilloscope into caller-provided storage. */
unsigned cd_scope_read(const cd_circuit *c, unsigned node, cd_scope_sample *samples,
                       unsigned capacity, cd_scope_info *info);
/* Passive eight-channel digital transition capture, recorded at solver boundaries.
   Missing channels are explicit; states are packed two bits per slot: LOW/HIGH/X/Z.
   Captures and cursors are runtime data, not saved simulation checkpoints. */
#define CD_ANALYSER_CHANNELS 8
#define CD_ANALYSER_EVENTS 4096
typedef struct { unsigned node,pin;bool output,connected,floating; } cd_analyser_channel;
typedef struct { double time; unsigned short states; unsigned char missing; } cd_analyser_event;
typedef struct {
 bool running,triggered,overflow;
 unsigned count,mode,trigger_channel; /* mode: 0 free, 1 single rising, 2 single falling */
 double span,now,trigger_time,resolution;
} cd_analyser_info;
/* Set the simulated analyser configuration. */
bool cd_analyser_configure(cd_circuit *,const cd_analyser_channel[8],unsigned mode,unsigned trigger_channel,double span);
/* Arm the logic analyser for a new capture. */
bool cd_analyser_arm(cd_circuit *);
/* Stop the active analyser. */
void cd_analyser_stop(cd_circuit *);
/* Read the analyser into caller-provided storage. */
unsigned cd_analyser_read(const cd_circuit *,cd_analyser_event *,unsigned capacity,cd_analyser_info *);
/* Return the packed scope waveform collected by the runtime. */
uint64_t cd_scope_wave(const cd_circuit *c, unsigned node);
/* Measured rising-edge period; zero until measured or after two periods with no new edge. */
double cd_scope_period(const cd_circuit *c, unsigned node);
/* Return the number of nodes in the circuit. */
unsigned cd_node_count(const cd_circuit *c);
/* Return the current simulator error message. */
const char *cd_error(const cd_circuit *c);
/* LG1 text format, independent of game maps. Load validates and resets.
   Files contain topology and initial settings, not a live runtime snapshot. */
cd_circuit *cd_load(const char *path, char *error, size_t capacity);
/* Read at the current position. Caller owns the stream; it is never closed. */
cd_circuit *cd_load_stream(FILE *stream, char *error, size_t capacity);
/* Serialise the circuit to LG1 and atomically replace the destination. */
bool cd_save(const cd_circuit *c, const char *path);
#ifdef __cplusplus
}
#endif
#endif
