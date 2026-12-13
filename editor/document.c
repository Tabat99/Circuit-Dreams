/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Schematic editing, conversion to a simulator circuit, and LG1 file I/O. */
#include "../src/record_scan.h"
#include "document.h"
#include "scope_scale.h"
#include "designators.h"
#include "note_text.h"
#include <limits.h>
#include "defaults.h"
#include "../src/logic_model_io.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <errno.h>
#include <ctype.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#endif
#include "../src/atomic_save.h"
#include "eeprom_storage.h"
#include "../src/audio_io.h"
#include "audio_storage.h"
/* Copy the error message for the caller and return false. */
static bool bad(char *error, size_t cap, const char *s) {
    if (error && cap)
        snprintf(error, cap, "%s", s);
    return false;
}
static EdLimits ed_limits = {ED_DEFAULT_NODES, ED_DEFAULT_WIRES};

/* Return the active limits for editor nodes and wires. */
EdLimits ed_limits_current(void) {
    return ed_limits;
}

/* Set the requested limits value. */
bool ed_limits_set(EdLimits limits) {
    if (limits.nodes < ED_MIN_NODES || limits.nodes > CD_MAX_NODES ||
        limits.wires < ED_MIN_WIRES || limits.wires > CD_MAX_WIRES)
        return false;
    ed_limits = limits;
    return true;
}

/* Reject a schematic that exceeds the active node or wire limit. */
bool ed_limits_check(unsigned nodes, unsigned wires, char *error, size_t cap) {
    bool too_many_nodes = nodes > ed_limits.nodes;
    bool too_many_wires = wires > ed_limits.wires;
    if (!too_many_nodes && !too_many_wires)
        return true;
    if (error && cap)
        snprintf(error, cap, "%s limit reached. Needs %u nodes, %u wires.",
                 too_many_nodes && too_many_wires ? "Node and wire" :
                 too_many_nodes ? "Node" : "Wire", nodes, wires);
    return false;
}

