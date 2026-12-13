/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Initial-state circuit diagnostics for rails, wiring, and connectivity. */
#include "circuit_check.h"
#include <stdio.h>
#include <math.h>
#include <string.h>

/* Append a diagnostic finding to the bounded check report. */
static void finding(EdCheckReport *r, EdCheckSeverity severity, int node, int wire,
                    const char *text) {
    if (severity == ED_CHECK_ERROR)
        r->errors++;
    else if (severity == ED_CHECK_WARNING)
        r->warnings++;
    else
        r->information++;
    if (r->count == ED_CHECK_MAX) {
        r->omitted++;
        return;
    }
    EdCheckFinding *f = &r->finding[r->count++];
    f->severity = severity;
    f->node = node;
    f->wire = wire;
    snprintf(f->text, sizeof f->text, "%s", text);
}

/* Test whether two wires connect the same terminals in either direction. */
bool ed_check_duplicate_wire(const EdWire *a, const EdWire *b) {
    bool as = (a->flags & 1) == 0, at = (a->flags & 2) != 0;
    bool bs = (b->flags & 1) == 0, bt = (b->flags & 2) != 0;
    return (a->source == b->source && a->output == b->output && as == bs &&
            a->target == b->target && a->input == b->input && at == bt) ||
           (a->source == b->target && a->output == b->input && as == bt &&
            a->target == b->source && a->input == b->output && at == bs);
}

/* World-space tolerance, independent of zoom. A point crossing or touching
   endpoint has zero shared length and is deliberately excluded. */
bool ed_check_segment_overlap(EdPoint a, EdPoint b, EdPoint c, EdPoint d) {
    const double eps = 0.01;
    double dx = (double)b.x-a.x, dy = (double)b.y-a.y;
    double length = hypot(dx, dy);
    if (!isfinite(length) || length <= eps) return false;
    double ux=dx/length, uy=dy/length;
    double cx=(double)c.x-a.x, cy=(double)c.y-a.y;
    double ex=(double)d.x-a.x, ey=(double)d.y-a.y;
    if (!isfinite(cx) || !isfinite(cy) || !isfinite(ex) || !isfinite(ey) ||
        fabs(cx*uy-cy*ux)>eps || fabs(ex*uy-ey*ux)>eps) return false;
    double p=cx*ux+cy*uy, q=ex*ux+ey*uy;
    return fmin(length,fmax(p,q))-fmax(0,fmin(p,q)) > eps;
}

