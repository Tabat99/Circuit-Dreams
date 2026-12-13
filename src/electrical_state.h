/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
#ifndef CD_ELECTRICAL_STATE_H
#define CD_ELECTRICAL_STATE_H
#include "i2c_eeprom.h"
#include "i2c_master.h"
#include "audio_state.h"
#include "parallel_state.h"
#include "crystal_state.h"
#define LE_PINS (CD_MAX_NODES * CD_PIN_STRIDE)
#define LE_UNKNOWNS (CD_MAX_NODES * 4)
typedef struct {
 double bins[256],squares[256],sum,sum_sq,part,part_sq,part_time,last,last_time;
 unsigned head,used;bool observed;
} CdMeter;
typedef struct {
    cd_scope_sample ring[CD_SCOPE_SAMPLES], trace[CD_SCOPE_SAMPLES];
    cd_scope_info info;
    unsigned head, used, post;
    double previous, next, previous_time;
    bool observed;
    bool previous_valid;
    double frequency_min,frequency_max,frequency_rise,frequency_period,frequency_previous;
    bool frequency_seen,frequency_high,frequency_started;
} CdScope;
typedef struct {
    unsigned possible, clock, seen, clock_valid, clear_valid, sample_mask;
    double clock_time, clear_time, clear_release, edge, change[9];
} CdCounter;
typedef struct {
    unsigned possible, seen, clock[2], clock_valid[2], clear_valid, load_valid;
    double clock_time[2], change[8], clear_time, load_time, clear_release, load_release;
} CdUpDown;
enum { LE_AUDIO_NODES, LE_AMP_NODES, LE_REGULATOR_NODES, LE_MASTER_NODES,
       LE_EEPROM_NODES, LE_BJT_NODES, LE_TIMER_NODES, LE_LOGIC_NODES,
       LE_DIODE_NODES, LE_SEGMENT_NODES, LE_LED_NODES, LE_RAIL_NODES,
       LE_GENERIC_NODES, LE_CLOCK_NODES, LE_SCOPE_NODES, LE_GROUP_COUNT };
#define LE_EACH(e, list, n) \
    for (unsigned item = 0, n; item < (e)->group_count[list] && \
         (n = (e)->node_list[list][item], true); item++)