/* Parse the limits from its stored form. */
EdLimits ed_limits_parse(const char *settings) {
    EdLimits limits = {ED_DEFAULT_NODES, ED_DEFAULT_WIRES};
    bool section = false;
    for (const char *line = settings; line && *line; ) {
        const char *end = strchr(line, '\n');
        size_t size = end ? (size_t)(end - line) : strlen(line);
        char text[96];
        if (size < sizeof text) {
            memcpy(text, line, size);
            text[size] = 0;
            char *p = text;
            while (isspace((unsigned char)*p)) ++p;
            char *tail = p + strlen(p);
            while (tail > p && isspace((unsigned char)tail[-1])) *--tail = 0;
            if (*p == '[')
                section = !strcmp(p, "[Nodes & Wires]");
            else if (section) {
                unsigned value;
                char extra;
                // Limit the conversion width so malformed input cannot overflow.
                if (cd_record_scan(p, "MaxNodes = %4u %c", &value, &extra) == 1 &&
                    value >= ED_MIN_NODES && value <= CD_MAX_NODES)
                    limits.nodes = value;
                if (cd_record_scan(p, "MaxWires = %4u %c", &value, &extra) == 1 &&
                    value >= ED_MIN_WIRES && value <= CD_MAX_WIRES)
                    limits.wires = value;
            }
        }
        line = end ? end + 1 : NULL;
    }
    return limits;
}
#include "bus_model.h"
/* Copy the effective note text, including fallback to older note fields. */
void ed_note_text(const EdNode *n, char text[ED_NOTE_TEXT + 1]) {
    size_t length; text[0]=0;
    if(!nt_text_length(n->note_text,sizeof n->note_text,true,&length))return;
    if(length){memcpy(text,n->note_text,length+1);return;}
    unsigned last=0;bool any=false;
    for(unsigned row=0;row<ED_NOTE_LINES;row++) {
        if(!nt_text_length(n->notes[row],sizeof n->notes[row],false,NULL))return;
        if(*n->notes[row]){last=row;any=true;}
    }
    size_t used=0;
    if(any)for(unsigned row=0;row<=last;row++) {
        size_t bytes=strlen(n->notes[row]);
        if(bytes+(row?1u:0u)>ED_NOTE_TEXT-used){text[0]=0;return;}
        if(row)text[used++]='\n';
        memcpy(text+used,n->notes[row],bytes);used+=bytes;text[used]=0;
    }
}
/* Check whether the notes meets its limits. */
static bool notes_valid(const EdNode *n) {
    if (n->section_box && (n->type!=CD_NOTE || !isfinite(n->section_width) ||
        !isfinite(n->section_height) || n->section_width<64 || n->section_width>200000 ||
        n->section_height<64 || n->section_height>200000 || n->section_style>3 ||
        n->section_colour>7 || n->rotation || n->mirror)) return false;
    if (!n->section_box && (n->section_width || n->section_height || n->section_style || n->section_colour)) return false;
    if (n->note_alignment > 2 || (n->type != CD_NOTE && n->note_alignment))
        return false;
    if (n->type != CD_NOTE && n->note_borderless)
        return false;
    if (n->note_size > 3 || (n->type != CD_NOTE && n->note_size))
        return false;
    if (!nt_text_length(n->note_text,sizeof n->note_text,true,NULL) ||
        (*n->note_text && n->type != CD_NOTE))return false;
    for (unsigned row = 0; row < ED_NOTE_LINES; row++) {
        const char *s = n->notes[row];
        if (!nt_text_length(s, ED_NOTE_BYTES + 1, false, NULL))
            return false;
        if (*s && n->type != CD_NOTE &&
            (!cd_header_pins(n->type) || row >= cd_header_pins(n->type)))
            return false;
    }
    return true;
}
/* Convert an ASCII hexadecimal digit to its numeric value. */
static int note_hex(unsigned char c) {
    return c >= '0' && c <= '9'   ? c - '0'
           : c >= 'a' && c <= 'f' ? c - 'a' + 10
           : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                  : -1;
}
/* Decode the note into its display representation. */
static bool note_decode(char *dest, const char *hex, bool multiline) {
    size_t len = strlen(hex);
    if (!len || len > 2 * ED_NOTE_BYTES || len % 2)
        return false;
    for (size_t i = 0; i < len; i += 2) {
        int a = note_hex((unsigned char)hex[i]), b = note_hex((unsigned char)hex[i + 1]);
        if (a < 0 || b < 0 ||
            (a * 16 + b < 32 && !(multiline && (a * 16 + b == 10 || a * 16 + b == 9))) ||
            a * 16 + b == 127)
            return false;
        dest[i / 2] = (char)(a * 16 + b);
    }
    dest[len / 2] = 0;
    return true;
}
/* Metadata integers are decimal only, with no scanf narrowing/wraparound. */
static bool note_number(const char **cursor,unsigned *value) {
    const unsigned char *p=(const unsigned char *)*cursor;
    while(*p==' '||*p=='\t')p++;
    if(*p<'0'||*p>'9')return false;
    unsigned number=0;
    do{unsigned digit=*p++-'0';if(number>(UINT_MAX-digit)/10)return false;number=number*10+digit;}while(*p>='0'&&*p<='9');
    if(*p!=' '&&*p!='\t')return false;
    *cursor=(const char *)p;*value=number;return true;
}
/* Parse the identifiers and encoded text in a note record. */
static bool note_record(const char *record,unsigned *id,unsigned *index,char hex[2*ED_NOTE_BYTES+2]) {
    if(!note_number(&record,id)||!note_number(&record,index))return false;
    while(*record==' '||*record=='\t')record++;
    size_t bytes=0;while(record[bytes]&&!isspace((unsigned char)record[bytes])){
        if(bytes>=2*ED_NOTE_BYTES)return false;
        hex[bytes]=record[bytes];bytes++;
    }
    hex[bytes]=0;record+=bytes;
    while(*record&&isspace((unsigned char)*record))record++;
    return bytes&&!*record;
}
/* Write the notes. */
static bool notes_write(FILE *f, unsigned id, const EdNode *n) {
    if (n->type == CD_NOTE) {
        if(n->section_box && fprintf(f,"# editor-section %u %.3f %.3f %u %u\n",id,
            n->section_width,n->section_height,n->section_style,n->section_colour)<0) return false;
        if (fprintf(f, "# editor-note-align %u %u\n", id, n->note_alignment) < 0)
            return false;
        if (fprintf(f, "# editor-note-border %u %u\n", id, !n->note_borderless) < 0)
            return false;
        if (fprintf(f, "# editor-note-size %u %u\n", id, n->note_size + 1) < 0)
            return false;
        char value[ED_NOTE_TEXT + 1];
        ed_note_text(n, value);
        size_t len = strlen(value);
        for (size_t offset = 0; offset < len; offset += ED_NOTE_BYTES) {
            if (fprintf(f, "# editor-note-text %u %zu ", id, offset) < 0)
                return false;
            for (size_t i = offset; i < len && i < offset + ED_NOTE_BYTES; i++)
                if (fprintf(f, "%02x", (unsigned char)value[i]) < 0)
                    return false;
            if (fputc('\n', f) == EOF)
                return false;
        }
        return true;
    }
    for (unsigned row = 0; row < ED_NOTE_LINES; row++)
        if (*n->notes[row]) {
            if (fprintf(f, "# editor-note %u %u ", id, row) < 0)
                return false;
            for (const unsigned char *p = (const unsigned char *)n->notes[row]; *p; p++)
                if (fprintf(f, "%02x", *p) < 0)
                    return false;
            if (fputc('\n', f) == EOF)
                return false;
        }
    return true;
}
/* Check whether the increment meets its limits. */
static bool increment_valid(const EdNode *n) {
    if (n->type == CD_INDUCTOR)
        return n->increment_unit >= 10 && n->increment_unit <= 13;
    if (cd_is_resistor(n->type))
        return n->increment_unit <= 2;
    if (n->type == CD_CAPACITOR || n->type == CD_CAPACITOR_POL)
        return n->increment_unit >= 3 && n->increment_unit <= 6;
    return n->increment_unit == 0;
}
/* Return the default number of input terminals for a component type. */
unsigned ed_inputs(cd_type t) {
    return cd_type_default_inputs(t);
}
/* Return the number of output terminals for a component type. */
unsigned ed_outputs(cd_type t) {
    return cd_type_outputs(t);
}
/* Check whether the  is available. */
bool ed_available(cd_type t) {
    return cd_type_available(t);
}
/* Parse the value from its stored form. */
bool ed_parse_value(cd_type t, const char *text, double *value) {
    if (t == CD_INDUCTOR) {
        char *end;
        double v = strtod(text, &end);
        if (end == text || !isfinite(v))
            return false;
        while (*end == ' ')
            end++;
        double scale = !strcmp(end, "H") || !*end ? 1
                       : !strcmp(end, "mH")       ? 1e-3
                       : !strcmp(end, "uH")       ? 1e-6
                       : !strcmp(end, "nH")       ? 1e-9
                                                  : 0;
        v *= scale;
        if (!scale || v < 1e-9 || v > 1000)
            return false;
        *value = v;
        return true;
    }
    if (!text || !value)
        return false;
    char *end;
    double n = strtod(text, &end);
    if (end == text || !isfinite(n) || n < 0)
        return false;
    while (isspace((unsigned char)*end))
        end++;
    char unit[8];
    size_t len = strlen(end);
    while (len && isspace((unsigned char)end[len - 1]))
        len--;
    if (len >= sizeof unit)
        return false;
    memcpy(unit, end, len);
    unit[len] = 0;
    double factor = 1;
    if (t == CD_CLOCK) {
        if (!len || !strcmp(unit, "Hz") || !strcmp(unit, "hz"))
            factor = 1;
        else if (!strcmp(unit, "kHz") || !strcmp(unit, "KHz") || !strcmp(unit, "khz"))
            factor = 1e3;
        else if (!strcmp(unit, "MHz") || !strcmp(unit, "mhz"))
            factor = 1e6;
        else
            return false;
        n *= factor;
        if (!isfinite(n) || n > 999e6)
            return false;
    } else if (cd_is_resistor(t)) {
        if (!len || !strcmp(unit, "R") || !strcmp(unit, "r"))
            factor = 1;
        else if (!strcmp(unit, "K") || !strcmp(unit, "k"))
            factor = 1e3;
        else if (!strcmp(unit, "M") || !strcmp(unit, "m"))
            factor = 1e6;
        else
            return false;
        n *= factor;
        if (!isfinite(n) || n > 1e12)
            return false;
    } else if ((t == CD_CAPACITOR || t == CD_CAPACITOR_POL)) {
        if (!len || !strcmp(unit, "F"))
            factor = 1;
        else if (!strcmp(unit, "uF") || !strcmp(unit, "UF"))
            factor = 1e-6;
        else if (!strcmp(unit, "nF") || !strcmp(unit, "NF"))
            factor = 1e-9;
        else if (!strcmp(unit, "pF") || !strcmp(unit, "PF"))
            factor = 1e-12;
        else
            return false;
        n *= factor;
        if (!isfinite(n) || n < 1e-15 || n > 1000)
            return false;
    } else
        return false;
    *value = n;
    return true;
}
/* Choose the engineering unit used to display a component value. */
unsigned ed_value_unit(cd_type t, double value) {
    if (t == CD_INDUCTOR)
        return value >= 1 ? 10 : value >= 1e-3 ? 11 : value >= 1e-6 ? 12 : 13;
    if (cd_is_resistor(t))
        return value >= 1e6 ? 2 : value >= 1e3 ? 1 : 0;
    return value >= 1 ? 3 : value >= 1e-6 ? 4 : value >= 1e-9 ? 5 : 6;
}
/* Format the value. */
void ed_format_value(cd_type t, double v, char *text, size_t cap) {
    if (t == CD_INDUCTOR) {
        double factor = v >= 1 ? 1 : v >= 1e-3 ? 1e-3 : v >= 1e-6 ? 1e-6 : 1e-9;
        snprintf(text, cap, "%.5g%s", v / factor,
                 factor == 1      ? "H"
                 : factor == 1e-3 ? "mH"
                 : factor == 1e-6 ? "uH"
                                  : "nH");
        return;
    }
    if (t == CD_CLOCK) {
        double f = v > 999e3 ? 1e6 : v > 999 ? 1000 : 1;
        snprintf(text, cap, "%.4f %s", v / f, f == 1e6 ? "MHz" : f == 1000 ? "kHz" : "Hz");
    } else if (cd_is_resistor(t)) {
        double f = v >= 1e6 ? 1e6 : v >= 1e3 ? 1e3 : 1;
        snprintf(text, cap, "%.9g%s", v / f, f == 1e6 ? "M" : f == 1e3 ? "K" : "R");
    } else if ((t == CD_CAPACITOR || t == CD_CAPACITOR_POL)) {
        double f = v >= 1 ? 1 : v >= 1e-6 ? 1e-6 : v >= 1e-9 ? 1e-9 : 1e-12;
        snprintf(text, cap, "%.9g%s", v / f,
                 f == 1      ? "F"
                 : f == 1e-6 ? "uF"
                 : f == 1e-9 ? "nF"
                             : "pF");
    } else
        snprintf(text, cap, "%.2f", v);
}
/* Check whether a component's input count can be changed. */
bool ed_variable(cd_type t) { return cd_type_variable(t); }
/* Change a variable-input gate's signal count and update its wiring. */
bool ed_gate_inputs(EdDocument *d, unsigned node, unsigned signals, char *error, size_t cap) {
    if (!d || node >= d->nodes || !ed_variable(d->node[node].type) ||
        strcmp(d->node[node].model, "generic") || signals < 2 || signals > 8)
        return bad(error, cap, "Only generic gates allow 2 through 8 signal inputs");
    unsigned old = d->node[node].inputs - 2;
    for (unsigned k = 0; k < d->wires; k++) {
        const EdWire *w = &d->wire[k];
        if ((w->source == node && (w->flags & 1) && w->output >= signals && w->output < old) ||
            (w->target == node && !(w->flags & 2) && w->input >= signals && w->input < old))
            return bad(error, cap, "Disconnect wires from the inputs being removed first");
    }
    for (unsigned k = 0; k < d->wires; k++) {
        EdWire *w = &d->wire[k];
        if (w->source == node && (w->flags & 1) && w->output >= old)
            w->output = signals + w->output - old;
        if (w->target == node && !(w->flags & 2) && w->input >= old)
            w->input = signals + w->input - old;
    }
    d->node[node].inputs = signals + 2;
    return true;
}
/* Check whether a simulator fault still permits schematic editing. */
bool ed_editable_fault(const cd_circuit *c) {
    int node = cd_fault_node(c);
    return (node >= 0 &&
            (cd_led_failed(c, (unsigned)node) ||
             !strncmp(cd_error(c), "Latch timing violation", strlen("Latch timing violation")) ||
             !strncmp(cd_error(c), "Flip-flop timing violation",
                      strlen("Flip-flop timing violation")))) ||
           !strcmp(cd_error(c), "Combinational electrical feedback did not settle");
}
/* Check whether the scope settings meets its limits. */
static bool scope_settings_valid(const EdNode *n) {
    return n->scope_mode >= CD_SCOPE_AUTO && n->scope_mode <= CD_SCOPE_SINGLE &&
           isfinite(n->scope_level) && fabs(n->scope_level) <= 1000000 &&
           isfinite(n->scope_span) && n->scope_span >= 1e-9 && n->scope_span <= 100 &&
           ed_scope_scale_valid(n->scope_volts_per_div,n->scope_centre);
}
/* Create a simulator circuit from a validated editor document. */
static cd_circuit *ed_build_internal(const EdDocument *d, bool powered, bool track_revision,
                                     char *error, size_t cap) {
    if (!d || d->nodes > CD_MAX_NODES || d->wires > CD_MAX_WIRES) {
        bad(error, cap, "Document exceeds circuit limits");
        return NULL;
    }
    if(!ed_bus_valid(d,NULL,error,cap))return NULL;
    if (!ed_limits_check(d->nodes, d->wires, error, cap))
        return NULL;
    cd_circuit *c = cd_create_with_matrix_limit(ed_limits.nodes);
    if (!c) {
        bad(error, cap, "Out of memory");
        return NULL;
    }
    for (unsigned i = 0; i < d->nodes; i++) {
        const EdNode *n = &d->node[i];
        if (!ed_available(n->type)) {
            bad(error, cap, "CMD and QUERY are no longer editor components");
            goto fail;
        }
        if (n->mirror > 3 || n->rotation > 3 || !isfinite(n->x) || !isfinite(n->y) ||
            fabs(n->x) > 100000 || fabs(n->y) > 100000) {
            bad(error, cap, "Invalid node position");
            goto fail;
        }
        if (!notes_valid(n)) {
            if(error&&cap)snprintf(error,cap,"Invalid note on node %u: maximum %u UTF-8 bytes; valid text required",i,(unsigned)ED_NOTE_TEXT);
            goto fail;
        }
        if (!increment_valid(n)) {
            bad(error, cap, "Invalid increment-control settings");
            goto fail;
        }
        if (n->type == CD_SCOPE && !scope_settings_valid(n)) {
            bad(error, cap, "Invalid scope settings");
            goto fail;
        }
        char ref[ED_DESIGNATOR_BYTES];
        if (!memchr(n->designator, 0, sizeof n->designator) ||
            (*n->designator && (ed_ref_category(n->type) < 0 ||
                                !ed_ref_normalize(n->designator, ref)))) {
            bad(error, cap, "Invalid component designator");
            goto fail;
        }
        if (!memchr(n->model, 0, sizeof n->model)) {
            bad(error, cap, "Invalid model name");
            goto fail;
        }
        for (const char *name = n->model; *name; name++)
            if (!isalnum((unsigned char)*name) && *name != '_' && *name != '-') {
                bad(error, cap, "Invalid model name");
                goto fail;
            }
        if (cd_add(c, n->type, n->inputs, n->initial, n->rate) < 0)
            goto engine;
        if((n->type==CD_VOLTMETER||n->type==CD_AMMETER)&&!cd_meter_configure(c,i,(cd_meter_mode)n->meter_mode,n->meter_span))goto engine;
        if(cd_is_audio_device(n->type)){
            if(!cd_audio_configure(c,i,n->audio_volume,n->audio_mute,n->audio_loop,n->audio_autoplay,n->audio_demo))goto engine;
            if(n->audio_demo==4){size_t size;const unsigned char*data=ed_audio_bytes(n,&size);if(!data||!cd_vgm_configure(c,i,data,size))goto engine;}
        }
        if(n->type==CD_AC_SOURCE&&!cd_ac_configure(c,i,&n->ac))goto engine;
        if(n->type==CD_TRANSFORMER&&!cd_transformer_configure(c,i,&n->transformer))goto engine;
        if (n->type == CD_POTENTIOMETER && !cd_potentiometer_position(c,i,n->pot_position)) goto engine;
        if (cd_header_pins(n->type) && !cd_header_configure(c, i, n->jumpers))
            goto engine;
        if (n->type == CD_NET_LABEL && !cd_net_label_configure(c, i, n->net_label))
            goto engine;
        if (n->rail_id && !cd_rail_define(c, i, n->rail_id, n->rail_label))
            goto engine;
        if (n->rail_external && !cd_rail_external(c, i, true))
            goto engine;
        if (n->rail_managed && !cd_rail_assign(c, i, n->power_id, n->ground_id))
            goto engine;
        if (cd_is_transistor(n->type) && !cd_transistor_configure(c, i, &n->transistor))
            goto engine;
        if (cd_is_flipflop(n->type) && !cd_flipflop_configure(c, i, &n->ff))
            goto engine;
        if ((n->type == CD_EEPROM1026 || n->type == CD_MCP7940N || cd_is_parallel(n->type)) && !ed_memory_build(c, i, n, track_revision))
            goto engine;
        if (n->type == CD_CRYSTAL &&
            !cd_crystal_configure(c, i, n->rate, n->crystal_min, n->crystal_max))
            goto engine;
        if(n->type==CD_CRYSTAL&&!cd_crystal_model_configure(c,i,&n->crystal))goto engine;
        if (n->type == CD_NE555 && !cd_timer_configure(c, i, &n->timer))
            goto engine;
        if (cd_is_diode(n->type) && !cd_diode_configure(c, i, &n->diode))
            goto engine;
        if (cd_is_logic(n->type) && !cd_logic_configure(c, i, &n->logic))
            goto engine;
        if (n->type == CD_CLOCK && n->inputs == 1 && !cd_clock_output_configure(c, i, n->supply))
            goto engine;
        if (n->type == CD_PWR && !cd_power_configure(c, i, n->supply))
            goto engine;
        if ((n->type == CD_LED2 || n->type == CD_LED8 || cd_is_display7(n->type)) && !cd_led_configure(c, i, n->led_vf, n->led_max, n->led_rs))
            goto engine;
    }
    for (unsigned i = 0; i < d->wires; i++) {
        const EdWire *w = &d->wire[i];
        if (w->route_axis > 2 || !isfinite(w->route) || fabsf(w->route) > 100000) {
            bad(error, cap, "Invalid wire routing metadata");
            goto fail;
        }
        if (w->points > ED_WIRE_POINTS) {
            bad(error, cap, "Too many wire corners");
            goto fail;
        }
        for (unsigned k = 0; k < w->points; k++)
            if (!isfinite(w->point[k].x) || !isfinite(w->point[k].y) ||
                fabsf(w->point[k].x) > 100000 || fabsf(w->point[k].y) > 100000) {
                bad(error, cap, "Invalid wire corner");
                goto fail;
            }
        if(w->bus)continue;
        if (w->flags > 3 || !cd_join(c, w->source, !(w->flags & 1), w->output, w->target,
                                     (w->flags & 2) != 0, w->input))
            goto engine;
    }
    if (!cd_reset_power(c, powered)) {
        if (!ed_editable_fault(c))
            goto engine;
        /* Keep unfinished feedback circuits editable, with the runtime fault
           visible. Invalid topology and short circuits still reject the edit. */
    }
    /* Reset clears captures; restore the document's observation settings afterwards. */
    for (unsigned i = 0; i < d->nodes; i++) {
        const EdNode *n = &d->node[i];
        if (n->type == CD_SCOPE &&
            !cd_scope_configure(c, i, n->scope_mode, n->scope_level,
                                n->scope_falling, n->scope_span))
            goto engine;
    }
    if (error && cap)
        *error = 0;
    return c;
engine:
    bad(error, cap, cd_error(c));
fail:
    cd_destroy(c);
    return NULL;
}
/* Build an editor document with the requested powered state. */
cd_circuit *ed_build_powered(const EdDocument *d, bool powered, char *error, size_t cap) {
    return ed_build_internal(d, powered, true, error, cap);
}
/* Build an independent circuit for diagnostics without updating document revisions. */
cd_circuit *ed_build_inspection(const EdDocument *d, char *error, size_t cap) {
    return ed_build_internal(d, true, false, error, cap);
}
/* Build a simulator circuit from the current editor document. */
cd_circuit *ed_build(const EdDocument *d, char *error, size_t cap) {
    return ed_build_powered(d, true, error, cap);
}
/* Append an editor component with the defaults for its type. */
bool ed_add(EdDocument *d, cd_type t, float x, float y) {
    if (!d || !ed_available(t) || d->nodes == CD_MAX_NODES)
        return false;
    EdNode n = {0};
    n.type = t;
    n.audio_volume=.15;n.audio_autoplay=true;
    n.text_overbars = true;
    ed_model_apply(&n, ed_model_find(t, "generic"), false);
    if (t == CD_SCOPE) {
        n.scope_mode = CD_SCOPE_AUTO;
        n.scope_volts_per_div = 2.5;
        n.scope_centre = 0;
        n.scope_manual = false;
        n.scope_level = 2.5;
        n.scope_span = .1;
        n.scope_falling = false;
    }
    if ((t == CD_EEPROM1026 || t == CD_MCP7940N || cd_is_parallel(t)) && !ed_memory_clone(&n))
        return false;
    if (t == CD_NET_LABEL) {
        unsigned suffix = 1;
        bool used;
        do {
            snprintf(n.net_label, 48, "NET_%u", suffix++);
            used = false;
            for (unsigned k = 0; k < d->nodes; k++)
                used |=
                    d->node[k].type == CD_NET_LABEL && !strcmp(d->node[k].net_label, n.net_label);
        } while (used);
    }
    n.x = x;
    n.y = y;
    if (cd_is_power_rail(t) || cd_is_ground_rail(t)) {
        if (d->next_rail_id == 0)
            d->next_rail_id = 1;
        if (d->next_rail_id == ~0u)
            return false;
        n.rail_id = d->next_rail_id++;
        char base[32];
        if (cd_is_power_rail(t))
            snprintf(base, sizeof base, "%+.4gV", n.supply);
        else
            strcpy(base, "GROUND");
        for (unsigned suffix = 1;; suffix++) {
            if (suffix == 1)
                snprintf(n.rail_label, sizeof n.rail_label, "%s", base);
            else
                snprintf(n.rail_label, sizeof n.rail_label, "%s_%u", base, suffix);
            bool duplicate = false;
            for (unsigned k = 0; k < d->nodes; k++)
                duplicate |= !strcmp(d->node[k].rail_label, n.rail_label);
            if (!duplicate)
                break;
        }
    }
    d->node[d->nodes++] = n;
    if (ed_ref_category(t) >= 0 && !ed_ref_next(d, d->nodes - 1, NULL, 0)) {
        memset(&d->node[--d->nodes], 0, sizeof d->node[0]);
        return false;
    }
    return true;
}
/* Find the matching rail. */
const EdNode *ed_rail_find(const EdDocument *d, unsigned id) {
    if (!d || !id)
        return NULL;
    for (unsigned n = 0; n < d->nodes; n++)
        if (d->node[n].rail_id == id)
            return &d->node[n];
    return NULL;
}
/* Return the name used for the rail. */
void ed_rail_name(const EdDocument *d, unsigned id, char *text, size_t cap) {
    const EdNode *rail = ed_rail_find(d, id);
    if (rail)
        snprintf(text, cap, "%s", rail->rail_label);
    else if (id)
        snprintf(text, cap, "MISSING #%u", id);
    else
        snprintf(text, cap, "Not assigned");
}
/* Test whether a power and ground pair can supply the component. */
bool ed_rails_compatible(const EdDocument *d, const EdNode *n, unsigned power, unsigned ground) {
    const EdNode *p = ed_rail_find(d, power), *g = ed_rail_find(d, ground);
    if (n->type == CD_SUPPLY_TAP)
        return p && cd_is_power_rail(p->type);
    if (n->type == CD_GROUND_TAP)
        return g && cd_is_ground_rail(g->type);
    if (!p || !g || !cd_is_power_rail(p->type) || !cd_is_ground_rail(g->type))
        return false;
    if (p->type==CD_POWER_MARKER) return true; /* Voltage is checked live by the engine. */
    double v = p->supply;
    if(cd_audio_rails(n->type))return v>=(cd_is_opamp(n->type)?cd_opamp_spec(n->type)->vmin:n->type==CD_LM386?4:4.5)&&v<=(cd_is_opamp(n->type)?cd_opamp_spec(n->type)->vmax:n->type==CD_LM386?12:5.5);
    if(n->type==CD_NOT && n->logic.analogue_unbuffered)return v>=2&&v<=6;
    if (n->type == CD_I2CMASTER)
        return v > 0 && v <= 20;
    if (n->type == CD_CLOCK)
        return fabs(v) >= .000001 && fabs(v) <= 40;
    double low = cd_is_logic(n->type)                                   ? n->logic.vmin
                 : (n->type == CD_EEPROM1026 || n->type == CD_MCP7940N) ? n->eeprom.vmin
                 : n->type == CD_NE555                                  ? n->timer.vmin
                                                                        : 4.5,
           high = cd_is_logic(n->type)                                   ? n->logic.vmax
                  : (n->type == CD_EEPROM1026 || n->type == CD_MCP7940N) ? n->eeprom.vmax
                  : n->type == CD_NE555                                  ? n->timer.vmax
                                                                         : 5.5;
    return v >= low && v <= high;
}
/* Find a suitable power and ground pair for a component. */
bool ed_pick_rails(const EdDocument *d, const EdNode *n, unsigned *power, unsigned *ground) {
    double nominal = cd_is_logic(n->type) ? n->logic.vnom : 5;
    double vmin = n->type==CD_NOT&&n->logic.analogue_unbuffered?2:cd_is_opamp(n->type)?cd_opamp_spec(n->type)->vmin:n->type==CD_LM386?4:cd_is_logic(n->type)                                   ? n->logic.vmin
                  : (n->type == CD_CLOCK || n->type == CD_I2CMASTER)     ? .000001
                  : (n->type == CD_EEPROM1026 || n->type == CD_MCP7940N) ? n->eeprom.vmin
                  : n->type == CD_NE555                                  ? n->timer.vmin
                                                                         : 4.5;
    double vmax = n->type==CD_NOT&&n->logic.analogue_unbuffered?6:cd_is_opamp(n->type)?cd_opamp_spec(n->type)->vmax:n->type==CD_LM386?12:cd_is_logic(n->type)                                   ? n->logic.vmax
                  : n->type == CD_I2CMASTER                              ? 20
                  : n->type == CD_CLOCK                                  ? 40
                  : (n->type == CD_EEPROM1026 || n->type == CD_MCP7940N) ? n->eeprom.vmax
                  : n->type == CD_NE555                                  ? n->timer.vmax
                                                                         : 5.5;
    unsigned pc = 0, gc = 0, firstp = 0, firstg = 0;
    double best = 1e99;
    *power = *ground = 0;
    for (unsigned i = 0; i < d->nodes; i++) {
        const EdNode *rail = &d->node[i];
        if (rail->rail_default && rail->rail_id) {
            if (cd_is_power_rail(rail->type))
                *power = rail->rail_id;
            if (cd_is_ground_rail(rail->type))
                *ground = rail->rail_id;
        }
    }
    unsigned preferred_power = *power, preferred_ground = *ground;
    if (*power && *ground)
        return true;
    *power = *ground = 0;
    for (unsigned i = 0; i < d->nodes; i++) {
        const EdNode *p = &d->node[i];
        if (p->rail_id && cd_is_power_rail(p->type)) {
            pc++;
            if (!firstp)
                firstp = p->rail_id;
        }
        if (p->rail_id && cd_is_ground_rail(p->type)) {
            gc++;
            if (!firstg)
                firstg = p->rail_id;
        }
    }
    for (unsigned i = 0; i < d->nodes; i++)
        if (cd_is_power_rail(d->node[i].type) && d->node[i].rail_id)
            for (unsigned j = 0; j < d->nodes; j++)
                if (cd_is_ground_rail(d->node[j].type) && d->node[j].rail_id) {
                    if (preferred_power && preferred_power != d->node[i].rail_id)
                        continue;
                    if (preferred_ground && preferred_ground != d->node[j].rail_id)
                        continue;
                    double v = d->node[i].supply;
                    bool compatible = d->node[i].type==CD_POWER_MARKER || (n->type == CD_CLOCK ? fabs(v) >= vmin && fabs(v) <= vmax
                                                          : v >= vmin && v <= vmax);
                    double score = fabs(v - nominal);
                    if (compatible && score < best - 1e-12) {
                        best = score;
                        *power = d->node[i].rail_id;
                        *ground = d->node[j].rail_id;
                    }
                }
    if (*power && *ground)
        return true;
    if ((preferred_power || pc == 1) && (preferred_ground || gc == 1)) {
        *power = preferred_power ? preferred_power : firstp;
        *ground = preferred_ground ? preferred_ground : firstg;
        return true;
    }
    return false;
}
/* Store the selected power and ground IDs on the component. */
bool ed_assign_rails(EdDocument *d, unsigned node, unsigned power, unsigned ground) {
    if (!d || node >= d->nodes || power == ~0u || ground == ~0u)
        return false;
    EdNode *n = &d->node[node];
    if (!cd_needs_rails(n->type) && n->type != CD_SUPPLY_TAP && n->type != CD_GROUND_TAP)
        return false;
    /* Activating property power replaces previous explicit supply wiring. */
    if (cd_audio_rails(n->type) || cd_is_logic(n->type) || n->type == CD_CLOCK || n->type == CD_NE555) {
        unsigned first = n->type == CD_CLOCK ? 1 : n->inputs - 2, used = 0;
        for (unsigned k = 0; k < d->wires; k++) {
            EdWire w = d->wire[k];
            if ((w.source == node && (w.flags & 1) && w.output >= first) ||
                (w.target == node && !(w.flags & 2) && w.input >= first))
                continue;
            d->wire[used++] = w;
        }
        memset(d->wire + used, 0, (d->wires - used) * sizeof d->wire[0]);
        d->wires = used;
    }
    if (power == ~0u || ground == ~0u)
        return false;
    if (power >= d->next_rail_id)
        d->next_rail_id = power + 1;
    if (ground >= d->next_rail_id)
        d->next_rail_id = ground + 1;
    n->rail_managed = true;
    n->power_id = power;
    n->ground_id = ground;
    return true;
}
/* Place a component and apply any compatible rail assignments. */
bool ed_place(EdDocument *d, cd_type t, float x, float y, char *error, size_t cap) {
    if (!ed_limits_check(d->nodes + 1, d->wires, error, cap))
        return false;
    EdNode sample = {0};
    sample.type = t;
    ed_model_apply(&sample, ed_model_find(t, "generic"), false);
    unsigned power = 0, ground = 0;
    if (cd_needs_rails(t)) {
        bool havep = false, haveg = false;
        for (unsigned k = 0; k < d->nodes; k++) {
            havep |= cd_is_power_rail(d->node[k].type) && d->node[k].rail_id;
            haveg |= cd_is_ground_rail(d->node[k].type) && d->node[k].rail_id;
        }
        if (!havep || !haveg)
            return bad(error, cap,
                       !havep && !haveg ? "No power rails: add POWER and GROUND first"
                       : !havep         ? "No supply rail: add POWER first"
                                        : "No ground rail: add GROUND first");
        /* No compatible pair: leave it unassigned for an explicit property choice. */
        ed_pick_rails(d, &sample, &power, &ground);
    }
    if (t == CD_SUPPLY_TAP || t == CD_GROUND_TAP) {
        for (unsigned k = 0; k < d->nodes; k++) {
            if (t == CD_SUPPLY_TAP && cd_is_power_rail(d->node[k].type) &&
                (!power || d->node[k].rail_default))
                power = d->node[k].rail_id;
            if (t == CD_GROUND_TAP && cd_is_ground_rail(d->node[k].type) &&
                (!ground || d->node[k].rail_default))
                ground = d->node[k].rail_id;
        }
        if (t == CD_SUPPLY_TAP ? !power : !ground)
            return bad(error, cap,
                       "Create the matching POWER/GROUND rail before placing a connection symbol");
    }
    if (!ed_add(d, t, x, y))
        return bad(error, cap, "Cannot place component: node limit reached");
    if (cd_is_power_rail(t) || cd_is_ground_rail(t)) {
        bool other = false;
        for (unsigned k = 0; k + 1 < d->nodes; k++)
            other |= cd_is_power_rail(t) ? cd_is_power_rail(d->node[k].type) : cd_is_ground_rail(d->node[k].type);
        d->node[d->nodes - 1].rail_default = !other;
    }
    if (cd_resistor_elements(t) && !cd_isolated_resistors(t))
        d->node[d->nodes - 1].rotation = 1;
    if (t == CD_EEPROM1026) {
        const EdModel *m = ed_model_find(t, "24LC1026");
        if (m)
            ed_model_apply(&d->node[d->nodes - 1], m, false);
    }
    if (t == CD_BC547) {
        const EdModel *m = ed_model_find(t, "onsemi_BC547");
        if (m)
            ed_model_apply(&d->node[d->nodes - 1], m, false);
    }
    if (cd_needs_rails(t) || t == CD_SUPPLY_TAP || t == CD_GROUND_TAP)
        ed_assign_rails(d, d->nodes - 1, power, ground);
    return true;
}
/* Find named rails already joined to an old supply pin, following only wires
   and junctions (never bypassing a resistor or switch). */