/* Identify a component that provides or routes a ground reference. */
static bool ground_infrastructure(cd_type t) {
    return cd_is_power_rail(t) || cd_is_ground_rail(t) || t==CD_SUPPLY_TAP || t==CD_GROUND_TAP ||
           t==CD_JUNCTION || t==CD_NOTE || t==CD_NET_LABEL;
}
/* Classify a terminal's connection to a ground reference. */
static bool ground_contact(cd_type t) {
    return t==CD_SPDT || t==CD_SWITCH || t==CD_SWITCH2 || t==CD_SWITCH3 ||
           cd_dip_positions(t) || cd_is_push_button(t) || cd_header_pins(t);
}
/* Return the name used for the ground. */
static void ground_name(const EdDocument *d,unsigned n,char *text,size_t cap) {
    const EdNode *node=&d->node[n];
    if(*node->designator) snprintf(text,cap,"%s",node->designator);
    else snprintf(text,cap,"%s (node %u)",cd_type_name(node->type),n);
}
#define ED_GROUND_PINS (CD_MAX_NODES*CD_PIN_STRIDE)
/* Check whether the ground is unreferenced. */
static int ground_unreferenced(const cd_circuit *c,unsigned n,bool out,unsigned p) {
    bool grounded=false;int section=cd_ground_section(c,n,out,p,&grounded);
    return grounded || section<0 || section>=ED_GROUND_PINS?-1:section;
}
#include "floating_check.h"
/* Find connected sections that lack a ground reference. */
void ed_ground_check(const EdDocument *d,const cd_circuit *c,EdCheckReport *r) {
    if(!d || !c || !r || d->nodes>CD_MAX_NODES || d->wires>CD_MAX_WIRES) return;
    for(unsigned n=0;n<d->nodes;n++)
        if(d->node[n].inputs>CD_MAX_INPUTS || ed_outputs(d->node[n].type)>CD_MAX_OUTPUTS) return;
    bool parts=false,ground=false,needs_ground=false;
    for(unsigned n=0;n<d->nodes;n++) {
        ground |= cd_is_ground_rail(d->node[n].type);
        parts |= !ground_infrastructure(d->node[n].type);
        needs_ground |= cd_needs_rails(d->node[n].type)||d->node[n].type==CD_LED;
    }
    if(!parts) return; /* Defining rails alone is not a circuit fault. */
    if(!ground&&needs_ground) {
        finding(r,ED_CHECK_WARNING,-1,-1,"No GROUND found. Place a GROUND component from POWER and connect the circuit's return path.");
        return;
    }
    /* Entries hold node index + 1. Keep separate supply/load classifications
       per solved section, rather than treating one isolated source as a
       missing ground for the whole design. */
    bool autonomous[ED_GROUND_PINS]={false},closed[ED_GROUND_PINS]={false},incomplete[ED_GROUND_PINS]={false},needs_reference[ED_GROUND_PINS]={false};
    fc_classify(d,c,autonomous,closed,incomplete,needs_reference);
    unsigned short load[ED_GROUND_PINS]={0}, supply[ED_GROUND_PINS]={0};
    bool wired[ED_GROUND_PINS]={false};
    for(unsigned i=0;i<d->wires;i++) {
        const EdWire *w=&d->wire[i];
        if(w->source>=d->nodes || w->target>=d->nodes || w->flags>3) continue;
        if(w->output<((w->flags&1)?d->node[w->source].inputs:ed_outputs(d->node[w->source].type)))
            wired[w->source*CD_PIN_STRIDE+((w->flags&1)?0:CD_PIN_OUTPUT)+w->output]=true;
        if(w->input<((w->flags&2)?ed_outputs(d->node[w->target].type):d->node[w->target].inputs))
            wired[w->target*CD_PIN_STRIDE+((w->flags&2)?CD_PIN_OUTPUT:0)+w->input]=true;
    }
    for(unsigned n=0;n<d->nodes;n++) {
        const EdNode *node=&d->node[n];cd_type t=node->type;
        if(cd_is_power_rail(t)) {
            int section=ground_unreferenced(c,n,true,0);
            if(section>=0 && !supply[section]) supply[section]=(unsigned short)(n+1);
            continue;
        }
        if(ground_infrastructure(t) || ground_contact(t)) continue;
        bool connected=false;
        for(unsigned side=0;side<2;side++)
            for(unsigned p=0;p<(side?ed_outputs(t):node->inputs);p++)
                if(wired[n*CD_PIN_STRIDE+(side?CD_PIN_OUTPUT:0)+p]) {
                    connected=true;
                    /* A floating digital signal is not evidence of missing
                       device ground. Its existing input check still applies. */
                    if(cd_needs_rails(t)) continue;
                    int section=ground_unreferenced(c,n,side!=0,p);
                    if(section>=0 && !load[section]) load[section]=(unsigned short)(n+1);
                }
        if(cd_needs_rails(t)) {
            unsigned pin=t==CD_NE555?5:t==CD_CLOCK?2:node->inputs?node->inputs-1:0;
            int section=ground_unreferenced(c,n,false,pin);
            if(section>=0 && !load[section]) load[section]=(unsigned short)(n+1);
        } else if(!connected) {
            unsigned pin=(t==CD_LED8 || cd_is_display7(t))?8:0;
            int section=ground_unreferenced(c,n,false,pin);
            if(section>=0 && !load[section]) load[section]=(unsigned short)(n+1);
        }
    }
    for(unsigned section=0;section<ED_GROUND_PINS;section++) {
        char text[192],name[64];
        if(load[section]) {
            unsigned n=load[section]-1;ground_name(d,n,name,sizeof name);
            if(autonomous[section]&&closed[section]&&!incomplete[section]&&!needs_reference[section]) {
                finding(r,ED_CHECK_INFO,(int)n,-1,ground?
                    "Isolated section: no ground reference assigned. Measure voltages between two terminals.":
                    "Floating circuit: no ground reference assigned. Measure voltages between two terminals.");
            } else {
                snprintf(text,sizeof text,autonomous[section]&&!needs_reference[section]?
                    "Floating section containing %s: possible open return or unconnected terminal. Check its connections.":
                    "Floating section containing %s: no ground reference. Check its return path; the isolation may be intentional.",name);
                finding(r,ED_CHECK_WARNING,(int)n,-1,text);
            }
        } else if(supply[section]) {
            unsigned n=supply[section]-1;const EdNode *node=&d->node[n];
            const char *label=*node->rail_label?node->rail_label:cd_type_name(node->type);
            int contact=-1;
            for(unsigned k=0;k<d->nodes && contact<0;k++) {
                const EdNode *sw=&d->node[k];
                if(!ground_contact(sw->type) || cd_header_pins(sw->type)) continue;
                for(unsigned p=0;p<ed_outputs(sw->type);p++) {
                    unsigned common=sw->type==CD_SPDT?0:p;
                    if(cd_ground_section(c,k,true,p,NULL)==(int)section &&
                       cd_ground_section(c,k,false,common,NULL)!=(int)section) {contact=(int)k;break;}
                }
            }
            if(contact>=0) {
                ground_name(d,(unsigned)contact,name,sizeof name);
                snprintf(text,sizeof text,"Unreferenced supply %.47s ends at an open contact of %.31s. This may be intentional; check its branch.",label,name);
            } else
                snprintf(text,sizeof text,"Unreferenced supply %.47s: its branch may be unused or disconnected. Check its wiring and open contacts.",label);
            finding(r,ED_CHECK_INFO,(int)n,-1,text);
        }
    }
}
#undef ED_GROUND_PINS

