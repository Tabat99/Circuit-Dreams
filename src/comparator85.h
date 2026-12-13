/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Logic evaluation and propagation timing for the 85 comparator family. */
#ifndef CD_COMPARATOR85_H
#define CD_COMPARATOR85_H
/* Bits: GT=0, EQ=1, LT=2. A3/B3 are most significant. */
static inline unsigned lc85_binary(unsigned a, unsigned b, unsigned cascade) {
    if (a > b)
        return 1;
    if (a < b)
        return 4;
    if (cascade & 2)
        return 2;
    return ((cascade & 4) ? 0u : 1u) | ((cascade & 1) ? 0u : 4u);
}
/* Enumerate only assignments consistent with resolved inputs. Irrelevant unknown
   bits and cascade inputs do not contaminate an already decided comparison. */
static inline void lc85_states(const unsigned char *input, unsigned state[3]) {
    unsigned mask[3] = {0}, value[3] = {0}, high = 0, low = 0;
    for (unsigned p = 0; p < 11; p++) {
        unsigned group = p < 4 ? 0 : p < 8 ? 1 : 2, bit = p < 8 ? p % 4 : p - 8;
        if (input[p] < CD_UNKNOWN) {
            mask[group] |= 1u << bit;
            if (input[p] == CD_HIGH)
                value[group] |= 1u << bit;
        }
    }
    for (unsigned a = 0; a < 16; a++)
        if ((a & mask[0]) == value[0])
            for (unsigned b = 0; b < 16; b++)
                if ((b & mask[1]) == value[1]) {
                    if (a != b) {
                        unsigned v = lc85_binary(a, b, 0);
                        high |= v;
                        low |= (~v) & 7u;
                    } else
                        for (unsigned c = 0; c < 8; c++)
                            if ((c & mask[2]) == value[2]) {
                                unsigned v = lc85_binary(a, b, c);
                                high |= v;
                                low |= (~v) & 7u;
                            }
                }
    for (unsigned p = 0; p < 3; p++)
        state[p] = ((high & low) & (1u << p)) ? CD_UNKNOWN : (high & (1u << p)) ? CD_HIGH : CD_LOW;
}
/* Return the 85 comparator delay. */
static inline double lc85_delay(const cd_logic_model *m, unsigned input, unsigned output,
                                bool rising, bool maximum) {
    unsigned group = (input < 8 ? 0 : 2) + (output == 1 ? 1 : 0);
    double v = maximum ? m->compare_max_ns[group] : m->compare_typ_ns[group];
    return v >= 0    ? v
           : maximum ? (rising ? m->tplh_max_ns[input] : m->tphl_max_ns[input])
                     : (rising ? m->tplh_ns[input] : m->tphl_ns[input]);
}
#endif