static unsigned wired_rail(const EdDocument *d, unsigned node, unsigned pin, bool ground,
                           bool *wired) {
    bool reached[CD_MAX_NODES * CD_PIN_STRIDE] = {false};
    reached[node * CD_PIN_STRIDE + pin] = true;
    *wired = false;
    bool changed = true;
    while (changed) {
        changed = false;
        for (unsigned w = 0; w < d->wires; w++) {
            const EdWire *wire = &d->wire[w];
            unsigned a = wire->source * CD_PIN_STRIDE + ((wire->flags & 1) ? 0 : CD_PIN_OUTPUT) +
                         wire->output;
            unsigned b = wire->target * CD_PIN_STRIDE + ((wire->flags & 2) ? CD_PIN_OUTPUT : 0) +
                         wire->input;
            if (reached[a] != reached[b]) {
                reached[a] = reached[b] = true;
                changed = true;
                *wired = true;
            } else if (reached[a])
                *wired = true;
        }
        for (unsigned i = 0; i < d->nodes; i++) {
            const EdNode *n = &d->node[i];
            if (n->type == CD_JUNCTION &&
                reached[i * CD_PIN_STRIDE] != reached[i * CD_PIN_STRIDE + CD_PIN_OUTPUT]) {
                reached[i * CD_PIN_STRIDE] = reached[i * CD_PIN_STRIDE + CD_PIN_OUTPUT] = true;
                changed = true;
            }
            if (reached[i * CD_PIN_STRIDE + CD_PIN_OUTPUT] &&
                (n->type == CD_SUPPLY_TAP || n->type == CD_GROUND_TAP)) {
                unsigned id = n->type == CD_SUPPLY_TAP ? n->power_id : n->ground_id;
                const EdNode *provider = ed_rail_find(d, id);
                unsigned index = provider ? (unsigned)(provider - d->node) : 0;
                if (provider && !reached[index * CD_PIN_STRIDE + CD_PIN_OUTPUT]) {
                    reached[index * CD_PIN_STRIDE + CD_PIN_OUTPUT] = true;
                    changed = true;
                }
            }
        }
    }
    for (unsigned i = 0; i < d->nodes; i++)
        if (reached[i * CD_PIN_STRIDE + CD_PIN_OUTPUT] &&
            (ground ? cd_is_ground_rail(d->node[i].type) : cd_is_power_rail(d->node[i].type)))
            return d->node[i].rail_id;
    return 0;
}
/* Update power and ground bindings used by component properties. */
bool ed_property_power(EdDocument *d, char *error, size_t cap) {
    if (!d)
        return bad(error, cap, "Missing document");
    EdDocument *next = malloc(sizeof *next);
    if (!next)
        return bad(error, cap, "Out of memory updating supply properties");
    *next = *d;
    unsigned count = next->nodes;
    for (unsigned i = 0; i < count; i++) {
        EdNode *n = &next->node[i];
        if (!cd_needs_rails(n->type) || n->rail_managed || cd_audio_rails(n->type))
            continue; /* New audio devices deliberately support saved wired supplies. */
        unsigned power = 0, ground = 0;
        ed_pick_rails(next, n, &power, &ground);
        if (cd_is_logic(n->type) || n->type == CD_CLOCK || n->type == CD_NE555) {
            unsigned first = n->type == CD_CLOCK ? 1 : n->inputs - 2;
            bool pwired, gwired;
            unsigned p = wired_rail(next, i, first, false, &pwired);
            unsigned g = wired_rail(next, i, first + 1, true, &gwired);
            if (p)
                power = p;
            else if (pwired) {
                /* Retain switched/resistive supplies as an externally fed rail. */
                unsigned provider = next->nodes;
                if (!ed_add(next, CD_PWR, fmaxf(-100000, n->x - 160), n->y)) {
                    free(next);
                    return bad(error, cap, "Node limit reached while adding an external supply rail");
                }
                next->node[provider].rail_external = true;
                next->node[provider].supply = cd_is_logic(n->type) ? n->logic.vnom : 5;
                power = next->node[provider].rail_id;
                for (unsigned w = 0; w < next->wires; w++) {
                    EdWire *wire = &next->wire[w];
                    if (wire->source == i && (wire->flags & 1) && wire->output == first) {
                        wire->source = provider;
                        wire->output = 0;
                        wire->flags &= ~1u;
                    }
                    if (wire->target == i && !(wire->flags & 2) && wire->input == first) {
                        wire->target = provider;
                        wire->input = 0;
                        wire->flags |= 2u;
                    }
                }
            }
            if (g)
                ground = g;
            else if (gwired)
                ground = 0; /* An unreferenced return must remain unpowered. */
        }
        if (!ed_assign_rails(next, i, power, ground)) {
            free(next);
            return bad(error, cap, "Cannot assign device supply properties");
        }
    }
    bool fits = ed_limits_check(next->nodes, next->wires, error, cap);
    if (fits) *d = *next;
    free(next);
    return fits;
}
/* Convert older clock connections to the current supply model. */
bool ed_migrate_clocks(EdDocument *d, char *error, size_t cap) {
    if (!d)
        return bad(error, cap, "Missing document");
    EdDocument *next = malloc(sizeof *next);
    if (!next)
        return bad(error, cap, "Out of memory migrating clocks");
    *next = *d;
    unsigned old_count = next->nodes;
    for (unsigned i = 0; i < old_count; i++) {
        EdNode *n = &next->node[i];
        if (n->type != CD_CLOCK || n->inputs != 1)
            continue;
        int power = -1, ground = -1;
        for (unsigned j = 0; j < next->nodes; j++) {
            if (next->node[j].type == CD_PWR && fabs(next->node[j].supply - n->supply) < 1e-10)
                power = (int)j;
            if (cd_is_ground_rail(next->node[j].type))
                ground = (int)j;
        }
        unsigned extra = (power < 0) + (ground < 0);
        if (next->nodes + extra > CD_MAX_NODES || next->wires + 2 > CD_MAX_WIRES) {
            free(next);
            return bad(error, cap,
                       "Clock migration needs room for its POWER/GROUND nodes and two wires");
        }
        /* Preserve EN/output world positions when the old 64-high card grows to 104. */
        float tx = 0, ty = -20;
        for (unsigned turn = 0; turn < n->rotation; turn++) {
            float v = tx;
            tx = -ty;
            ty = v;
        }
        if (n->mirror & 1)
            tx = -tx;
        if (n->mirror & 2)
            ty = -ty;
        n->x -= tx;
        n->y += -20 - ty;
        if (power < 0) {
            power = (int)next->nodes;
            if (!ed_add(next, CD_PWR, fmaxf(-100000, n->x - 144), fminf(100000, n->y + 32))) {
                free(next);
                return bad(error, cap, "Cannot create migrated clock supply");
            }
            next->node[power].supply = n->supply;
        }
        if (ground < 0) {
            ground = (int)next->nodes;
            if (!ed_add(next, CD_GND, fmaxf(-100000, n->x - 144), fminf(100000, n->y + 128))) {
                free(next);
                return bad(error, cap, "Cannot create migrated clock ground");
            }
        }
        next->wire[next->wires++] = (EdWire){(unsigned)power, 0, i, 1, 0, 0, 0, 0, {{0, 0}}, 0, 0};
        next->wire[next->wires++] = (EdWire){(unsigned)ground, 0, i, 2, 0, 0, 0, 0, {{0, 0}}, 0, 0};
        n->inputs = 3;
        n->supply = 5; /* Unused compatibility field: amplitude now comes from the wires. */
    }
    *d = *next;
    free(next);
    return true;
}
/* Join editor terminals and validate the resulting circuit. */
bool ed_join(EdDocument *d, unsigned a, bool ao, unsigned ap, unsigned b, bool bo, unsigned bp,
             char *error, size_t cap) {
    if (!d || a >= d->nodes || b >= d->nodes ||
        ap >= (ao ? ed_outputs(d->node[a].type) : d->node[a].inputs) ||
        bp >= (bo ? ed_outputs(d->node[b].type) : d->node[b].inputs))
        return bad(error, cap, "Invalid wire endpoint");
    if(d->node[a].bus_anchor||d->node[b].bus_anchor)return bad(error,cap,"Use a bus connector, not a direct wire to a bus");
    if (!ed_limits_check(d->nodes, d->wires + 1, error, cap))
        return false;
    d->wire[d->wires++] = (EdWire){a, ap, b, bp, (ao ? 0 : 1) | (bo ? 2 : 0), 0, 0, 0, {{0, 0}}, 0, 0};
    cd_circuit *c = ed_build(d, error, cap);
    if (!c) {
        memset(&d->wire[--d->wires], 0, sizeof d->wire[0]);
        return false;
    }
    cd_destroy(c);
    return true;
}
/* Insert a junction into a simple wire route. */
bool ed_split_wire(EdDocument *d, unsigned index, float x, float y, unsigned segment, unsigned axis,
                   float trunk, unsigned *junction, char *error, size_t cap) {
    if (!d || !junction || index >= d->wires || segment > 2 || axis < 1 || axis > 2 ||
        !isfinite(x) || !isfinite(y) || !isfinite(trunk) || fabsf(x) > 100000 ||
        fabsf(y) > 100000 || fabsf(trunk) > 100000)
        return bad(error, cap, "Invalid wire split");
    if (!ed_limits_check(d->nodes + 1, d->wires + 1, error, cap))
        return false;
    if(d->wire[index].bus)return bad(error,cap,"A bus can only be tapped with a bus connector");
    EdWire old = d->wire[index], tail = d->wire[d->wires];
    unsigned node = d->nodes;
    EdNode unused = d->node[node];
    if (!ed_add(d, CD_JUNCTION, x, y))
        return bad(error, cap, "Cannot add junction");
    EdWire first = old, second = old;
    first.target = node;
    first.input = 0;
    first.flags = old.flags & 1;
    second.source = node;
    second.output = 0;
    second.flags = old.flags & 2;
    first.route_axis = segment == 0 ? 0 : axis;
    first.route = segment == 0 ? 0 : trunk;
    second.route_axis = segment == 2 ? 0 : axis;
    second.route = segment == 2 ? 0 : trunk;
    d->wire[index] = first;
    d->wire[d->wires++] = second;
    cd_circuit *c = ed_build(d, error, cap);
    if (!c) {
        d->wire[index] = old;
        d->wire[--d->wires] = tail;
        d->node[--d->nodes] = unused;
        return false;
    }
    cd_destroy(c);
    *junction = node;
    return true;
}
/* Insert a junction into a routed polyline while preserving its points. */
bool ed_split_wire_path(EdDocument *d, unsigned index, float x, float y, unsigned segment,
                        const EdPoint *path, unsigned vertices, unsigned *junction, char *error,
                        size_t cap) {
    if (!d || !path || !junction || index >= d->wires || vertices < 2 ||
        vertices > ED_WIRE_VERTICES || segment + 1 >= vertices || segment > ED_WIRE_POINTS ||
        vertices - segment - 2 > ED_WIRE_POINTS ||
        !isfinite(x) || !isfinite(y) || fabsf(x) > 100000 ||
        fabsf(y) > 100000)
        return bad(error, cap, "Cannot split this wire path");
    if (!ed_limits_check(d->nodes + 1, d->wires + 1, error, cap))
        return false;
    for (unsigned k = 0; k < vertices; k++)
        if (!isfinite(path[k].x) || !isfinite(path[k].y) || fabsf(path[k].x) > 100000 ||
            fabsf(path[k].y) > 100000)
            return bad(error, cap, "Invalid wire path");
    if(d->wire[index].bus)return bad(error,cap,"A bus can only be tapped with a bus connector");
    EdWire old = d->wire[index], tail = d->wire[d->wires];
    EdWire first = old, second = old;
    unsigned node = d->nodes;
    EdNode unused = d->node[node];
    if (!ed_add(d, CD_JUNCTION, x, y))
        return bad(error, cap, "Cannot add wire junction");
    first.target = node;
    first.input = 0;
    first.flags &= 1;
    second.source = node;
    second.output = 0;
    second.flags &= 2;
    first.route_axis = second.route_axis = 0;
    first.route = second.route = 0;
    first.points = second.points = 0;
    memset(first.point, 0, sizeof first.point);
    memset(second.point, 0, sizeof second.point);
    for (unsigned k = 1; k <= segment; k++)
        first.point[first.points++] = path[k];
    for (unsigned k = segment + 1; k + 1 < vertices; k++)
        second.point[second.points++] = path[k];
    d->wire[index] = first;
    d->wire[d->wires++] = second;
    cd_circuit *c = ed_build(d, error, cap);
    if (!c) {
        d->wire[index] = old;
        d->wire[--d->wires] = tail;
        d->node[--d->nodes] = unused;
        return false;
    }
    cd_destroy(c);
    *junction = node;
    return true;
}
/* Connect an editor output to an input terminal. */
bool ed_connect(EdDocument *d, unsigned s, unsigned o, unsigned t, unsigned p, char *e,
                size_t cap) {
    return ed_join(d, s, true, o, t, false, p, e, cap);
}
/* Delete a component and update references to its node index. */
void ed_delete(EdDocument *d, unsigned n) {
    if (!d || n >= d->nodes)
        return;
    for(unsigned i=0;i<8;++i)if(d->analyser.slot[i].terminal) {
      if(d->analyser.slot[i].node==n)d->analyser.slot[i].node=CD_MAX_NODES;
      else if(d->analyser.slot[i].node>n&&d->analyser.slot[i].node<CD_MAX_NODES)--d->analyser.slot[i].node;
    }
    unsigned count = 0;
    for (unsigned i = 0; i < d->wires; i++) {
        EdWire w = d->wire[i];
        if (w.source == n || w.target == n)
            continue;
        if (w.source > n)
            w.source--;
        if (w.target > n)
            w.target--;
        d->wire[count++] = w;
    }
    memset(d->wire + count, 0, (d->wires - count) * sizeof d->wire[0]);
    d->wires = count;
    memmove(d->node + n, d->node + n + 1, (d->nodes - n - 1) * sizeof d->node[0]);
    memset(&d->node[--d->nodes], 0, sizeof d->node[0]);
}
/* Remove the wires connected to one component terminal. */
void ed_unplug(EdDocument *d, unsigned n, bool out, unsigned p) {
    unsigned count = 0;
    for (unsigned i = 0; i < d->wires; i++) {
        EdWire w = d->wire[i];
        bool a = w.source == n && w.output == p && (!(w.flags & 1)) == out,
             b = w.target == n && w.input == p && ((w.flags & 2) != 0) == out;
        if (!a && !b)
            d->wire[count++] = w;
    }
    memset(d->wire + count, 0, (d->wires - count) * sizeof d->wire[0]);
    d->wires = count;
}
/* Disconnect the selected editor input terminal. */
void ed_disconnect(EdDocument *d, unsigned n, unsigned p) { ed_unplug(d, n, false, p); }
/* Snapshot once: the engine and presentation parser must see identical bytes. */
static FILE *ed_snapshot_stream(void) {
#ifdef _WIN32
    /* The Windows CRT tmpfile can require write access to the drive root. */
    wchar_t directory[MAX_PATH + 1], name[MAX_PATH + 80];
    DWORD length = GetTempPathW(MAX_PATH + 1, directory);
    if (!length || length > MAX_PATH) return NULL;
    static unsigned sequence;
    for (unsigned attempt = 0; attempt < 128; attempt++) {
        _snwprintf(name, sizeof name / sizeof *name,
                   L"%lscircuit-dreams-%lu-%llu-%u.tmp", directory,
                   (unsigned long)GetCurrentProcessId(),
                   (unsigned long long)GetTickCount64(), sequence++);
        HANDLE handle = CreateFileW(name, GENERIC_READ | GENERIC_WRITE, 0, NULL,
                                    CREATE_NEW, FILE_ATTRIBUTE_TEMPORARY |
                                    FILE_FLAG_DELETE_ON_CLOSE, NULL);
        if (handle == INVALID_HANDLE_VALUE) {
            if (GetLastError() == ERROR_FILE_EXISTS || GetLastError() == ERROR_ALREADY_EXISTS)
                continue;
            return NULL;
        }
        int descriptor = _open_osfhandle((intptr_t)handle, _O_RDWR | _O_BINARY);
        if (descriptor < 0) { CloseHandle(handle); return NULL; }
        FILE *stream = _fdopen(descriptor, "w+b");
        if (!stream) _close(descriptor);
        return stream;
    }
    return NULL;
#else
    return tmpfile();
#endif
}
/* Normalise Windows line endings consistently for files and embedded data,
   including CRLF pairs split across input chunks. A bare CR is preserved. */
