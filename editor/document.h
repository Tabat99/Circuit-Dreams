/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Editor document structures and schematic editing API. */
#ifndef CD_EDITOR_DOCUMENT_H
#define CD_EDITOR_DOCUMENT_H
#include "circuit_dreams.h"
#include "design_title.h"
typedef struct EdAudioFile EdAudioFile;
#define ED_PATH_MAX 1024
#define ED_NOTE_LINES 8
#define ED_NOTE_BYTES 96
#define ED_NOTE_TEXT 4096 /* UTF-8 bytes, excluding the terminating NUL. */
#define ED_HISTORY 32
#define ED_MIN_NODES 64
#define ED_MIN_WIRES 128
#define ED_DEFAULT_NODES 128
#define ED_DEFAULT_WIRES 512
typedef struct { unsigned nodes, wires; } EdLimits;
EdLimits ed_limits_current(void);
EdLimits ed_limits_parse(const char *settings);
bool ed_limits_set(EdLimits limits);
bool ed_limits_check(unsigned nodes, unsigned wires, char *error, size_t cap);
#define ED_LIMITS_HINT "Change limits in PREFS > Nodes & Wires."
#define ED_MAX_BUSES 32
#define ED_BUS_MEMBERS 256
#define ED_WIRE_POINTS 32
#define ED_WIRE_VERTICES (2 * ED_WIRE_POINTS + 4)
typedef struct {
    float x, y;
} EdPoint;
typedef struct {
    cd_type type;
    bool text_overbars; /* Slash markup in displayed text; editors retain source. */
    char designator[16]; /* Prefix (1-2 letters) + positive unsigned number, or empty. */
    unsigned rail_id, power_id, ground_id;
    char rail_label[48];
    char net_label[48];
    bool net_tag; /* false: on-wire text; true: outlined tag */
    bool rail_managed, rail_external, rail_default;
    unsigned meter_mode;
    double meter_span;
    EdAudioFile *audio_file;
    double audio_volume;
    bool audio_mute,audio_loop,audio_autoplay;
    unsigned audio_demo;
    bool ac_rms; /* Editor entry/display units; core always stores peak volts. */
    cd_ac_model ac;
    cd_transformer_model transformer;
    cd_logic_model logic;
    cd_diode_model diode;
    cd_timer_model timer;
    cd_eeprom_model eeprom;
    double crystal_min, crystal_max;
    cd_crystal_model crystal;
    cd_flipflop_model ff;
    cd_transistor_model transistor;
    unsigned parallel_cs;
    unsigned memory_id, memory_revision;
    unsigned inputs;
    char notes[ED_NOTE_LINES][ED_NOTE_BYTES + 1];
    char note_text[ED_NOTE_TEXT + 1];
    unsigned note_alignment; /* 0 left, 1 centre, 2 right */
    bool note_borderless;
    bool section_box; /* Visual NOTE variant; no pins or simulation behaviour. */
    float section_width, section_height;
    unsigned section_style, section_colour; /* 0 dots / white; bounded palettes. */
    unsigned note_size; /* 0 normal, 1 double, 2 triple, 3 quadruple */
    unsigned jumpers;   /* bit p connects header pins p and p+1 */
    bool initial;
    double rate;
    double pot_position; /* 0 A end, 1 B end */
    double supply; /* PWR voltage or CLOCK HIGH output voltage, default +5 V */
    cd_scope_mode scope_mode;
    double scope_level, scope_span; /* V and simulated seconds; persistent settings only */
    bool scope_manual;
    double scope_volts_per_div, scope_centre; /* display only; four vertical divisions */
    bool scope_falling;
    float x, y;
    unsigned increment_unit; /* R/K/M=0..2; F/uF/nF/pF=3..6 */
    unsigned rotation;       /* clockwise quarter turns, 0..3 */
    char model[48];
    double led_vf, led_max, led_rs; /* saved LED model snapshot, SI units */
    unsigned mirror;                /* screen-space reflections: 1 horizontal (X), 2 vertical (Y) */
    unsigned bus_anchor; /* Reserved JUNCTION endpoint, bus declaration id. */
    unsigned bus_segment, bus_member;
    double bus_fraction;
    int bus_side;
} EdNode;
typedef struct {
    unsigned source, output, target, input;
    unsigned flags;      /* bit 0: source is an input; bit 1: target is an output */
    unsigned route_axis; /* 0 automatic, 1 vertical trunk (x), 2 horizontal trunk (y) */
    float route;         /* world coordinate of manually routed trunk */
    unsigned points;
    EdPoint point[ED_WIRE_POINTS]; /* fixed intermediate world-space corners */
    unsigned bus, bus_segment;
} EdWire;
typedef struct {char name[32];unsigned maximum;} EdBus;
typedef struct {char net[48];unsigned bus,member,node,pin;bool terminal,output;} EdAnalyserSlot;
typedef struct {EdAnalyserSlot slot[8];unsigned mode,trigger;double span;} EdAnalyser;
typedef struct {
    unsigned nodes, wires, next_rail_id;
    unsigned next_bus_segment;
    EdBus bus[ED_MAX_BUSES];
    EdAnalyser analyser;
    char title[ED_TITLE_MAX + 1]; /* Printable ASCII; empty for legacy files. */
    char guided_title[73]; /* optional source-template menu title; preserved by Save */
    EdNode node[CD_MAX_NODES];
    EdWire wire[CD_MAX_WIRES];
} EdDocument;
typedef struct { const EdNode *node; unsigned nodes; } EdNodeSpan;
bool ed_bus_valid(const EdDocument *,int *bad_node,char *,size_t);
bool ed_bus_define(EdDocument *,unsigned *id,const char *,unsigned maximum,int *bad_node,char *,size_t);
bool ed_bus_add(EdDocument *,unsigned id,float x,float y,float tx,float ty,unsigned *wire,char *,size_t);
bool ed_bus_entry(EdDocument *,unsigned wire,double fraction,int side,unsigned member,unsigned *node,char *,size_t);
void ed_bus_sync(EdDocument *);
void ed_bus_connection(const EdDocument *,unsigned,float *,float *,float *,float *);
unsigned ed_bus_path(const EdDocument *,const EdWire *,EdPoint[ED_WIRE_VERTICES]);
bool ed_analyser_bus(EdDocument *,unsigned bus,unsigned first,unsigned last,unsigned slot,char *,size_t);
void ed_analyser_channels(const EdDocument *,cd_analyser_channel[8]);
void ed_bus_prune(EdDocument *);
bool ed_memory_sync(EdDocument *, cd_circuit *);
bool ed_memory_clone(EdNode *);
/* At a safe boundary, list every surviving document (including history and
   clipboard). Runtime identities are also kept. Unlisted stores are invalidated.
   Returns the number reclaimed; allocation failure retains all stores. */