typedef struct {
    bool groups_valid, simple_step, step_base_valid;
    double step_base, step_parameter[CD_MAX_NODES];
    unsigned group_count[LE_GROUP_COUNT], node_list[LE_GROUP_COUNT][CD_MAX_NODES];
    struct {
        unsigned char shift[8], store[8], seen;
        double change[18], edge[3], hold[2];
        unsigned hold_mask[2];
    } serial[CD_MAX_NODES];
    double pot_position[CD_MAX_NODES];
    unsigned char segment_on[CD_MAX_NODES], segment_failed[CD_MAX_NODES];
    CdCounter counter[CD_MAX_NODES];
    CdUpDown updown[CD_MAX_NODES];
    LeEeprom *eeprom[CD_MAX_NODES];
    CdParallel *parallel[CD_MAX_NODES];
    LeMaster *master[CD_MAX_NODES];
    double crystal_min[CD_MAX_NODES], crystal_max[CD_MAX_NODES];
    cd_crystal_model crystal[CD_MAX_NODES];
    CdCrystalState crystal_state[CD_MAX_NODES];
    bool rtc_drive[CD_MAX_NODES];
    double rtc_noise_until[CD_MAX_NODES],rtc_bias[CD_MAX_NODES],rtc_linear[CD_MAX_NODES],rtc_pin_v[CD_MAX_NODES][2],rtc_pin_i[CD_MAX_NODES][2];
    bool unbuffered_powered[CD_MAX_NODES], unbuffered_started[CD_MAX_NODES], unbuffered_ideal_seen[CD_MAX_NODES];
    double unbuffered_linear[CD_MAX_NODES][3], unbuffered_charge[CD_MAX_NODES][3], unbuffered_slope[CD_MAX_NODES], unbuffered_gate[CD_MAX_NODES], unbuffered_ideal_value[CD_MAX_NODES], unbuffered_change_time[CD_MAX_NODES];
    bool crystal_custom[CD_MAX_NODES];
    unsigned rail_next;
    unsigned rail_id[CD_MAX_NODES], power_id[CD_MAX_NODES], ground_id[CD_MAX_NODES];
    char rail_label[CD_MAX_NODES][48];
    char net_label[CD_MAX_NODES][48];
    unsigned char rail_managed[CD_MAX_NODES], rail_ready[CD_MAX_NODES], rail_external[CD_MAX_NODES];
    CdAudio *audio[CD_MAX_NODES];
    float audio_ring[8192]; unsigned audio_head,audio_used;
    double audio_next,audio_last,audio_time,audio_dc,audio_area;
    bool audio_seen;
    CdScope scope[CD_MAX_NODES];
    CdMeter meter[CD_MAX_NODES];
    unsigned rms_transformer; /* Node index plus one, or zero when disabled. */
    CdMeter winding_rms[2];
    unsigned meter_mode[CD_MAX_NODES];
    double meter_span[CD_MAX_NODES];
    cd_logic_model logic[CD_MAX_NODES];
    cd_diode_model diode[CD_MAX_NODES];
    cd_timer_model timer[CD_MAX_NODES];
    cd_flipflop_model ff[CD_MAX_NODES];
    unsigned char latch_data[CD_MAX_NODES][8], latch_seen[CD_MAX_NODES];
    unsigned char latch_le[CD_MAX_NODES];
    double latch_change[CD_MAX_NODES][8], latch_open[CD_MAX_NODES], latch_close[CD_MAX_NODES];
    unsigned header_jumpers[CD_MAX_NODES];
    unsigned char ff_seen[CD_MAX_NODES], ff_latch[CD_MAX_NODES], ff_clock[CD_MAX_NODES],
        ff_data[CD_MAX_NODES], ff_async[CD_MAX_NODES];
    unsigned char ff_pending[CD_MAX_NODES], ff_target[CD_MAX_NODES];
    double ff_hold_edge[CD_MAX_NODES], ff_clock_change[CD_MAX_NODES],
        ff_async_change[CD_MAX_NODES][2];
    double ff_due[CD_MAX_NODES], ff_edge[CD_MAX_NODES], ff_release[CD_MAX_NODES],
        ff_change[CD_MAX_NODES][2];
    cd_transistor_model transistor[CD_MAX_NODES];
    double bjt_be[CD_MAX_NODES], bjt_bc[CD_MAX_NODES];
    unsigned char timer_on[CD_MAX_NODES], timer_ready[CD_MAX_NODES], timer_grounded[CD_MAX_NODES];
    unsigned char timer_latch[CD_MAX_NODES], timer_dis_high[CD_MAX_NODES];
    unsigned char timer_reset[CD_MAX_NODES], timer_pending[CD_MAX_NODES][2];
    unsigned char timer_target[CD_MAX_NODES][2];
    double timer_due[CD_MAX_NODES][2];
    signed char diode_mode[CD_MAX_NODES];
    unsigned char regulator_mode[CD_MAX_NODES], regulator_bias_high[CD_MAX_NODES];
    unsigned char logic_state[CD_MAX_NODES][CD_MAX_OUTPUTS], logic_target[CD_MAX_NODES][CD_MAX_OUTPUTS];
    unsigned char logic_input[CD_MAX_NODES][CD_LOGIC_INPUTS];
    unsigned char logic_pending[CD_MAX_NODES][CD_MAX_OUTPUTS], logic_ground[CD_MAX_NODES];
    unsigned char unknown[LE_PINS];
    double logic_due[CD_MAX_NODES][CD_MAX_OUTPUTS], logic_hi[CD_MAX_NODES], logic_lo[CD_MAX_NODES];
    cd_ac_model ac[CD_MAX_NODES];
    cd_transformer_model transformer[CD_MAX_NODES];
    double winding_i[CD_MAX_NODES][2];
    double inductor_i[CD_MAX_NODES];
    double parameter[CD_MAX_NODES], charge[CD_MAX_NODES], current[CD_MAX_NODES];
    double supply[CD_MAX_NODES];
    double led_vf[CD_MAX_NODES], led_max[CD_MAX_NODES], led_rs[CD_MAX_NODES];
    unsigned char led_failed[CD_MAX_NODES];
    unsigned char clock_wired[CD_MAX_NODES], clock_grounded[CD_MAX_NODES],
        clock_powered[CD_MAX_NODES];
    int rail_parent[LE_PINS];
    int fault_node;
    double voltage[LE_PINS], fixed[LE_PINS];
    /* Fixed analogue wiring may be reused until a contact/driver changes. */
    bool net_cache_valid, net_cache_allowed;
    uint16_t net_output[CD_MAX_NODES];
    unsigned char net_input[CD_MAX_NODES], net_audio[CD_MAX_NODES], net_unknown[LE_PINS];
    double net_parameter[CD_MAX_NODES], net_pot[CD_MAX_NODES];
    unsigned contacts[LE_PINS];
    bool contacts_valid;
    unsigned pin_count;
    int pin[LE_PINS]; /* Only declared terminals participate in network solves. */
    int parent[LE_PINS], island[LE_PINS], gauge[LE_PINS], index[LE_PINS];
    unsigned char active[LE_PINS], passive[LE_PINS], floating[LE_PINS], referenced[LE_PINS];
    double *matrix_data, *matrix[LE_UNKNOWNS];
    int matrix_stride, matrix_limit;
    double *factor; unsigned factor_count; bool factor_valid;
    /* Identical settle calls within a time step need no second network solve. */
    bool settle_valid;
    double settle_time, settle_dt;
    uint16_t settle_output[CD_MAX_NODES];
    unsigned char settle_input[CD_MAX_NODES], settle_q[CD_MAX_NODES];
    double dt;
    bool fault, require_ground, power_off;
    unsigned char grounded[LE_PINS];
    unsigned char led_on[CD_MAX_NODES];
} CdElectrical;
#endif