static bool ed_snapshot_write(FILE *f,const unsigned char *data,size_t size,bool *pending_cr) {
    unsigned char output[8193];
    while(size) {
        size_t count=size>8192?8192:size, used=0;
        for(size_t i=0;i<count;i++) {
            unsigned char value=data[i];
            if(*pending_cr) {if(value!='\n') output[used++]='\r';*pending_cr=false;}
            if(value=='\r') *pending_cr=true;
            else output[used++]=value;
        }
        if(fwrite(output,1,used,f)!=used) return false;
        data+=count;size-=count;
    }
    return true;
}
/* Flush any final carriage return and rewind the snapshot. */
static bool ed_snapshot_finish(FILE *f,bool pending_cr) {
    return (!pending_cr || fputc('\r',f)!=EOF) && fseek(f,0,SEEK_SET)==0;
}
#define CD_EDITOR_DESIGN_MAX_BYTES (64u * 1024u * 1024u)
/* Create a bounded and normalised snapshot of a design file. */
static FILE *ed_load_snapshot(const char *path, char *error, size_t cap) {
    FILE *source = path ? fopen(path, "rb") : NULL;
    if (!source) { bad(error, cap, "Cannot open circuit file"); return NULL; }
    FILE *snapshot = ed_snapshot_stream();
    if (!snapshot) { fclose(source); bad(error, cap, "Cannot create circuit snapshot"); return NULL; }
    char buffer[8192];
    size_t total = 0, count;
    bool ok = true, pending_cr=false;
    while ((count = fread(buffer, 1, sizeof buffer, source)) != 0) {
        if (count > CD_EDITOR_DESIGN_MAX_BYTES - total || memchr(buffer,0,count) || !ed_snapshot_write(snapshot,(const unsigned char *)buffer,count,&pending_cr)) {
            ok = false; break;
        }
        total += count;
    }
    bool read_error = ferror(source) != 0;
    if (fclose(source) || read_error) ok = false;
    if (!ok || !ed_snapshot_finish(snapshot,pending_cr)) {
        fclose(snapshot); bad(error, cap, "Cannot snapshot circuit (read/write failure, NUL bytes or over 64 MiB)"); return NULL;
    }
    return snapshot;
}
/* Owns and closes f on every path. Both entry points parse a bounded snapshot. */
static bool ed_load_document(EdDocument *d, FILE *f, char *error, size_t cap) {
    cd_circuit *c = cd_load_stream(f, error, cap);
    if (!c) { fclose(f); return false; }
    cd_destroy(c);
    if (fseek(f, 0, SEEK_SET)) { fclose(f); return bad(error, cap, "Cannot rewind circuit snapshot"); }
    EdMemory *memory_checkpoint = ed_memories;
    EdAudioFile *audio_checkpoint=ed_audio_files;
    EdDocument *next = calloc(1, sizeof *next);
    if (!next) {
        fclose(f);
        return bad(error, cap, "Out of memory");
    }
    char line[1024];
    bool ok = true;
    bool legacy_mux[CD_MAX_NODES] = {false};
    char note_error[192]={0};
    bool guided_title_seen=false, circuit_title_seen=false;unsigned bus_metadata=0;
    while (fgets(line, sizeof line, f)) {
        int metadata=eb_read(next,line,&bus_metadata);
        if(metadata<0){snprintf(note_error,sizeof note_error,"Invalid or duplicate bus/analyser metadata");ok=false;break;}
        if(metadata>0)continue;
        char kind[32], name[32];
        unsigned a, b, s, o, t, p, as, bs;
        double rate;
        if (cd_record_scan(line, "%31s", kind) != 1)
            continue;
        if (!strncmp(line,"# circuit-title:",16)) {
            char *value=line+16;
            if (*value==' ') ++value;
            size_t length=strlen(value);
            if (length && value[length-1]=='\n') value[--length]=0;
            if (length && value[length-1]=='\r') value[--length]=0;
            if (circuit_title_seen || !ed_title_valid(value)) {
                snprintf(note_error,sizeof note_error,"Circuit title must occur once, with at most 72 printable ASCII characters");
                ok=false;break;
            }
            memcpy(next->title,value,length+1);
            circuit_title_seen=true;
            continue;
        }
        if(line[0]=='#') {
            char *tag=line+1;
            while(*tag==' ' || *tag=='\t') tag++;
            if(!strncmp(tag,"guided-title:",13)) {
                char *title=tag+13;
                while(*title==' ' || *title=='\t') title++;
                size_t length=strlen(title);
                while(length && (title[length-1]==' ' || title[length-1]=='\t' || title[length-1]=='\r' || title[length-1]=='\n')) length--;
                if(guided_title_seen || !length || length>=sizeof next->guided_title) {
                    snprintf(note_error,sizeof note_error,"guided-title must occur once and contain 1..72 UTF-8 bytes");ok=false;break;
                }
                memcpy(next->guided_title,title,length);next->guided_title[length]=0;
                if(!nt_text_length(next->guided_title,sizeof next->guided_title,false,NULL)) {
                    snprintf(note_error,sizeof note_error,"Invalid UTF-8 or control character in guided-title");ok=false;break;
                }
                guided_title_seen=true;
                continue;
            }
        }
        if (!strncmp(line,"# editor-note",13)&&strlen(line)==sizeof line-1&&line[sizeof line-2]!='\n') {
            snprintf(note_error,sizeof note_error,"Note metadata line is too long (maximum note text: %u bytes)",(unsigned)ED_NOTE_TEXT);ok=false;break;
        }
        if (!strncmp(line,"# editor-ac-rms",15)) {
            unsigned id,on;char tail;
            if(cd_record_scan(line,"# editor-ac-rms %u %u %c",&id,&on,&tail)!=2||id>=next->nodes||next->node[id].type!=CD_AC_SOURCE||on>1){ok=false;break;}
            next->node[id].ac_rms=on!=0;continue;
        }
        if (!strncmp(line, "# editor-overbars", 17)) {
            unsigned id, enabled;char extra;
            if (cd_record_scan(line,"# editor-overbars %u %u %c",&id,&enabled,&extra)!=2 ||
                id>=next->nodes || enabled>1) {ok=false;break;}
            next->node[id].text_overbars=enabled!=0;
            continue;
        }
        if (!strncmp(line, "# editor-designator", 19)) {
            unsigned id;
            char value[ED_DESIGNATOR_BYTES], normalized[ED_DESIGNATOR_BYTES], extra;
            if (cd_record_scan(line, "# editor-designator %u %15s %c", &id, value, &extra) != 2 ||
                id >= next->nodes || ed_ref_category(next->node[id].type) < 0 ||
                !ed_ref_normalize(value, normalized)) {
                ok = false;
                break;
            }
            memset(next->node[id].designator, 0, sizeof next->node[id].designator);
            snprintf(next->node[id].designator, sizeof next->node[id].designator, "%s", normalized);
            continue;
        }
        if (!strncmp(line, "# editor-scope-scale", 20)) {
            unsigned id, manual; double division,centre; char tail;
            if(cd_record_scan(line,"# editor-scope-scale %u %u %lf %lf %c",&id,&manual,&division,&centre,&tail)!=4 ||
               id>=next->nodes || next->node[id].type!=CD_SCOPE || manual>1 ||
               !ed_scope_scale_valid(division,centre)) {ok=false;break;}
            next->node[id].scope_manual=manual!=0;
            next->node[id].scope_volts_per_div=division;
            next->node[id].scope_centre=centre;
            continue;
        }
        if (!strncmp(line, "# editor-scope", 14)) {
            unsigned id, mode, falling;
            double level, span;
            char tail;
            if (cd_record_scan(line, "# editor-scope %u %u %lf %u %lf %c",
                       &id, &mode, &level, &falling, &span, &tail) != 5 ||
                id >= next->nodes || next->node[id].type != CD_SCOPE ||
                mode > CD_SCOPE_SINGLE || falling > 1) {
                ok = false;
                break;
            }
            EdNode *scope = &next->node[id];
            scope->scope_mode = (cd_scope_mode)mode;
            scope->scope_level = level;
            scope->scope_falling = falling != 0;
            scope->scope_span = span;
            if (!scope_settings_valid(scope)) {
                ok = false;
                break;
            }
            continue;
        }
        if (!strncmp(line, "# editor-note-align", 19)) {
            unsigned id, alignment;
            char tail;
            if (cd_record_scan(line, "# editor-note-align %u %u %c", &id, &alignment, &tail) != 2 ||
                id >= next->nodes || next->node[id].type != CD_NOTE || alignment > 2) {
                ok = false;
                break;
            }
            next->node[id].note_alignment = alignment;
            continue;
        }
        if (!strncmp(line, "# editor-note-border", 20)) {
            unsigned id, on;
            char tail;
            if (cd_record_scan(line, "# editor-note-border %u %u %c", &id, &on, &tail) != 2 ||
                id >= next->nodes || next->node[id].type != CD_NOTE || on > 1) {
                ok = false;
                break;
            }
            next->node[id].note_borderless = on == 0;
            continue;
        }
        if (!strncmp(line, "# editor-net-tag ", 17)) {
            unsigned id, tag;
            char tail;
            if (cd_record_scan(line, "# editor-net-tag %u %u %c", &id, &tag, &tail) != 2 ||
                id >= next->nodes || next->node[id].type != CD_NET_LABEL || tag > 1) {
                ok = false;
                break;
            }
            next->node[id].net_tag = tag != 0;
            continue;
        }
        if (!strncmp(line, "# editor-rail-default ", 22)) {
            unsigned id;
            char tail;
            if (cd_record_scan(line, "# editor-rail-default %u %c", &id, &tail) != 1 || id >= next->nodes ||
                (!cd_is_power_rail(next->node[id].type) && !cd_is_ground_rail(next->node[id].type))) {
                ok = false;
                break;
            }
            for (unsigned k = 0; k < next->nodes; k++)
                if (cd_is_power_rail(next->node[id].type) ? cd_is_power_rail(next->node[k].type) : cd_is_ground_rail(next->node[k].type))
                    next->node[k].rail_default = false;
            next->node[id].rail_default = true;
            continue;
        }
        if (!strncmp(line,"# editor-section",16)) {
            unsigned id,style,colour;float width,height;char extra;
            if(cd_record_scan(line,"# editor-section %u %f %f %u %u %c",&id,&width,&height,&style,&colour,&extra)!=5 ||
               id>=next->nodes || next->node[id].type!=CD_NOTE || next->node[id].section_box ||
               !isfinite(width)||!isfinite(height)||width<64||height<64||width>200000||height>200000||style>3||colour>7) {
                ok=false;break;
            }
            next->node[id].section_box=true;next->node[id].section_width=width;
            next->node[id].section_height=height;next->node[id].section_style=style;
            next->node[id].section_colour=colour;continue;
        }
        if (!strncmp(line, "# editor-note-size", 18)) {
            unsigned id, size;
            char tail;
            if (cd_record_scan(line, "# editor-note-size %u %u %c", &id, &size, &tail) != 2 ||
                id >= next->nodes || next->node[id].type != CD_NOTE || size < 1 || size > 4) {
                ok = false;
                break;
            }
            next->node[id].note_size = size - 1;
            continue;
        }
        if (!strncmp(line, "# editor-note-text", 18)) {
            unsigned id, offset;
            char hex[2 * ED_NOTE_BYTES + 2], decoded[ED_NOTE_BYTES + 1];
            if (!note_record(line+18,&id,&offset,hex) ||
                id >= next->nodes || next->node[id].type != CD_NOTE || offset > ED_NOTE_TEXT ||
                offset != strlen(next->node[id].note_text) || !note_decode(decoded, hex, true) ||
                strlen(decoded) > ED_NOTE_TEXT-offset) {
                snprintf(note_error,sizeof note_error,"Invalid note text chunk: maximum %u bytes; offsets must be sequential",(unsigned)ED_NOTE_TEXT);
                ok = false;
                break;
            }
            memcpy(next->node[id].note_text+offset,decoded,strlen(decoded)+1);
            continue;
        }
        if (!strncmp(line, "# editor-note", 13)) {
            unsigned id, row;
            char hex[2 * ED_NOTE_BYTES + 2];
            if (!note_record(line+13,&id,&row,hex) ||
                id >= next->nodes || row >= ED_NOTE_LINES ||
                !note_decode(next->node[id].notes[row], hex, false) ||
                !nt_text_length(next->node[id].notes[row],sizeof next->node[id].notes[row],false,NULL)) {
                snprintf(note_error,sizeof note_error,"Invalid legacy note text or UTF-8");ok = false;
                break;
            }
            continue;
        }
        if (!strcmp(kind,"pot-position")) {
            unsigned id; double position; char extra;
            if(cd_record_scan(line,"pot-position %u %lf %c",&id,&position,&extra)!=2 || id>=next->nodes || next->node[id].type!=CD_POTENTIOMETER || !isfinite(position) || position<0 || position>1) {ok=false;break;}
            next->node[id].pot_position=position;continue;
        }
        if (!strcmp(kind, "node") &&
            cd_record_scan(line, "node %31s %u %u %lf", name, &a, &b, &rate) == 4) {
            int type = cd_type_parse(name);
            if (!ed_available((cd_type)type)) {
                fclose(f);
                free(next);
                ed_memory_rollback(memory_checkpoint);ed_audio_rollback(audio_checkpoint);
                return bad(error, cap,
                           "CMD/QUERY have been removed from the editor; migrate this legacy "
                           "circuit first");
            }
            unsigned id = next->nodes;
            if (!ed_add(next, (cd_type)type, (float)(id % 4) * 220, (float)(id / 4) * 230)) {
                ok = false;
                break;
            }
            next->node[id].text_overbars = false; /* Legacy text stays literal. */
            /* Missing metadata remains missing: the editor offers to annotate on load. */
            memset(next->node[id].designator, 0, sizeof next->node[id].designator);
            if (type == CD_MUX2 && a == 6) {
                legacy_mux[id] = true;
                a = 12;
            }
            if (type == CD_NET_LABEL)
                next->node[id].net_tag = true;
            if(type==CD_SCOPE && a==1)a=2;
            if(type==CD_LED8 && a==8) a=9;
            next->node[id].inputs = a ? a : type == CD_CLOCK ? 1 : ed_inputs((cd_type)type);
            next->node[id].initial = b != 0;
            next->node[id].rate = rate;
            if(type==CD_CRYSTAL)next->node[id].crystal=cd_crystal_default(rate);
            if (cd_is_resistor(type) || type == CD_CAPACITOR || type == CD_CAPACITOR_POL ||
                type == CD_INDUCTOR)
                next->node[id].increment_unit = ed_value_unit((cd_type)type, rate);
            if (type == CD_PWR || type == CD_CLOCK)
                next->node[id].supply = 5; /* Legacy files always used +5 V. */
            if (type == CD_LED2) {
                if (!isfinite(rate) || rate < 0 || rate > 7 || rate != floor(rate)) { ok = false; break; }
                static const double old[] = {1.8, 2.1, 2.0, 3, 3, 3, 2, 3};
                next->node[id].led_vf = old[(unsigned)rate];
                next->node[id].led_max = .030;
                next->node[id].led_rs = 20;
            }
        } else if(!strcmp(kind,"parallel-protect")) {
            unsigned id,enabled;char extra;
            if(cd_record_scan(line,"parallel-protect %u %u %c",&id,&enabled,&extra)!=2||id>=next->nodes||next->node[id].type!=CD_EEPROM64||enabled>1){ok=false;break;}
            EdMemory*s=ed_memory_find(next->node[id].memory_id);if(!s){ok=false;break;}s->protected_data=enabled!=0;
        } else if(!strcmp(kind,"parallel-size")) {
            unsigned id,size,mask;char extra;
            if(cd_record_scan(line,"parallel-size %u %u %u %c",&id,&size,&mask,&extra)!=3||id>=next->nodes||!cd_is_parallel(next->node[id].type)||size>cd_parallel_capacity(next->node[id].type)||mask>7){ok=false;break;}
            EdMemory*s=ed_memory_find(next->node[id].memory_id);
            if(!s||s->data||!ed_memory_allocate(s)){ok=false;break;}
            s->image_bytes=size;s->cs_mask=mask;next->node[id].parallel_cs=mask;s->runtime_revision=0;
        } else if(!strcmp(kind,"parallel-data")) {
            unsigned id,offset;char hex[130],extra;
            if(cd_record_scan(line,"parallel-data %u %u %129s %c",&id,&offset,hex,&extra)!=3||id>=next->nodes||!cd_is_parallel(next->node[id].type)){ok=false;break;}
            EdMemory*s=ed_memory_find(next->node[id].memory_id);size_t used=s?s->runtime_revision:0;
            if(!s||!s->data||!av_hex_chunk(s->data,s->image_bytes,&used,offset,hex)){ok=false;break;}
            s->runtime_revision=(unsigned)used;
        } else if (!strcmp(kind, "transistor")) {
            unsigned id;
            char key[48], value[192];
            if (cd_record_scan(line, "transistor %u %47s %191s", &id, key, value) != 3 ||
                id >= next->nodes || !cd_is_transistor(next->node[id].type) ||
                !lb_set(&next->node[id].transistor, key, value)) {
                ok = false;
                break;
            }
        } else if (!strcmp(kind, "jumpers")) {
            unsigned id, mask;
            char tail;
            if (cd_record_scan(line, "jumpers %u %u %c", &id, &mask, &tail) != 2 || id >= next->nodes ||
                !cd_header_pins(next->node[id].type) ||
                mask >= (1u << (cd_header_pins(next->node[id].type) - 1)) || (mask & (mask << 1))) {
                ok = false;
                break;
            }
            next->node[id].jumpers = mask;
        } else if (!strcmp(kind, "flipflop")) {
            unsigned id;
            char key[48], value[64];
            if (cd_record_scan(line, "flipflop %u %47s %63s", &id, key, value) != 3 || id >= next->nodes ||
                !cd_is_flipflop(next->node[id].type) || !lf_set(&next->node[id].ff, key, value) ||
                !lf_valid(&next->node[id].ff)) {
                ok = false;
                break;
            }
        } else if (!strcmp(kind, "rtc-state")) {
            unsigned id;
            cd_rtcc_clock state;
            if (cd_record_scan(line, "rtc-state %u %lf %lf %lf %lf %lf %u", &id, &state.fraction,
                       &state.phase, &state.raw_phase, &state.startup, &state.failure,
                       &state.flags) != 7 ||
                id >= next->nodes || next->node[id].type != CD_MCP7940N) {
                ok = false;
                break;
            }
            EdMemory *bank = ed_memory_find(next->node[id].memory_id);
            if (!bank) {
                ok = false;
                break;
            }
            bank->rtc = state;
            bank->has_rtc = true;
        } else if(!strcmp(kind,"crystal-model")){
            unsigned id;cd_crystal_model m;char tail;
            if(cd_record_scan(line,"crystal-model %u %lf %lf %lf %lf %c",&id,&m.rm,&m.cm,&m.c0,&m.cl,&tail)!=5||id>=next->nodes||next->node[id].type!=CD_CRYSTAL||!cd_crystal_valid(&m)){ok=false;break;}
            next->node[id].crystal=m;
        } else if (!strcmp(kind, "crystal")) {
            unsigned id;
            double lo, hi;
            if (cd_record_scan(line, "crystal %u %lf %lf", &id, &lo, &hi) != 3 || id >= next->nodes ||
                next->node[id].type != CD_CRYSTAL) {
                ok = false;
                break;
            }
            next->node[id].crystal_min = lo;
            next->node[id].crystal_max = hi;
        } else if (!strcmp(kind, "eeprom")) {
            unsigned id;
            char key[48], value[64];
            if (cd_record_scan(line, "eeprom %u %47s %63s", &id, key, value) != 3 || id >= next->nodes ||
                (next->node[id].type != CD_EEPROM1026 && next->node[id].type != CD_MCP7940N) ||
                !em_set(&next->node[id].eeprom, key, value)) {
                ok = false;
                break;
            }
        } else if (!strcmp(kind, "eeprom-data")) {
            unsigned id, address;
            char hex[130];
            if (cd_record_scan(line, "eeprom-data %u %u %129s", &id, &address, hex) != 3 ||
                id >= next->nodes ||
                (next->node[id].type != CD_EEPROM1026 && next->node[id].type != CD_MCP7940N)) {
                ok = false;
                break;
            }
            EdMemory *s = ed_memory_find(next->node[id].memory_id);
            if (!ed_memory_allocate(s) || !em_data_read(s->data, address, hex)) {
                ok = false;
                break;
            }
        } else if (!strcmp(kind, "timer")) {
            unsigned id;
            char key[48], value[64];
            if (cd_record_scan(line, "timer %u %47s %63s", &id, key, value) != 3 || id >= next->nodes ||
                next->node[id].type != CD_NE555 || !lt_set(&next->node[id].timer, key, value)) {
                ok = false;
                break;
            }
        } else if (!strcmp(kind, "diode")) {
            unsigned id;
            char key[48], value[384];
            if (cd_record_scan(line, "diode %u %47s %383s", &id, key, value) != 3 || id >= next->nodes ||
                !cd_is_diode(next->node[id].type) || !ld_set(&next->node[id].diode, key, value)) {
                ok = false;
                break;
            }
        } else if(!strcmp(kind,"audio-config")) {
            unsigned id,mute,loop,autoplay,demo;double volume;char tail;
            if(cd_record_scan(line,"audio-config %u %lf %u %u %u %u %c",&id,&volume,&mute,&loop,&autoplay,&demo,&tail)!=6||id>=next->nodes||!cd_is_audio_device(next->node[id].type)||!isfinite(volume)||volume<0||volume>1||mute>1||loop>1||autoplay>1||demo>4){ok=false;break;}
            EdNode*n=&next->node[id];n->audio_volume=volume;n->audio_mute=mute;n->audio_loop=loop;n->audio_autoplay=autoplay;n->audio_demo=demo;
        } else if(!strcmp(kind,"vgm-size")) {
            unsigned id,size;char tail;if(cd_record_scan(line,"vgm-size %u %u %c",&id,&size,&tail)!=2||id>=next->nodes||next->node[id].type!=CD_PSG_PLAYER||next->node[id].audio_file||!(next->node[id].audio_file=ed_audio_new(size))){ok=false;break;}
        } else if(!strcmp(kind,"vgm-data")) {
            unsigned id,offset;char hex[130],tail;
            if(cd_record_scan(line,"vgm-data %u %u %129s %c",&id,&offset,hex,&tail)!=3||id>=next->nodes||!next->node[id].audio_file){ok=false;break;}
            EdAudioFile*a=next->node[id].audio_file;if(!av_hex_chunk(a->data,a->size,&a->used,offset,hex)){ok=false;break;}
        } else if (!strcmp(kind, "rail")) {
            unsigned id, rid;
            char label[48];
            if (cd_record_scan(line, "rail %u %u %47s", &id, &rid, label) != 3 || id >= next->nodes) {
                ok = false;
                break;
            }
            next->node[id].rail_id = rid;
            memset(next->node[id].rail_label, 0, 48);
            strcpy(next->node[id].rail_label, label);
            if (rid >= next->next_rail_id)
                next->next_rail_id = rid + 1;
        } else if (!strcmp(kind, "net-label")) {
            unsigned id;
            char name[48], tail;
            if (cd_record_scan(line, "net-label %u %47s %c", &id, name, &tail) != 2 || id >= next->nodes ||
                next->node[id].type != CD_NET_LABEL || !cd_net_name_valid(name)) {
                ok = false;
                break;
            }
            memset(next->node[id].net_label, 0, sizeof next->node[id].net_label);
            strcpy(next->node[id].net_label, name);
        } else if (!strcmp(kind, "rail-next")) {
            unsigned value;
            if (cd_record_scan(line, "rail-next %u", &value) != 1 || value < next->next_rail_id) {
                ok = false;
                break;
            }
            next->next_rail_id = value;
        } else if (!strcmp(kind, "rail-external")) {
            unsigned id, value;
            if (cd_record_scan(line, "rail-external %u %u", &id, &value) != 2 || id >= next->nodes ||
                value > 1) {
                ok = false;
                break;
            }
            next->node[id].rail_external = value != 0;
        } else if (!strcmp(kind, "rail-bind")) {
            unsigned id, power, ground;
            if (cd_record_scan(line, "rail-bind %u %u %u", &id, &power, &ground) != 3 ||
                id >= next->nodes) {
                ok = false;
                break;
            }
            if (power >= next->next_rail_id)
                next->next_rail_id = power + 1;
            if (ground >= next->next_rail_id)
                next->next_rail_id = ground + 1;
            next->node[id].rail_managed = true;
            next->node[id].power_id = power;
            next->node[id].ground_id = ground;
        } else if(!strcmp(kind,"meter-mode")) {
            unsigned id;if(cd_record_scan(line,"%*s %u",&id)!=1||id>=next->nodes){ok=false;break;}
            EdNode*n=&next->node[id];ok=(n->type==CD_VOLTMETER||n->type==CD_AMMETER)&&cm_read(&n->meter_mode,&n->meter_span,line);if(!ok)break;
        } else if (!strcmp(kind,"ac-source")||!strcmp(kind,"transformer")) {
            unsigned id;if(cd_record_scan(line,"%*s %u",&id)!=1||id>=next->nodes){ok=false;break;}
            EdNode*n=&next->node[id];
            if(!strcmp(kind,"ac-source"))ok=n->type==CD_AC_SOURCE&&ca_read(&n->ac,line);
            else ok=n->type==CD_TRANSFORMER&&ct_read(&n->transformer,line);
            if(!ok)break;
        } else if (!strcmp(kind, "logic-nominal")) {
            unsigned id;
            double v;
            if (cd_record_scan(line, "logic-nominal %u %lf", &id, &v) != 2 || id >= next->nodes) {
                ok = false;
                break;
            }
            next->node[id].logic.vnom = v;
        } else if (!strcmp(kind, "logic-device") || !strcmp(kind, "logic-path") || !strcmp(kind, "logic-compare") || !strcmp(kind, "logic-magnitude") || !strcmp(kind, "logic-counter") || !strcmp(kind, "logic-updown") || !strcmp(kind, "logic-topology") ||
                   !strcmp(kind, "logic-encoder") || !strcmp(kind, "logic-disable") || !strcmp(kind, "logic-serial") || !strcmp(kind, "logic-relative") || !strcmp(kind, "logic-unbuffered") || !strcmp(kind, "logic-schmitt") || !strcmp(kind, "logic-latch")) {
            unsigned id;
            if (cd_record_scan(line, "%*s %u", &id) != 1 || id >= next->nodes ||
                !cd_is_logic(next->node[id].type) || !lm_read(&next->node[id].logic, line) ||
                (next->node[id].logic.analogue_unbuffered && (next->node[id].type!=CD_NOT || next->node[id].logic.schmitt_trigger))) {
                ok = false;
                break;
            }
        } else if (!strcmp(kind, "clock-voltage")) {
            unsigned id;
            double volts;
            if (cd_record_scan(line, "clock-voltage %u %lf", &id, &volts) != 2 || id >= next->nodes ||
                (next->node[id].type != CD_CLOCK || next->node[id].inputs != 1)) {
                ok = false;
                break;
            }
            next->node[id].supply = volts;
        } else if (!strcmp(kind, "power-voltage")) {
            unsigned id;
            double volts;
            if (cd_record_scan(line, "power-voltage %u %lf", &id, &volts) != 2 || id >= next->nodes ||
                !cd_is_power_rail(next->node[id].type)) {
                ok = false;
                break;
            }
            next->node[id].supply = volts;
        } else if (!strcmp(kind, "led-model")) {
            unsigned id;
            double vf, limit, resistance;
            if (cd_record_scan(line, "led-model %u %lf %lf %lf", &id, &vf, &limit, &resistance) != 4 ||
                id >= next->nodes || (next->node[id].type != CD_LED2 && next->node[id].type!=CD_LED8 && !cd_is_display7(next->node[id].type))) {
                ok = false;
                break;
            }
            next->node[id].led_vf = vf;
            next->node[id].led_max = limit;
            next->node[id].led_rs = resistance;
        } else if (!strcmp(kind, "wire") && cd_record_scan(line, "wire %u %u %u %u", &s, &o, &t, &p) == 4) {
            if (next->wires == CD_MAX_WIRES) {
                ok = false;
                break;
            }
            next->wire[next->wires++] = (EdWire){s, o, t, p, 0, 0, 0, 0, {{0, 0}}, 0, 0};
        } else if (!strcmp(kind, "join") &&
                   cd_record_scan(line, "join %u %u %u %u %u %u", &s, &as, &o, &t, &bs, &p) == 6) {
            if (next->wires == CD_MAX_WIRES) {
                ok = false;
                break;
            }
            next->wire[next->wires++] =
                (EdWire){s, o, t, p, (as ? 0 : 1) | (bs ? 2 : 0), 0, 0, 0, {{0, 0}}, 0, 0};
        }
    }
    if (ferror(f))
        ok = false;
    rewind(f);
    while (ok && fgets(line, sizeof line, f)) {
        unsigned n, rotation, axis, mirror;
        float x, y, route;
        int route_count = cd_record_scan(line, " # editor-wire-route %u %u %f", &n, &axis, &route);
        if (route_count < 0) { ok = false; break; }
        if (route_count == 3) {
            if (n >= next->wires || axis > 2 || !isfinite(route) || fabsf(route) > 100000) {
                ok = false;
                break;
            }
            next->wire[n].route_axis = axis;
            next->wire[n].route = route;
        }
        if (strstr(line, "# editor-wire-point") == line ||
            strstr(line, "# editor-wire-point") == line + 1) {
            unsigned index, point;
            float px, py;
            char extra;
            if (cd_record_scan(line, " # editor-wire-point %u %u %f %f %c", &index, &point, &px, &py,
                       &extra) != 4 ||
                index >= next->wires || point != next->wire[index].points ||
                point >= ED_WIRE_POINTS || !isfinite(px) || !isfinite(py) || fabsf(px) > 100000 ||
                fabsf(py) > 100000) {
                ok = false;
                break;
            }
            next->wire[index].point[point] = (EdPoint){px, py};
            next->wire[index].points++;
        }
        if (strstr(line, "# editor-increment") == line ||
            strstr(line, "# editor-increment") == line + 1) {
            unsigned enabled, unit;
            char extra;
            if (cd_record_scan(line, " # editor-increment %u %u %u %c", &n, &enabled, &unit, &extra) != 3 ||
                n >= next->nodes || enabled > 1 ||
                (cd_is_resistor(next->node[n].type) ? unit > 2
                 : (next->node[n].type == CD_CAPACITOR || next->node[n].type == CD_CAPACITOR_POL)
                     ? unit > 6 || (unit < 3 && (enabled || unit != 0))
                     : true)) {
                ok = false;
                break;
            }
            /* Legacy per-instance flags no longer override the config capability. */
            next->node[n].increment_unit =
                unit == 0 && !cd_is_resistor(next->node[n].type)
                    ? ed_value_unit(next->node[n].type, next->node[n].rate)
                    : unit;
        }
        if (strstr(line, "# editor-value-unit") == line ||
            strstr(line, "# editor-value-unit") == line + 1) {
            unsigned unit;
            char extra;
            if (cd_record_scan(line, " # editor-value-unit %u %u %c", &n, &unit, &extra) != 2 ||
                n >= next->nodes ||
                (cd_is_resistor(next->node[n].type)  ? unit > 2
                 : next->node[n].type == CD_INDUCTOR ? unit < 10 || unit > 13
                 : next->node[n].type == CD_CAPACITOR || next->node[n].type == CD_CAPACITOR_POL
                     ? unit < 3 || unit > 6
                     : true)) {
                ok = false;
                break;
            }
            next->node[n].increment_unit = unit;
        }
        char model[48], tail;
        int count = cd_record_scan(line, " # editor-model %u %47s %c", &n, model, &tail);
        if (count < 0) { ok = false; break; }
        if (count >= 2) {
            if (count != 2 || n >= next->nodes ||
                strspn(model, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") !=
                    strlen(model)) {
                ok = false;
                break;
            }
            memset(next->node[n].model, 0, sizeof next->node[n].model);
            snprintf(next->node[n].model, sizeof next->node[n].model, "%s", model);
        }
        count = cd_record_scan(line, " # editor-mirror %u %u", &n, &mirror);
        if (count < 0) { ok = false; break; }
        if (count == 2) {
            if (n >= next->nodes || mirror > 3) {
                ok = false;
                break;
            }
            next->node[n].mirror = mirror;
        }
        count = cd_record_scan(line, " # editor-rotation %u %u", &n, &rotation);
        if (count < 0) { ok = false; break; }
        if (count == 2) {
            if (n >= next->nodes || rotation > 3) {
                ok = false;
                break;
            }
            next->node[n].rotation = rotation;
        }
        count = cd_record_scan(line, " # editor-pos %u %f %f", &n, &x, &y);
        if (count < 0) { ok = false; break; }
        if (count == 3) {
            if (n >= next->nodes || !isfinite(x) || !isfinite(y) || fabsf(x) > 100000 ||
                fabsf(y) > 100000) {
                ok = false;
                break;
            }
            next->node[n].x = x;
            next->node[n].y = y;
        }
    }
    if (ferror(f))
        ok = false;
    fclose(f);
    if(ok)for(unsigned n=0;n<next->nodes;n++)if(!notes_valid(&next->node[n])) {
        snprintf(note_error,sizeof note_error,"Invalid note on node %u: maximum %u bytes; valid UTF-8 required",n,(unsigned)ED_NOTE_TEXT);ok=false;break;
    }
    if (ok) {
        for (unsigned n = 0; n < next->nodes; n++)
            if (legacy_mux[n])
                lm_expand_mux(&next->node[n].logic);
        for (unsigned w = 0; w < next->wires; w++) {
            EdWire *wire = &next->wire[w];
            if (legacy_mux[wire->source] && (wire->flags & 1) && wire->output >= 2)
                wire->output += 6;
            if (legacy_mux[wire->target] && !(wire->flags & 2) && wire->input >= 2)
                wire->input += 6;
        }
    }
    if (ok) {
        unsigned legacy_count = next->nodes;
        for (unsigned i = 0; i < legacy_count; i++)
            if (next->node[i].type == CD_LED) {
                if (next->nodes + 2 > CD_MAX_NODES || next->wires + 2 > CD_MAX_WIRES) {
                    ok = false;
                    break;
                }
                next->node[i].type = CD_LED2;
                next->node[i].rate = 1;
                strcpy(next->node[i].model, "generic");
                next->node[i].led_vf = 2.1;
                next->node[i].led_max = .030;
                next->node[i].led_rs = 20;
                unsigned resistor = next->nodes;
                ed_add(next, CD_RESISTOR, next->node[i].x - 144, next->node[i].y);
                next->node[resistor].rate = 330;
                for (unsigned w = 0; w < next->wires; w++) {
                    EdWire *wire = &next->wire[w];
                    if (wire->target == i && !(wire->flags & 2))
                        wire->target = resistor;
                    if (wire->source == i && (wire->flags & 1))
                        wire->source = resistor;
                }
                unsigned ground = next->nodes;
                ed_add(next, CD_GND, next->node[i].x + 144, next->node[i].y);
                next->wire[next->wires++] = (EdWire){resistor, 0, i, 0, 0, 0, 0, 0, {{0, 0}}, 0, 0};
                next->wire[next->wires++] = (EdWire){i, 0, ground, 0, 2, 0, 0, 0, {{0, 0}}, 0, 0};
            }
        if (ok && !ed_migrate_clocks(next, error, cap)) {
            free(next);
            ed_memory_rollback(memory_checkpoint);ed_audio_rollback(audio_checkpoint);
            return false;
        }
        if (ok && !ed_limits_check(next->nodes, next->wires, note_error, sizeof note_error))
            ok = false;
        if(ok)ok=ed_bus_valid(next,NULL,error,cap);
        if(ok)ed_bus_sync(next);
        if (ok) {
            cd_circuit *built = ed_build(next, error, cap);
            if (!built)
                ok = false;
            cd_destroy(built);
        }
    }
    if (ok)
        *d = *next;
    free(next);
    if (!ok) {
        ed_memory_rollback(memory_checkpoint);ed_audio_rollback(audio_checkpoint);
        return bad(error, cap, *note_error?note_error:"Invalid layout or file read failure");
    }
    if (error && cap)
        *error = 0;
    return true;
}
/* Load a schematic file into the destination document. */
bool ed_load(EdDocument *d, const char *path, char *error, size_t cap) {
    if (!d) return bad(error, cap, "Missing document");
    FILE *f = ed_load_snapshot(path,error,cap);
    return f ? ed_load_document(d,f,error,cap) : false;
}
/* Load an embedded design through the same reader as a file on disk. */
bool ed_load_bytes(EdDocument *d,const void *bytes,size_t size,char *error,size_t cap) {
    if(!d || !bytes || !size || size>CD_EDITOR_DESIGN_MAX_BYTES || memchr(bytes,0,size))
        return bad(error,cap,"Invalid embedded circuit (missing data, NUL bytes or over 64 MiB)");
    FILE *f=ed_snapshot_stream();
    if(!f) return bad(error,cap,"Cannot create circuit snapshot");
    bool pending_cr=false;
    if(!ed_snapshot_write(f,bytes,size,&pending_cr) || !ed_snapshot_finish(f,pending_cr)) {
        fclose(f);return bad(error,cap,"Cannot snapshot embedded circuit");
    }
    return ed_load_document(d,f,error,cap);
}

/* Write the circuit and editor metadata to an atomic save file. */
static bool ed_save_impl(const EdDocument *d, const char *path, char *error, size_t cap, const char *recovery_source) {
    if (!d || !ed_title_valid(d->title))
        return bad(error,cap,"Circuit title must contain at most 72 printable ASCII characters");
    if(!nt_text_length(d->guided_title,sizeof d->guided_title,false,NULL))
        return bad(error,cap,"Invalid guided title (maximum 72 UTF-8 bytes, no line breaks)");
    if (!recovery_source && !ed_ref_validate(d, error, cap)) return false;
    cd_circuit *c = ed_build(d, error, cap);
    if (!c)
        return false;
    int failed = cd_fault_node(c);
    if (failed >= 0 && cd_led_failed(c, (unsigned)failed)) {
        bad(error, cap, cd_error(c));
        cd_destroy(c);
        return false;
    }
    cd_destroy(c);
    char temp[ED_PATH_MAX + 32];
    if (!path || !*path || strlen(path) >= ED_PATH_MAX)
        return bad(error, cap, "Invalid or overlong file path");
    snprintf(temp, sizeof temp, "%s.editor-tmp", path);
    /* Exclusive create avoids overwriting unrelated temporary files. */
    FILE *f = fopen(temp, "wbx");
    if (!f)
        return bad(
            error, cap,
            "Cannot create save temporary file (check path, permissions, or stale .editor-tmp)");
    bool ok = fprintf(f, "LG1\n# Layout comments are ignored by the CLI.\n") > 0;
    ok &= fprintf(f,"# circuit-title: %s\n",d->title)>0;
    if (recovery_source) {
        char label[ED_PATH_MAX];
        snprintf(label,sizeof label,"%s",*recovery_source?recovery_source:"Untitled circuit");
        for (unsigned i=0;label[i];++i)
            if ((unsigned char)label[i]<32) label[i]='?';
        ok &= fprintf(f,"# recovery-source: %s\n",label)>0;
    }
    if(*d->guided_title) ok &= fprintf(f,"# guided-title: %s\n",d->guided_title)>0;
    for (unsigned i = 0; i < d->nodes; i++) {
        const EdNode *n = &d->node[i];
        ok &= fprintf(f, "node %s %u %u %.17g\n", cd_type_name(n->type), n->inputs, n->initial,
                      n->rate) > 0;
        if (cd_is_transistor(n->type))
            ok &= lb_write(f, i, &n->transistor);
        ok &= fprintf(f,"# editor-overbars %u %u\n",i,n->text_overbars?1u:0u)>0;
        if (*n->designator)
            ok &= fprintf(f, "# editor-designator %u %s\n", i, n->designator) > 0;
        ok &= notes_write(f, i, n);
        if(cd_is_audio_device(n->type)){size_t size=0;const unsigned char*data=ed_audio_bytes(n,&size);ok &= av_write(f,i,n->audio_volume,n->audio_mute,n->audio_loop,n->audio_autoplay,n->audio_demo,data,size);}
        if (n->type == CD_SCOPE)
            ok &= fprintf(f,"# editor-scope-scale %u %u %.17g %.17g\n",i,
                          (unsigned)n->scope_manual,n->scope_volts_per_div,n->scope_centre)>0;
        if (n->type == CD_SCOPE)
            ok &= fprintf(f, "# editor-scope %u %u %.17g %u %.17g\n", i,
                          (unsigned)n->scope_mode, n->scope_level,
                          (unsigned)n->scope_falling, n->scope_span) > 0;
        if (cd_header_pins(n->type))
            ok &= fprintf(f, "jumpers %u %u\n", i, n->jumpers) > 0;
        if (cd_is_flipflop(n->type))
            ok &= lf_write(f, i, &n->ff);
        if(cd_is_parallel(n->type)){
            EdMemory*s=ed_memory_find(n->memory_id);
            if(!s)ok=false;
            else{
                unsigned size=s->data?s->image_bytes:0;
                if(n->type==CD_EEPROM64)ok &= fprintf(f,"parallel-protect %u %u\n",i,s->protected_data?1u:0u)>0;
                ok &= fprintf(f,"parallel-size %u %u %u\n",i,size,n->parallel_cs)>0;
                for(unsigned p=0;p<size;p+=64){ok &= fprintf(f,"parallel-data %u %u ",i,p)>0;
                    for(unsigned k=p;k<size&&k<p+64;k++)ok &= fprintf(f,"%02x",s->data[k])>0;
                    ok &= fputc('\n',f)!=EOF;}
            }
        }
        if (n->type == CD_EEPROM1026 || n->type == CD_MCP7940N) {
            ok &= em_write(f, i, &n->eeprom);
            EdMemory *s = ed_memory_find(n->memory_id);
            if (!s)
                ok = false;
            else if (s->data)
                ok &= em_data_write(f, i, s->data);
            if (s && s->has_rtc)
                ok &= fprintf(f, "rtc-state %u %.17g %.17g %.17g %.17g %.17g %u\n", i,
                              s->rtc.fraction, s->rtc.phase, s->rtc.raw_phase, s->rtc.startup,
                              s->rtc.failure, s->rtc.flags) > 0;
        }
        if(n->type==CD_CRYSTAL)ok &= cx_write(f,i,&n->crystal);
        if (n->type == CD_CRYSTAL)
            ok &= fprintf(f, "crystal %u %.17g %.17g\n", i, n->crystal_min, n->crystal_max) > 0;
        if(n->type==CD_VOLTMETER||n->type==CD_AMMETER)ok &= cm_write(f,i,n->meter_mode,n->meter_span);
        if(n->type==CD_AC_SOURCE){ok &= ca_write(f,i,&n->ac);ok &= fprintf(f,"# editor-ac-rms %u %u\n",i,n->ac_rms?1u:0u)>0;}
        if(n->type==CD_TRANSFORMER)ok &= ct_write(f,i,&n->transformer);
        if (n->type == CD_NE555)
            ok &= lt_write(f, i, &n->timer);
        if (cd_is_diode(n->type))
            ok &= ld_write(f, i, &n->diode);
        if (cd_is_logic(n->type))
            ok &= lm_write(f, i, &n->logic);
        ok &= fprintf(f, "# editor-model %u %s\n", i, *n->model ? n->model : "generic") > 0;
        if (cd_is_resistor(n->type) || n->type == CD_CAPACITOR || n->type == CD_CAPACITOR_POL ||
            n->type == CD_INDUCTOR)
            ok &= fprintf(f, "# editor-value-unit %u %u\n", i,
                          n->increment_unit == 0 && !cd_is_resistor(n->type)
                              ? ed_value_unit(n->type, n->rate)
                              : n->increment_unit) > 0;
        if (n->type == CD_CLOCK && n->inputs == 1)
            ok &= fprintf(f, "clock-voltage %u %.17g\n", i, n->supply) > 0;
        if (n->type == CD_PWR)
            ok &= fprintf(f, "power-voltage %u %.17g\n", i, n->supply) > 0;
        if (n->type == CD_POTENTIOMETER)
            ok &= fprintf(f,"pot-position %u %.17g\n",i,n->pot_position)>0;
        if (n->type == CD_LED2 || n->type==CD_LED8 || cd_is_display7(n->type))
            ok &= fprintf(f, "led-model %u %.17g %.17g %.17g\n", i, n->led_vf, n->led_max,
                          n->led_rs) > 0;
        ok &= fprintf(f, "# editor-mirror %u %u\n", i, n->mirror) > 0;
        ok &= fprintf(f, "# editor-rotation %u %u\n", i, n->rotation) > 0;
        ok &= fprintf(f, "# editor-pos %u %.3f %.3f\n", i, n->x, n->y) > 0;
    }
    for (unsigned i = 0; i < d->nodes; i++) {
        const EdNode *n = &d->node[i];
        if (n->type == CD_NET_LABEL) {
            ok &= fprintf(f, "net-label %u %s\n", i, n->net_label) > 0;
            ok &= fprintf(f, "# editor-net-tag %u %u\n", i, n->net_tag ? 1 : 0) > 0;
        }
        if (n->rail_id)
            ok &= fprintf(f, "rail %u %u %s\n", i, n->rail_id, n->rail_label) > 0;
        if (n->rail_default)
            ok &= fprintf(f, "# editor-rail-default %u\n", i) > 0;
        if (n->rail_external)
            ok &= fprintf(f, "rail-external %u 1\n", i) > 0;
        if (n->rail_managed)
            ok &= fprintf(f, "rail-bind %u %u %u\n", i, n->power_id, n->ground_id) > 0;
    }
    ok &= fprintf(f, "rail-next %u\n", d->next_rail_id) > 0;
    for (unsigned i = 0; i < d->wires; i++) {
        const EdWire *w = &d->wire[i];
        for (unsigned k = 0; k < w->points; k++)
            ok &= fprintf(f, "# editor-wire-point %u %u %.9g %.9g\n", i, k, w->point[k].x,
                          w->point[k].y) > 0;
        if (w->route_axis)
            ok &= fprintf(f, "# editor-wire-route %u %u %.9g\n", i, w->route_axis, w->route) > 0;
        if (w->flags)
            ok &= fprintf(f, "join %u %u %u %u %u %u\n", w->source, !(w->flags & 1), w->output,
                          w->target, (w->flags & 2) != 0, w->input) > 0;
        else
            ok &= fprintf(f, "wire %u %u %u %u\n", w->source, w->output, w->target, w->input) > 0;
    }
    ok &= eb_write(d,f);
    if (!cd_finish_save(f, temp, path, ok))
        return bad(error, cap, "Save failed; original file was retained");
    if (error && cap)
        *error = 0;
    return true;
}

/* Save the current editable schematic to a design file. */
bool ed_save(const EdDocument *d, const char *path, char *error, size_t cap) {
    return ed_save_impl(d,path,error,cap,NULL);
}
/* Save an emergency copy with the original document path. */
bool ed_save_recovery(const EdDocument *d, const char *path, const char *source, char *error, size_t cap) {
    return ed_save_impl(d,path,error,cap,source?source:"");
}
