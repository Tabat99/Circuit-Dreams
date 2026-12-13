/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Editor model defaults and configurable component properties. */
#ifndef CD_EDITOR_DEFAULTS_H
#define CD_EDITOR_DEFAULTS_H
#include "document.h"
#define ED_MODEL_NAME 48
#define ED_MAX_MODELS 384
typedef struct {
    cd_type type;
    cd_logic_model logic;
    cd_diode_model diode;
    cd_timer_model timer;
    cd_eeprom_model eeprom;
    double crystal_min, crystal_max;
    cd_crystal_model crystal;
    cd_flipflop_model ff;
    cd_transistor_model transistor;
    unsigned logic_seen, rise_seen, fall_seen;
    char name[ED_MODEL_NAME];
    unsigned inputs, colour;
    bool initial, increment_control;
    double pot_position;
    double value, supply, led_vf[8], led_max, led_rs;
} EdModel;
void ed_defaults_reset(void);
bool ed_defaults_load(const char *directory, char *message, size_t capacity);
/* Live type-wide keyboard capability, read from TYPE.generic in passive config. */
bool ed_increment_supported(cd_type type);
unsigned ed_model_count(cd_type type);
const EdModel *ed_model_at(cd_type type, unsigned index);
const EdModel *ed_model_find(cd_type type, const char *name);
void ed_model_apply(EdNode *node, const EdModel *model, bool keep_colour);
#endif