/* Inspect the current schematic and collect electrical and geometry findings. */
void ed_circuit_check(const EdDocument *d, EdCheckReport *r) {
    memset(r, 0, sizeof *r);
    if (!d || d->nodes > CD_MAX_NODES || d->wires > CD_MAX_WIRES) {
        finding(r, ED_CHECK_ERROR, -1, -1, "Invalid document limits.");
        return;
    }
    unsigned degree[CD_MAX_NODES] = {0};
    int first_wire[CD_MAX_NODES];
    for (unsigned i = 0; i < CD_MAX_NODES; i++)
        first_wire[i] = -1;
    bool power = false, ground = false, parts = false, needs_power = false;
    for (unsigned i = 0; i < d->nodes; i++) {
        cd_type t = d->node[i].type;
        power |= cd_is_power_rail(t);
        ground |= cd_is_ground_rail(t);
        needs_power |= cd_needs_rails(t);
        parts |=
            !cd_is_power_rail(t) && !cd_is_ground_rail(t) && t != CD_NOTE && t != CD_JUNCTION && t != CD_NET_LABEL;
    }
    if (parts && !ground && needs_power)
        finding(r, ED_CHECK_ERROR, -1, -1, "No GROUND found. Add a GROUND component from POWER.");
    if (parts && !power && needs_power)
        finding(r, ED_CHECK_WARNING, -1, -1,
                "No POWER rail found. Check whether this circuit needs one.");
    bool valid = true;
    for (unsigned i = 0; i < d->wires; i++) {
        const EdWire *w = &d->wire[i];
        if (w->source >= d->nodes || w->target >= d->nodes || w->flags > 3 ||
            w->output >= ((w->flags & 1) ? d->node[w->source].inputs
                                         : ed_outputs(d->node[w->source].type)) ||
            w->input >= ((w->flags & 2) ? ed_outputs(d->node[w->target].type)
                                        : d->node[w->target].inputs)) {
            finding(r, ED_CHECK_ERROR, -1, (int)i, "Invalid wire terminal. Reconnect this wire.");
            valid = false;
            continue;
        }
        degree[w->source]++;
        degree[w->target]++;
        first_wire[w->source] = first_wire[w->target] = (int)i;
    }
    for (unsigned i = 0; i < d->wires; i++)
        for (unsigned j = 0; j < i; j++)
            if (ed_check_duplicate_wire(&d->wire[i], &d->wire[j])) {
                char text[192];
                snprintf(text, sizeof text,
                         "Duplicate connection: wires %u and %u join the same terminals. Review before removing one.", j+1, i+1);
                finding(r, ED_CHECK_WARNING, -1, (int)i, text);
                break;
            }
    for (unsigned i = 0; i < d->nodes; i++) {
        const EdNode *n = &d->node[i];
        if(cd_is_marker(n->type)&&!degree[i])finding(r,ED_CHECK_WARNING,(int)i,-1,"Rail marker has no wire connection. Connect its pin to the supply or return.");
        if(cd_is_regulator(n->type)) {
            unsigned pins=0;
            for(unsigned k=0;k<d->wires;k++) {
                const EdWire*w=&d->wire[k];
                if(w->source==i)pins|=(w->flags&1)?1u<<w->output:4;
                if(w->target==i)pins|=(w->flags&2)?4:1u<<w->input;
            }
            if(pins!=7)finding(r,ED_CHECK_WARNING,(int)i,-1,"Regulator requires wired IN, GND and OUT pins. Check all three connections.");
        }
        if(cd_is_audio_device(n->type)) {
            unsigned required=n->type==CD_SN76489?11:n->type==CD_PSG_PLAYER?1:cd_is_opamp(n->type)?2*cd_opamp_sections(n->type):n->type==CD_LM386?2:2;
            bool missing=false;for(unsigned p=0;p<required;p++)missing|=!fc_wired(d,i,false,p);
            if(missing)finding(r,ED_CHECK_WARNING,(int)i,-1,"Audio signal/control input is unwired. Define inputs and connect the return/READY path as applicable.");
        }
        if(cd_is_audio_device(n->type)&&!degree[i]&&!n->rail_managed)finding(r,ED_CHECK_WARNING,(int)i,-1,"Audio device has no wired signal connections.");
        if (n->type == CD_JUNCTION && degree[i] <= 1)
            finding(r, ED_CHECK_INFO, (int)i, first_wire[i],
                    "Open wire end (allowed). Connect it if this was unintended; F10 shows ends.");
        if (n->type == CD_NET_LABEL) {
            unsigned matches = 0;
            for (unsigned k = 0; k < d->nodes; k++)
                if (d->node[k].type == CD_NET_LABEL && !strcmp(n->net_label, d->node[k].net_label))
                    matches++;
            if (matches == 1)
                finding(r, ED_CHECK_INFO, (int)i, -1,
                        "This net label has no matching label. This is fine for a wire name only.");
            if (!degree[i])
                finding(r, ED_CHECK_WARNING, (int)i, -1,
                        "Net label has no wire connection. Place its point on a pin or wire.");
        }
        if (n->rail_managed && cd_needs_rails(n->type)) {
            const EdNode *p = ed_rail_find(d, n->power_id), *g = ed_rail_find(d, n->ground_id);
            if (!p || !g || !cd_is_power_rail(p->type) || !cd_is_ground_rail(g->type))
                finding(r, ED_CHECK_ERROR, (int)i, -1,
                        "Missing POWER/GROUND assignment. Select existing rails in Properties.");
            else if (!ed_rails_compatible(d, n, n->power_id, n->ground_id))
                finding(r, ED_CHECK_ERROR, (int)i, -1,
                        "Assigned supply voltage is outside this device's model range.");
        }
        if (n->type == CD_SUPPLY_TAP || n->type == CD_GROUND_TAP) {
            const EdNode *rail =
                ed_rail_find(d, n->type == CD_SUPPLY_TAP ? n->power_id : n->ground_id);
            if (!rail || !(n->type == CD_SUPPLY_TAP ? cd_is_power_rail(rail->type) : cd_is_ground_rail(rail->type)))
                finding(r, ED_CHECK_ERROR, (int)i, -1,
                        "Link has no matching rail. Choose its rail in Properties.");
        }
    }
    if (!valid)
        return;
    char error[512] = "";
    cd_circuit *c = ed_build_inspection(d, error, sizeof error);
    if (!c) {
        finding(r, ED_CHECK_ERROR, -1, -1, error[0] ? error : "Initial electrical check failed.");
        return;
    }
    cd_require_ground(c, true);
    cd_reset(c);
    if (*cd_error(c))
        finding(r, ED_CHECK_ERROR, cd_fault_node(c), -1, cd_error(c));
    if(!*cd_error(c)) ed_ground_check(d,c,r);
    for (unsigned i = 0; i < d->nodes; i++) {
        const EdNode *n = &d->node[i];
        if (n->type == CD_LED2 && (cd_is_floating(c, i, false, 0) || cd_is_floating(c, i, true, 0)) && !fc_indicator_reference(d,c,i))
            finding(r, ED_CHECK_WARNING, (int)i, -1,
                    "LED has an ungrounded terminal. Check its complete supply and return path.");
        if((n->type==CD_LED8 || cd_is_display7(n->type)) && cd_is_floating(c,i,false,8))
            finding(r,ED_CHECK_WARNING,(int)i,-1,n->type==CD_DISPLAY7_CA?"Common anode is floating. Wire COMMON + to a POWER link.":"Common cathode has no GROUND return. Wire COMMON - to a GROUND link.");
        /* Only digital signal inputs: open outputs/unused package pins are legal. */
        if ((cd_is_logic(n->type)&&n->type!=CD_LM319) || cd_is_flipflop(n->type) || n->type == CD_CLOCK) {
            unsigned signals = n->inputs;
            if (cd_is_logic(n->type) && signals >= 2)
                signals -= 2;
            if (n->type == CD_CLOCK)
                signals = 1;
            char pins[80] = "";
            for (unsigned p = 0; p < signals; p++) {
                if(cd_is_parallel(n->type)&&n->type>=CD_EEPROM64&&p>=cd_parallel_address_bits(n->type)&&p<cd_parallel_address_bits(n->type)+8){
                    unsigned control=cd_parallel_address_bits(n->type)+8;
                    if(cd_terminal_state(c,i,false,control+2)!=CD_LOW)continue;
                }
                if(n->type==CD_TRANSCEIVER245 && p<16) {
                    cd_signal_state oe=cd_terminal_state(c,i,false,17),dir=cd_terminal_state(c,i,false,16);
                    if(oe==CD_HIGH || (dir==CD_HIGH && p>=8) || (dir==CD_LOW && p<8))continue;
                }
                if(n->type==CD_COMPARATOR686 && p>=18)continue; /* Package NCs. */
                bool connected=(n->type==CD_COMPARATOR684 || n->type==CD_COMPARATOR686) &&
                               n->logic.q_pullup_ohms>0 && p>=8 && p<16;
                for (unsigned k = 0; k < d->wires; k++) {
                    const EdWire *w = &d->wire[k];
                    connected |= (w->source == i && (w->flags & 1) && w->output == p) ||
                                 (w->target == i && !(w->flags & 2) && w->input == p);
                }
                if (!connected || cd_is_floating(c, i, false, p)) {
                    char number[16];
                    snprintf(number, sizeof number, "%s%u", *pins ? ", " : "", p + 1);
                    if (strlen(pins) + strlen(number) < sizeof pins)
                        strcat(pins, number);
                }
            }
            if (*pins) {
                char message[192];
                snprintf(
                    message, sizeof message,
                    "Floating signal input(s) %s (1-based). Connect a source or pull resistor.",
                    pins);
                finding(r, ED_CHECK_WARNING, (int)i, -1, message);
            }
        }
    }
    cd_destroy(c);
}
