/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Evaluation and timing for 68x magnitude and equality comparators. */
#ifndef CD_COMPARATOR68X_H
#define CD_COMPARATOR68X_H
/* Possibilities: P<Q=1, P=Q=2, P>Q=4. Walk most-significant first:
   once unequal, lower bits cannot change the relationship. */
static inline unsigned lc68x_relation(const unsigned char *input) {
    unsigned relation = 2;
    for (int bit = 7; bit >= 0; bit--) {
        unsigned next = relation & 5u;
        if (relation & 2u)
            for (unsigned p = 0; p < 2; p++)
                if (input[bit] >= CD_UNKNOWN || input[bit] == p)
                    for (unsigned q = 0; q < 2; q++)
                        if (input[8 + bit] >= CD_UNKNOWN || input[8 + bit] == q)
                            next |= p < q ? 1u : p > q ? 4u : 2u;
        relation = next;
    }
    return relation;
}
/* Resolve the comparator's relation flags to a digital output state. */
static inline unsigned lc68x_state(unsigned relation, unsigned output) {
    unsigned selected = output ? 4u : 2u;
    return relation == selected ? CD_LOW : !(relation & selected) ? CD_HIGH : CD_UNKNOWN;
}
/* Select the timing path for the changed 686 comparator input. */
static inline bool lc686_path(unsigned input, unsigned output) {
    return input < 16 || input == 16 + output;
}
/* Evaluate the selected output of the 686 comparator. */
static inline unsigned lc686_state(const unsigned char *input, unsigned relation, unsigned output) {
    unsigned state = lc68x_state(relation, output), enable = input[16 + output];
    return enable == CD_HIGH || state == CD_HIGH ? CD_HIGH : enable == CD_LOW ? state : CD_UNKNOWN;
}
/* Return the 684 comparator delay. */
static inline double lc684_delay(const cd_logic_model *m, unsigned input, unsigned output,
                                 bool rising, bool maximum) {
    if (output == 1 && input < 16) {
        unsigned group = input < 8 ? 0 : 1, edge = rising ? 0 : 1;
        double value = maximum ? m->magnitude_max_ns[group][edge] : m->magnitude_ns[group][edge];
        if (value >= 0)
            return value;
    }
    return maximum ? (rising ? m->tplh_max_ns[input] : m->tphl_max_ns[input])
                   : (rising ? m->tplh_ns[input] : m->tphl_ns[input]);
}
#endif
