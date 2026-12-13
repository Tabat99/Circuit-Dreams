/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Component geometry, transforms, pin locations, and selection bounds. */
#include "geometry.h"
#include "opamp_layout.h"
#include "lm386_layout.h"
#include "note_text.h"
#include "standard_parts.h"
#include <math.h>
#include <string.h>
/* Identify logic components that use the gate geometry. */
static bool ed_logic_gate(cd_type t) { return t >= CD_AND && t <= CD_XNOR; }
/* Identify components drawn as rail taps. */
static bool ed_rail_tap(cd_type t) { return t == CD_SUPPLY_TAP || t == CD_GROUND_TAP; }
/* Identify the switch types that share symbol geometry. */
static bool ed_switch(cd_type t) { return t == CD_SWITCH || t == CD_SWITCH2 || t == CD_SWITCH3; }
/* Identify components that use schematic symbol geometry. */
static bool ed_symbol(cd_type t) {
    if(t==CD_POTENTIOMETER)return false;
    return t==CD_SPEAKER || t==CD_LM386 || cd_is_opamp_section(t) || t == CD_NET_LABEL || t == CD_INDUCTOR || cd_is_transistor(t) ||
           (cd_is_resistor(t) && !cd_resistor_elements(t)) || t == CD_CAPACITOR ||
           t == CD_CAPACITOR_POL || t == CD_LED2 || t == CD_VOLTMETER || t == CD_AMMETER ||
           cd_is_diode(t);
}
/* Return the display width of the node. */
float ed_node_width(const EdNode *n) {
    if(n->section_box)return n->section_width;
    if(n->type==CD_SPEAKER)return 128;
    if(n->type==CD_LM386)return ED_LM386_WIDTH;
    if(cd_is_opamp_section(n->type))return 112;
    if(cd_is_audio_device(n->type))return n->type==CD_AUDIO_OUTPUT?176:288;
    if (ed_standard_ic(n->type)) return n->type==CD_TRANSCEIVER245?288:256;
    if (n->type == CD_POTENTIOMETER || n->type == CD_SPDT || cd_is_display7(n->type)) return 176;
    if (n->type == CD_NET_LABEL)
        return ceilf(fmaxf(n->net_tag ? 80 : 32, (n->net_tag ? 24 : 8) + 8 * ed_text_columns(n->net_label,n->text_overbars)) /
                     16) *
               16;
    if (cd_is_transistor(n->type))
        return 80;
    if (cd_resistor_elements(n->type))
        return 96;
    if (n->type == CD_NOTE) {
        char value[ED_NOTE_TEXT + 1];
        EdTextRow rows[ED_NOTE_TEXT + 1];
        size_t columns;
        ed_note_text(n, value);
        nt_canvas_format(value, rows, ED_NOTE_TEXT + 1, &columns,n->text_overbars);
        return (8 + 8 * (float)columns) * (float)(n->note_size + 1);
    }
    if (cd_header_pins(n->type))
        return 96;
    if (n->type == CD_MCP7940N || n->type == CD_I2CMASTER)
        return 176;
    if (n->type == CD_EEPROM1026)
        return 176;
    if(cd_is_regulator(n->type))return 176;
    if(n->type==CD_AC_SOURCE||n->type==CD_TRANSFORMER)return 176;
    if (n->type == CD_BATTERY)
        return 112;
    if (n->type == CD_CRYSTAL)
        return 192;
    if ((n->type == CD_COUNTER16X || n->type == CD_COUNTER19X))
        return 256;
    if ((n->type == CD_COMPARATOR85 || n->type == CD_COMPARATOR684 || n->type == CD_COMPARATOR686 ||
         n->type == CD_COMPARATOR688))
        return 288;
    if ((n->type == CD_DECODER138 || n->type == CD_DECODER42))
        return 224;
    if (n->type == CD_HCT573)
        return 192;
    if (n->type == CD_MUX2)
        return 192;
    if (n->type == CD_NE555)
        return 144;
    if (n->type == CD_JUNCTION)
        return 0;
    if (ed_rail_tap(n->type))
        return 40;
    if (ed_symbol(n->type))
        return 112;
    if (cd_is_marker(n->type)) return 80;
    if (n->type == CD_PWR || n->type == CD_GND)
        return 80;
    if (ed_logic_gate(n->type))
        return 96;
    /* Memory labels and scope traces need more horizontal space. */
    if (n->type == CD_TFF || n->type == CD_LATCH || n->type == CD_DFF || n->type == CD_DFFA ||
        n->type == CD_JK || n->type == CD_JKA || n->type == CD_SCOPE)
        return 144;
    return 112.0f;
}
/* Return the visible inputs. */
unsigned ed_visible_inputs(const EdNode *n) {
    if(n->type==CD_LM319)return n->inputs;
    if(cd_audio_rails(n->type)&&n->rail_managed)return n->inputs-2;
    if (n->type == CD_MCP7940N)
        return 5;
    if (n->type == CD_I2CMASTER)
        return 2;
    if (n->type == CD_EEPROM1026)
        return 6;
    if (cd_is_logic(n->type))
        return n->inputs - 2;
    if (n->type == CD_CLOCK)
        return 1;
    if (n->type == CD_NE555)
        return 4;
    return n->inputs;
}
/* Return the visible outputs. */
unsigned ed_visible_outputs(const EdNode *n) {
    if(n->type==CD_TRANSCEIVER245 || (cd_is_parallel(n->type)&&n->type>=CD_EEPROM64))return 0;
    return n->type == CD_PWR || n->type == CD_GND ? 0 : ed_outputs(n->type);
}
/* Resolve a component to the variant used by the generic IC symbol. */
const char *ed_ic_device_variant(const EdNode *n) {
    if(ed_standard_ic(n->type)) return *n->logic.part?n->logic.part:"Generic";
    if (!(cd_is_flipflop(n->type) || n->type == CD_LATCH || n->type == CD_NE555 ||
          n->type == CD_HCT573 || (n->type == CD_DECODER138 || n->type == CD_DECODER42) ||
          (n->type == CD_COMPARATOR85 || n->type == CD_COMPARATOR684 ||
           n->type == CD_COMPARATOR686 || n->type == CD_COMPARATOR688) ||
          n->type == CD_COUNTER16X || n->type == CD_COUNTER19X || n->type == CD_MUX2 ||
          n->type == CD_EEPROM1026 || n->type == CD_MCP7940N))
        return NULL;
    if (n->type == CD_EEPROM1026 || n->type == CD_MCP7940N)
        return n->eeprom.part;
    if (cd_is_logic(n->type) && *n->logic.part)
        return n->logic.part;
    if (cd_is_flipflop(n->type) && *n->ff.part)
        return n->ff.part;
    return *n->model && strcmp(n->model, "generic") ? n->model : "Generic";
}
/* Return the display height of the node. */
float ed_node_height(const EdNode *n) {
    if(n->section_box)return n->section_height;
    if(n->type==CD_SPEAKER)return 144;
    if(n->type==CD_LM386)return ED_LM386_HEIGHT;
    if(cd_is_opamp_section(n->type))return 112;
    if(n->type==CD_AUDIO_OUTPUT)return 112;
    if(n->type==CD_PSG_PLAYER)return 444;
    if(n->type==CD_SN76489)return 444;
    if(cd_is_regulator(n->type))return 128;
    if(cd_is_marker(n->type))return 64;
    if(n->type==CD_AC_SOURCE||n->type==CD_TRANSFORMER)return 160;
    if(n->type==CD_POTENTIOMETER)return 128;
    if(n->type==CD_SPDT)return 112;
    if(n->type==CD_TRANSCEIVER245) return 412;
    if (n->type == CD_NET_LABEL)
        return 56;
    if (n->type == CD_BATTERY || n->type == CD_CRYSTAL)
        return 96;
    if (cd_resistor_elements(n->type))
        return 56 + 16 * (float)(cd_resistor_elements(n->type) - 1);
    if (n->type == CD_NOTE) {
        char value[ED_NOTE_TEXT + 1];
        EdTextRow rows[ED_NOTE_TEXT + 1];
        ed_note_text(n, value);
        size_t columns;
        size_t lines = nt_canvas_format(value, rows, ED_NOTE_TEXT + 1, &columns,n->text_overbars);
        return (16 + 18 * (float)(lines - 1)) * (float)(n->note_size + 1);
    }
    if (cd_is_transistor(n->type))
        return 112;
    if (ed_rail_tap(n->type))
        return 56;
    if (n->type == CD_JUNCTION)
        return 0;
    if (ed_symbol(n->type))
        return 96;
    if (ed_logic_gate(n->type))
        return 72 + ED_PIN_PITCH * (float)(ed_visible_inputs(n) - 1);
    unsigned pins =
        ed_visible_inputs(n) > ed_visible_outputs(n) ? ed_visible_inputs(n) : ed_visible_outputs(n);
    float last = 44 + ED_PIN_PITCH * (float)(pins ? pins - 1 : 0);
    if (ed_switch(n->type) || cd_is_push_button(n->type))
        return last + 36;
    if (n->type == CD_SCOPE)
        return 128;
    if (n->type == CD_LED)
        return 116;
    if (n->type == CD_UNUSED7)
        return 80;
    return ceilf((last + 14) / 8) * 8 + (n->rail_managed && cd_needs_rails(n->type) ? 32 : 0) +
           (ed_ic_device_variant(n) ? 16 : 0);
}
/* Return the display width of the node visual. */
float ed_node_visual_width(const EdNode *n) {
    float width = ed_node_width(n);
    if (cd_header_pins(n->type))
        for (unsigned row = 0; row < ED_NOTE_LINES; row++)
            if (*n->notes[row])
                width = fmaxf(width, ed_node_width(n) + 20 + 8 * (float)ed_text_columns(n->notes[row],n->text_overbars));
    return width;
}
/* Calculate the component's rotation and reflection pivot. */
void ed_node_pivot(const EdNode *n, float *x, float *y) {
    if(n->type==CD_LM386){*x=n->x+96;*y=n->y+ED_LM386_CENTRE;return;}
    if (n->type == CD_NET_LABEL) {
        *x = n->x;
        *y = n->y + 44;
        return;
    }
    if (ed_rail_tap(n->type)) {
        *x = n->x + 16;
        *y = n->y + (n->type == CD_SUPPLY_TAP ? 44 : 12);
        return; /* Rotate/flip one-terminal symbols about their connection point. */
    }
    if (n->type == CD_JUNCTION) {
        *x = n->x;
        *y = n->y;
        return;
    }
    *x = n->x + (ed_symbol(n->type) ? 48 : (roundf(ed_node_width(n) / 32) * 16));
    *y = n->y + 44;
}
/* Transform a symbol point around its rotation and reflection pivot. */
void ed_node_point(const EdNode *n, float *x, float *y, bool inverse) {
    float cx, cy;
    ed_node_pivot(n, &cx, &cy);
    float dx = *x - cx, dy = *y - cy;
    if (inverse) {
        if (n->mirror & 1)
            dx = -dx;
        if (n->mirror & 2)
            dy = -dy;
    }
    unsigned turns = inverse ? (4 - n->rotation) % 4 : n->rotation;
    for (unsigned k = 0; k < turns; k++) {
        float t = dx;
        dx = -dy;
        dy = t;
    }
    if (!inverse) {
        if (n->mirror & 1)
            dx = -dx;
        if (n->mirror & 2)
            dy = -dy;
    }
    *x = cx + dx;
    *y = cy + dy;
}
/* Calculate a terminal position in schematic coordinates. */
void ed_node_pin(const EdNode *n, bool out, unsigned p, bool transformed, float *x, float *y) {
    *x = (*n).x + (out ? ed_node_width(n) : 0);
    *y = (*n).y + ((*n).type == CD_JUNCTION ? 0 : 44 + ED_PIN_PITCH * (float)p);
    if(n->type==CD_LM386){
        float px,py;ed_lm386_pin(out,p,&px,&py);*x=n->x+px;*y=n->y+py;
    }
    if(cd_is_opamp_section(n->type)){
        *y=n->y+(out?60:p<2?44+32*(float)p:p==2?ED_OPAMP_SUPPLY_TOP:ED_OPAMP_SUPPLY_BOTTOM);
        if(!out&&p>=2)*x=n->x+ED_OPAMP_SUPPLY_X;
    }
    if(cd_is_parallel(n->type)&&n->type>=CD_EEPROM64&&!out){
        unsigned a=cd_parallel_address_bits(n->type);
        if(p>=a+8)*y=n->y+44+ED_PIN_PITCH*(float)(p-8);
        if(p>=a&&p<a+8){*x=n->x+ed_node_width(n);*y=n->y+44+ED_PIN_PITCH*(float)(p-a);}
    }
    if(n->type==CD_TRANSCEIVER245 && !out) {
        *x=n->x+((p>=8 && p<16)?ed_node_width(n):0);
        *y=n->y+44+ED_PIN_PITCH*(float)(p<8?p:p-8);
    }
    if (cd_resistor_elements((*n).type))
        *y = (*n).y + 44 + 16 * (float)p;
    if (ed_logic_gate((*n).type) && out)
        *y = (*n).y + 44 + 16 * (float)(ed_visible_inputs(n) - 1);
    if (n->type == CD_COUNTER19X && out)
        *y = n->y + 76 + ED_PIN_PITCH * p;
    if (n->type == CD_COUNTER16X && out)
        *y = n->y + 108 + ED_PIN_PITCH * p;
    if (n->type == CD_COMPARATOR686 && out)
        *y = n->y + 300 + 32 * p;
    if (n->type == CD_COMPARATOR684 && out)
        *y = n->y + 268 + 32 * p;
    if (n->type == CD_COMPARATOR688 && out)
        *y = n->y + 300;
    if (n->type == CD_COMPARATOR85 && out)
        *y = n->y + 172 + ED_PIN_PITCH * p;
    if ((*n).type == CD_MUX2 && out)
        *y = (*n).y + 60 + 64 * (float)p;
    if (cd_is_transistor((*n).type))
        *y = (*n).y + (out ? (p ? 76 : 44) : 60);
    if (ed_rail_tap((*n).type)) {
        *x = (*n).x + 16;
        *y = (*n).y + ((*n).type == CD_SUPPLY_TAP ? 44 : 12);
    }
    if (transformed)
        ed_node_point(n, x, y, false);
}
/* Calculate the rectangle occupied by the designator label. */
bool ed_designator_label_rect(const EdNode *n, float *x, float *y, float *w, float *h) {
    if (!*n->designator || !ed_symbol(n->type) || cd_is_opamp_section(n->type) || n->type==CD_LM386 || n->type==CD_SPEAKER) return false;
    float cx=n->x+(cd_is_transistor(n->type)?40:56);
    float cy=n->y+(cd_is_transistor(n->type)?60:44);
    ed_node_point(n,&cx,&cy,false);
    *w=8*(float)strlen(n->designator);*h=16;
    if(n->rotation%2){*x=cx+(cd_is_transistor(n->type)?40:32);*y=cy-8;}
    else {*x=cx-*w/2;*y=cy-(cd_is_transistor(n->type)?56:42);}
    return true;
}
/* Calculate the bounds of the node. */
void ed_node_bounds(const EdNode *n, bool visual, float *x, float *y, float *w, float *h) {
    float width = visual ? ed_node_visual_width(n) : ed_node_width(n), height = ed_node_height(n);
    float x0 = INFINITY, y0 = INFINITY, x1 = -INFINITY, y1 = -INFINITY;
    for (unsigned corner = 0; corner < 4; corner++) {
        float px = n->x + (corner & 1 ? width : 0), py = n->y + (corner & 2 ? height : 0);
        ed_node_point(n, &px, &py, false);
        x0 = fminf(x0, px);
        y0 = fminf(y0, py);
        x1 = fmaxf(x1, px);
        y1 = fmaxf(y1, py);
    }
    if (visual) {
        float lx,ly,lw,lh;
        if(ed_designator_label_rect(n,&lx,&ly,&lw,&lh)) {
            x0=fminf(x0,lx);y0=fminf(y0,ly);
            x1=fmaxf(x1,lx+lw);y1=fmaxf(y1,ly+lh);
        }
    }
    *x = x0;
    *y = y0;
    *w = x1 - x0;
    *h = y1 - y0;
}