size_t ed_memory_collect(const EdNodeSpan *roots, size_t count, const cd_circuit *runtime);
void ed_note_text(const EdNode *node, char text[ED_NOTE_TEXT + 1]);
const EdNode *ed_rail_find(const EdDocument *doc, unsigned id);
void ed_rail_name(const EdDocument *doc, unsigned id, char *text, size_t cap);
bool ed_rails_compatible(const EdDocument *doc, const EdNode *device, unsigned power,
                         unsigned ground);
bool ed_pick_rails(const EdDocument *doc, const EdNode *device, unsigned *power, unsigned *ground);
bool ed_place(EdDocument *doc, cd_type type, float x, float y, char *error, size_t capacity);
bool ed_assign_rails(EdDocument *doc, unsigned node, unsigned power, unsigned ground);
unsigned ed_inputs(cd_type type);
unsigned ed_outputs(cd_type type);
bool ed_variable(cd_type type);
bool ed_gate_inputs(EdDocument *doc, unsigned node, unsigned signals, char *error, size_t capacity);
bool ed_available(cd_type type);
bool ed_parse_value(cd_type type, const char *text, double *value);
unsigned ed_value_unit(cd_type type, double value);
void ed_format_value(cd_type type, double value, char *text, size_t capacity);
bool ed_join(EdDocument *doc, unsigned a, bool a_output, unsigned a_pin, unsigned b, bool b_output,
             unsigned b_pin, char *error, size_t capacity);
cd_circuit *ed_build(const EdDocument *doc, char *error, size_t cap);
/* Independent inspection runtime; leaves persistent-memory revision tracking alone. */
cd_circuit *ed_build_inspection(const EdDocument *doc, char *error, size_t cap);
cd_circuit *ed_build_powered(const EdDocument *doc, bool powered, char *error, size_t cap);
/* Convert old one-input clocks into three-input clocks with explicit rail sources.
   Reuses matching PWR/GND nodes where possible; original node IDs stay unchanged. */
bool ed_migrate_clocks(EdDocument *doc, char *error, size_t capacity);
bool ed_property_power(EdDocument *doc, char *error, size_t capacity);
bool ed_audio_import(EdNode*,const void*,size_t,char*,size_t);
const unsigned char *ed_audio_bytes(const EdNode*,size_t*);
void ed_audio_collect(const EdNodeSpan *,size_t);
void ed_audio_clear(void);
bool ed_add(EdDocument *doc, cd_type type, float x, float y);
/* Split an automatic/single-trunk wire; segment=0..2, axis=1(x)/2(y).
   The new junction ID is returned; routes on both sides retain their geometry. */
bool ed_split_wire(EdDocument *doc, unsigned wire, float x, float y, unsigned segment,
                   unsigned axis, float trunk, unsigned *junction, char *error, size_t capacity);
bool ed_split_wire_path(EdDocument *, unsigned wire, float x, float y, unsigned segment,
                        const EdPoint *path, unsigned vertices, unsigned *junction, char *error,
                        size_t capacity);
bool ed_connect(EdDocument *doc, unsigned source, unsigned output, unsigned target, unsigned input,
                char *error, size_t cap);
void ed_delete(EdDocument *doc, unsigned node);
void ed_unplug(EdDocument *doc, unsigned node, bool output, unsigned pin);
void ed_disconnect(EdDocument *doc, unsigned node, unsigned pin);
bool ed_load(EdDocument *doc, const char *path, char *error, size_t cap);
/* Same validated, transactional loader for embedded LG1 data. CRLF is accepted.
   Does not modify doc on failure. The byte count excludes any terminating NUL. */
bool ed_load_bytes(EdDocument *,const void *bytes,size_t size,char *error,size_t cap);
/* Recovery permits duplicate designators in unfinished designs. */
bool ed_save_recovery(const EdDocument *, const char *, const char *, char *, size_t);
bool ed_save(const EdDocument *doc, const char *path, char *error, size_t cap);

/* Runtime failures that may be retained while editing an unfinished circuit. */
bool ed_editable_fault(const cd_circuit *c);
#endif
