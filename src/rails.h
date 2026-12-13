/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Named rail references are stable IDs, independent of node numbering. */
bool cd_needs_rails(cd_type t) {
    if(t==CD_LM319)return false; /* Explicit V+, V- and two collector returns. */
    return cd_audio_rails(t) || t == CD_MCP7940N || t == CD_I2CMASTER || t == CD_EEPROM1026 || t == CD_TFF ||
           t == CD_NE555 || cd_is_logic(t) || (t >= CD_LATCH && t <= CD_JKA);
}
/* Check whether the net name meets its limits. */
bool cd_net_name_valid(const char *name) {
    if (!name || !*name || strlen(name) >= 48)
        return false;
    for (const unsigned char *p = (const unsigned char *)name; *p; p++)
        if (!((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') ||
              strchr("_-./+{}", *p)))
            return false;
    return true;
}
/* Set the simulated named net label configuration. */
bool cd_net_label_configure(cd_circuit *c, unsigned node, const char *name) {
    if (!c || node >= c->circuit.nodes || c->circuit.node[node].type != GC_NET_LABEL ||
        !cd_net_name_valid(name))
        return fail(c, "Invalid net label: use 1..47 letters/digits or _ - . / + { }");
    char copy[48] = {0};
    strcpy(copy, name);
    memcpy(c->electrical->net_label[node], copy, 48);
    c->ready = false;
    return true;
}
/* Return the name stored on a net label component. */
const char *cd_net_label_name(const cd_circuit *c, unsigned node) {
    return c && node < c->circuit.nodes ? c->electrical->net_label[node] : "";
}
/* Find the matching rail. */
static int lr_find(const cd_circuit *c, unsigned id) {
    if (!id)
        return -1;
    for (unsigned n = 0; n < c->circuit.nodes; n++)
        if (c->electrical->rail_id[n] == id)
            return (int)n;
    return -1;
}
/* Return the displayed rail label. */
static bool lr_label(const char *s) {
    if (!s || !*s || strlen(s) >= 48)
        return false;
    for (; *s; s++)
        if (!((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') ||
              *s == '+' || *s == '-' || *s == '_' || *s == '.'))
            return false;
    return true;
}
/* Define the identifier and display name of a power rail. */
bool cd_rail_define(cd_circuit *c, unsigned n, unsigned id, const char *label) {
    if (!c || n >= c->circuit.nodes || !id || id == ~0u || !lr_label(label) ||
        (!cd_is_power_rail((cd_type)c->circuit.node[n].type) && !cd_is_ground_rail((cd_type)c->circuit.node[n].type)))
        return fail(c, "Invalid rail definition");
    for (unsigned k = 0; k < c->circuit.nodes; k++)
        if (k != n &&
            (c->electrical->rail_id[k] == id || !strcmp(c->electrical->rail_label[k], label)))
            return fail(c, "Rail ID and label must be unique");
    if (id >= c->electrical->rail_next)
        c->electrical->rail_next = id + 1;
    c->electrical->rail_id[n] = id;
    memset(c->electrical->rail_label[n], 0, 48);
    strcpy(c->electrical->rail_label[n], label);
    c->ready = false;
    return true;
}
/* Configure whether a rail is supplied externally. */
bool cd_rail_external(cd_circuit *c, unsigned n, bool external) {
    if (!c || n >= c->circuit.nodes || !cd_is_power_rail((cd_type)c->circuit.node[n].type))
        return fail(c, "Only a supply rail can be an externally fed net");
    c->electrical->rail_external[n] = external || c->circuit.node[n].type==GC_POWER_MARKER;
    c->ready = false;
    return true;
}
/* Bind a component to the specified power and ground rails. */
bool cd_rail_assign(cd_circuit *c, unsigned n, unsigned power, unsigned ground) {
    if (!c || n >= c->circuit.nodes ||
        (!cd_needs_rails((cd_type)c->circuit.node[n].type) &&
         c->circuit.node[n].type != GC_SUPPLY_TAP && c->circuit.node[n].type != GC_GROUND_TAP))
        return fail(c, "This component does not use rail properties");
    if (c->circuit.node[n].type == GC_CLOCK && c->circuit.node[n].inputs != 3)
        return fail(c, "Rail-powered clocks require three inputs: EN, V+, GND");
    if (power == ~0u || ground == ~0u)
        return fail(c, "Rail ID is out of range");
    if (power >= c->electrical->rail_next)
        c->electrical->rail_next = power + 1;
    if (ground >= c->electrical->rail_next)
        c->electrical->rail_next = ground + 1;
    c->electrical->rail_managed[n] = 1;
    c->electrical->power_id[n] = power;
    c->electrical->ground_id[n] = ground;
    c->ready = false;
    return true;
}
/* Return the stored rail identifier for the node. */
unsigned cd_rail_id(const cd_circuit *c, unsigned n) {
    return c && n < c->circuit.nodes ? c->electrical->rail_id[n] : 0;
}
/* Return the displayed rail label. */
const char *cd_rail_label(const cd_circuit *c, unsigned n) {
    return c && n < c->circuit.nodes ? c->electrical->rail_label[n] : "";
}
/* Read the power and ground IDs assigned to the node. */
bool cd_rail_assignment(const cd_circuit *c, unsigned n, unsigned *power, unsigned *ground) {
    if (!c || n >= c->circuit.nodes || !c->electrical->rail_managed[n])
        return false;
    if (power)
        *power = c->electrical->power_id[n];
    if (ground)
        *ground = c->electrical->ground_id[n];
    return true;
}
