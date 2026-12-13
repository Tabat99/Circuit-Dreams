/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Standard logic blocks. Physical ports and internal drivers are separate for
   bidirectional buses. Unknown inputs are propagated, never coerced to zero. */
static bool ls_standard(int t) {
  return (t >= GC_SHIFT595 && t <= GC_SCHMITT14) || t == GC_DRIVER4511 || (t >= GC_BUFFER244 && t <= GC_LM319);
}
/* Invert a logic value while preserving uncertainty. */
static unsigned ls_not(unsigned x) {
  return x < CD_UNKNOWN ? x ^ 1u : CD_UNKNOWN;
}
/* Calculate a logic OR that accounts for uncertain inputs. */
static unsigned ls_or(unsigned a, unsigned b) {
  return a == CD_HIGH || b == CD_HIGH ? CD_HIGH
         : a == CD_LOW && b == CD_LOW ? CD_LOW
                                      : CD_UNKNOWN;
}
/* Evaluate the 139 decoder output. */
static unsigned ls_139(const unsigned *in, unsigned output) {
  unsigned base = output < 4 ? 0 : 3, code = output % 4;
  if (in[base + 2] == CD_HIGH)
    return CD_HIGH;
  bool known = in[base + 2] == CD_LOW;
  for (unsigned k = 0; k < 2; k++) {
    if (in[base + k] >= CD_UNKNOWN)
      known = false;
    else if (in[base + k] != ((code >> k) & 1))
      return CD_HIGH;
  }
  return known ? CD_LOW : CD_UNKNOWN;
}
/* Evaluate one definite input pattern for the 148 priority encoder. */
static unsigned ls_148_value(int winner, unsigned output) {
  return output < 3 ? winner < 0 ? CD_HIGH : (unsigned)!((winner >> output) & 1)
         : output == 3 ? winner < 0
                       : winner >= 0;
}
/* Evaluate the 148 priority encoder against possible input levels. */
static unsigned ls_148(const unsigned *in, unsigned output) {
  if (in[8] == CD_HIGH)
    return CD_HIGH;
  unsigned result = in[8] >= CD_UNKNOWN ? CD_HIGH : CD_UNDRIVEN;
  /* Only the possible highest active requests matter. At most nine outcomes,
     independent of how many lower-priority inputs are unknown. */
  bool no_request = true;
  for (int p = 7; p >= 0; p--) {
    if (in[p] != CD_HIGH) {
      unsigned value = ls_148_value(p, output);
      if (result == CD_UNDRIVEN)
        result = value;
      else if (result != value)
        return CD_UNKNOWN;
    }
    if (in[p] == CD_LOW) {
      no_request = false;
      break;
    }
  }
  if (no_request) {
    unsigned value = ls_148_value(-1, output);
    if (result == CD_UNDRIVEN)
      result = value;
    else if (result != value)
      return CD_UNKNOWN;
  }
  return result;
}
/* Evaluate the 283 adder with support for uncertain inputs. */
static unsigned ls_283(const unsigned *in, unsigned output) {
  bool known=true;unsigned a=0,b=0;for(unsigned p=0;p<9;p++)known&=in[p]<CD_UNKNOWN;
  if(known){for(unsigned p=0;p<4;p++){a|=in[p]<<p;b|=in[p+4]<<p;}return ((a+b+in[8])>>output)&1;}
  unsigned result = CD_UNDRIVEN;
  for (unsigned bits=0; bits<512; bits++) {
    bool possible=true;
    for(unsigned p=0;p<9;p++) if(in[p]<CD_UNKNOWN && in[p]!=((bits>>p)&1)) {possible=false;break;}
    if(!possible)continue;
    unsigned sum=(bits&15)+((bits>>4)&15)+(bits>>8);
    unsigned v=(sum>>output)&1;
    if(result==CD_UNDRIVEN)result=v;else if(result!=v)return CD_UNKNOWN;
  }
  return result;
}
/* Record a timing violation for a standard digital IC. */
static bool ls_fault(cd_circuit *c, unsigned n, const char *rule) {
  char message[160];
  snprintf(message, sizeof message, "%s timing violation at node %u: %s",
           cd_type_name((cd_type)c->circuit.node[n].type), n, rule);
  c->electrical->fault_node = (int)n;
  le_error(c, message);
  return false;
}
/* Apply or schedule a standard IC output transition using its propagation delay. */
static bool ls_output(cd_circuit *c, unsigned n, unsigned output,
                      unsigned desired, double delay) {
  CdElectrical *e = c->electrical;
  unsigned old = e->logic_state[n][output];
  if (desired == CD_UNKNOWN || desired == old) {
    e->logic_state[n][output] = (unsigned char)desired;
    e->logic_pending[n][output] = 0;
  } else {
    if (!e->logic_pending[n][output] || e->logic_target[n][output] != desired) {
      e->logic_target[n][output] = (unsigned char)desired;
      e->logic_due[n][output] = c->runtime.time + delay * 1e-9;
      e->logic_pending[n][output] = 1;
    }
    if (c->runtime.time + 1e-18 >= e->logic_due[n][output]) {
      e->logic_state[n][output] = (unsigned char)desired;
      e->logic_pending[n][output] = 0;
    }
  }
  return old != e->logic_state[n][output];
}
#include "parallel_sim.h"
#include "lm319_sim.h"
/* Evaluate standard logic ICs and drive their outputs. */
static bool le_standard_ic(cd_circuit *c, unsigned n) {
  CdElectrical *e = c->electrical;
  int t = c->circuit.node[n].type;
  if(t==GC_LM319)return lm319_sim(c,n);
  const cd_logic_model *m = &e->logic[n];
  unsigned count = c->circuit.node[n].inputs - 2;
  int hi = e->parent[le_pin(n, false, count)],
      lo = e->parent[le_pin(n, false, count + 1)];
  double vh = e->voltage[hi], vl = e->voltage[lo], supply = vh - vl,
         now = c->runtime.time;
  bool power = e->logic_ground[n] && !e->floating[hi] && !e->floating[lo] &&
               !e->unknown[hi] && !e->unknown[lo] && !e->power_off &&
               supply >= m->vmin && supply <= m->vmax;
  bool changed =
      fabs(vh - e->logic_hi[n]) > 1e-9 || fabs(vl - e->logic_lo[n]) > 1e-9;
  e->logic_hi[n] = vh;
  e->logic_lo[n] = vl;
  unsigned in[CD_LOGIC_INPUTS], old[CD_LOGIC_INPUTS];
  bool delta[CD_LOGIC_INPUTS];
  for (unsigned p = 0; p < count; p++) {
    old[p] = e->logic_input[n][p];
    int root = e->parent[le_pin(n, false, p)];
    double v = e->voltage[root] - vl,
           scale = m->thresholds_relative ? supply : 1;
    double low_limit=m->vil*scale,high_limit=m->vih*scale;
    if(t==GC_SRAM1008){low_limit=.6;high_limit=.7*supply;}
    if(t==GC_SRAM4008){low_limit=supply>=4.5?.8:.6;high_limit=supply>=4.5?2.4:2.2;}
    in[p] = e->floating[root] || e->unknown[root] ? CD_UNKNOWN
            : v <= low_limit                 ? CD_LOW
            : v >= high_limit                 ? CD_HIGH
            : t == GC_SCHMITT14 && power          ? old[p]
                                                  : CD_UNKNOWN;
    delta[p] = in[p] != old[p];
  }
  bool sequential = t == GC_SHIFT595 || t == GC_SHIFT165 || t == GC_DRIVER4511 || (t >= GC_BUFFER244 && t <= GC_LM319);
  bool seen = e->serial[n].seen != 0;
  if (!power) {
    e->serial[n].seen = 0;
    memset(e->serial[n].shift, CD_UNKNOWN, 8);
    memset(e->serial[n].store, CD_UNKNOWN, 8);
    e->serial[n].hold[0] = e->serial[n].hold[1] = -1e30;
  } else if (t == GC_LATCH259) {
    /* /G LOW is transparent for the selected bit. /CLR LOW clears all
       unselected bits, so /CLR=/G=LOW is demultiplexer mode. */
    for(unsigned p=0;p<6;p++)if(delta[p])e->serial[n].change[p]=now;
    if(seen && old[4]==CD_LOW && in[4]==CD_HIGH) {
      if(now-e->serial[n].edge[0]<m->latch_pulse_ns*1e-9-1e-15)return ls_fault(c,n,"minimum /G pulse");
      for(unsigned p=0;p<4;p++) {
        double setup=p==3?m->latch_setup_ns:m->serial_stage_setup_ns;
        if(now-e->serial[n].change[p]<setup*1e-9-1e-15)return ls_fault(c,n,"address/data setup before /G rises");
      }
    }
    if(seen && old[5]==CD_LOW && in[5]==CD_HIGH && now-e->serial[n].edge[1]<m->serial_clear_pulse_ns*1e-9-1e-15)
      return ls_fault(c,n,"minimum /CLR pulse");
    if(!seen||delta[4])e->serial[n].edge[0]=now;
    if(!seen||delta[5])e->serial[n].edge[1]=now;
    for(unsigned o=0;o<8;o++) {
      unsigned merged=CD_UNDRIVEN;
      for(unsigned address=0;address<8;address++) {
        bool possible=true;
        for(unsigned p=0;p<3;p++)if(in[p]<CD_UNKNOWN && in[p]!=((address>>p)&1))possible=false;
        if(!possible)continue;
        for(unsigned g=0;g<2;g++)for(unsigned clear=0;clear<2;clear++) {
          if((in[4]<CD_UNKNOWN&&in[4]!=g)||(in[5]<CD_UNKNOWN&&in[5]!=clear))continue;
          unsigned v=!g&&address==o?in[3]:!clear?CD_LOW:e->serial[n].store[o];
          if(merged==CD_UNDRIVEN)merged=v;else if(merged!=v)merged=CD_UNKNOWN;
        }
      }
      e->serial[n].store[o]=(unsigned char)merged;
    }
    e->serial[n].seen=1;
  } else if (sequential) {
    for (unsigned p = 0; p < count; p++)
      if (delta[p]) {
        for (unsigned k = 0; k < 2; k++)
          if (seen && (e->serial[n].hold_mask[k] & (1u << p)) &&
              now - e->serial[n].hold[k] < m->latch_hold_ns * 1e-9 - 1e-15)
            return ls_fault(c, n, "data hold");
        e->serial[n].change[p] = now;
      }
    unsigned clocks[3] = {0}, previous[3] = {0}, sample[3] = {0};
    unsigned edges = 0;
    if (t == GC_SHIFT595) {
      clocks[0] = in[1];
      previous[0] = old[1];
      sample[0] = in[3] == CD_HIGH ? 1u : 0;
      clocks[1] = in[2];
      previous[1] = old[2];
      sample[1] = 0;
      edges = 2;
    } else if (t == GC_SHIFT165) {
      clocks[0] = ls_or(in[9], in[11]);
      previous[0] = ls_or(old[9], old[11]);
      sample[0] = in[10] == CD_HIGH ? 1u << 8 : 0;
      clocks[1] = in[10];
      previous[1] = old[10];
      sample[1] = 255;
      edges = 2;
    } else {
      clocks[0] = in[6];
      previous[0] = old[6];
      sample[0] = 15;
      edges = 1;
    }
    bool rising[3] = {false};
    for (unsigned k = 0; k < edges; k++) {
      bool reset_clock = t == GC_SHIFT595 && k == 0 && in[3] != CD_HIGH;
      rising[k] =
          seen && previous[k] == CD_LOW && clocks[k] == CD_HIGH && !reset_clock;
      bool check_width = t == GC_DRIVER4511           ? previous[k] == CD_LOW
                         : t == GC_SHIFT165 && k == 1 ? previous[k] == CD_LOW
                                                      : true;
      if (seen && check_width && clocks[k] != previous[k] &&
          previous[k] < CD_UNKNOWN && clocks[k] < CD_UNKNOWN &&
          now - e->serial[n].edge[k] < m->latch_pulse_ns * 1e-9 - 1e-15)
        return ls_fault(c, n, "minimum clock/load pulse");
      bool capture = t == GC_SHIFT165 && k == 1
                         ? seen && previous[k] == CD_HIGH && clocks[k] == CD_LOW
                         : rising[k];
      if (capture) {
        for (unsigned p = 0; p < count; p++)
          if ((sample[k] & (1u << p)) &&
              now - e->serial[n].change[p] < m->latch_setup_ns * 1e-9 - 1e-15)
            return ls_fault(c, n, "data setup");
        e->serial[n].hold[k] = now;
        e->serial[n].hold_mask[k] = sample[k];
      }
      if (!seen || clocks[k] != previous[k])
        e->serial[n].edge[k] = now;
    }
    if (t == GC_SHIFT595) {
      if (seen && old[3] == CD_LOW && in[3] == CD_HIGH &&
          now - e->serial[n].edge[2] < m->serial_clear_pulse_ns * 1e-9 - 1e-15)
        return ls_fault(c, n, "minimum /SRCLR pulse");
      if (!seen || in[3] != old[3])
        e->serial[n].edge[2] = now;
      if (rising[0] &&
          now - e->serial[n].change[3] < m->serial_recovery_ns * 1e-9 - 1e-15)
        return ls_fault(c, n, "/SRCLR recovery");
      if (rising[1] && in[3] == CD_LOW &&
          now - e->serial[n].change[3] < m->serial_recovery_ns * 1e-9 - 1e-15)
        return ls_fault(c, n, "clear setup before storage clock");
      if (rising[1] && !rising[0] &&
          now - e->serial[n].hold[0] < m->serial_stage_setup_ns * 1e-9 - 1e-15)
        return ls_fault(c, n, "shift clock before storage clock");
      /* Capture old shift data first, so tied clocks leave storage one bit
       * behind. */
      if (rising[1])
        memcpy(e->serial[n].store, e->serial[n].shift, 8);
      else if (seen && previous[1] != clocks[1] &&
               (previous[1] >= CD_UNKNOWN || clocks[1] >= CD_UNKNOWN))
        for (unsigned p=0;p<8;p++)
          if(e->serial[n].store[p]!=e->serial[n].shift[p])e->serial[n].store[p]=CD_UNKNOWN;
      if (in[3] == CD_LOW)
        memset(e->serial[n].shift, CD_LOW, 8);
      else if (in[3] != CD_HIGH)
        memset(e->serial[n].shift, CD_UNKNOWN, 8);
      else if (rising[0]) {
        memmove(e->serial[n].shift + 1, e->serial[n].shift, 7);
        e->serial[n].shift[0] = (unsigned char)in[0];
      } else if (seen && previous[0] != clocks[0] &&
                 (previous[0] >= CD_UNKNOWN || clocks[0] >= CD_UNKNOWN))
        memset(e->serial[n].shift, CD_UNKNOWN, 8);
    } else if (t == GC_SHIFT165) {
      if (rising[0] && delta[9] && in[9] == CD_HIGH && in[11] == CD_LOW &&
          now - e->serial[n].change[11] <
              m->serial_stage_setup_ns * 1e-9 - 1e-15)
        return ls_fault(c, n, "clock inhibit setup");
      if (rising[0] &&
          now - e->serial[n].change[10] < m->serial_recovery_ns * 1e-9 - 1e-15)
        return ls_fault(c, n, "load release before shift clock");
      if (in[10] == CD_LOW)
        for (unsigned p = 0; p < 8; p++)
          e->serial[n].shift[p] = (unsigned char)in[p];
      else if (in[10] != CD_HIGH)
        memset(e->serial[n].shift, CD_UNKNOWN, 8);
      else if (rising[0]) {
        memmove(e->serial[n].shift + 1, e->serial[n].shift, 7);
        e->serial[n].shift[0] = (unsigned char)in[8];
      } else if (seen && previous[0] != clocks[0] &&
                 (previous[0] >= CD_UNKNOWN || clocks[0] >= CD_UNKNOWN))
        memset(e->serial[n].shift, CD_UNKNOWN, 8);
    } else {
      if (in[6] == CD_LOW || rising[0])
        for (unsigned p = 0; p < 4; p++)
          e->serial[n].store[p] = (unsigned char)in[p];
      else if (in[6] != CD_HIGH)
        for (unsigned p = 0; p < 4; p++)
          if (e->serial[n].store[p] != in[p])
            e->serial[n].store[p] = CD_UNKNOWN;
    }
    e->serial[n].seen = 1;
  }
  if(cd_is_parallel((cd_type)t))return pm_sim(c,n,in,delta,power,changed);
  bool any_delta=false;for(unsigned p=0;p<count;p++)any_delta|=delta[p];
  unsigned mask = 0, outputs = cd_type_outputs((cd_type)t);
  static const unsigned char digits[16] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d,
                                           0x7c, 0x07, 0x7f, 0x67, 0,    0,
                                           0,    0,    0,    0};
  for (unsigned o = 0; o < outputs; o++) {
    unsigned desired = CD_UNDRIVEN;
    if (power) {
      if (t == GC_LATCH259) desired=e->serial[n].store[o];
      else if(t == GC_ADDER283) desired=ls_283(in,o);
      else if(t == GC_BUFFER244 || t == GC_BUFFER240 || t == GC_BUFFER541 || t == GC_BUFFER95) {
        unsigned enable=(t==GC_BUFFER541||t==GC_BUFFER95)?ls_or(in[8],in[9]):in[8+o/4];
        desired=enable==CD_HIGH?CD_UNDRIVEN:enable!=CD_LOW?CD_UNKNOWN:
                t==GC_BUFFER240?ls_not(in[o]):in[o];
      } else if(t == GC_DRIVER75159) {
        unsigned base=(o/2)*3;
        unsigned value=ls_or(ls_not(in[base]),ls_not(in[base+1])); /* NAND */
        desired=in[base+2]==CD_LOW?CD_UNDRIVEN:in[base+2]!=CD_HIGH?CD_UNKNOWN:
                (o%2?value:ls_not(value));
      } else if (t == GC_SHIFT595)
        desired = o == 8             ? e->serial[n].shift[7]
                  : in[4] == CD_HIGH ? CD_UNDRIVEN
                  : in[4] == CD_LOW  ? e->serial[n].store[o]
                                     : CD_UNKNOWN;
      else if (t == GC_SHIFT165)
        desired = o ? ls_not(e->serial[n].shift[7]) : e->serial[n].shift[7];
      else if (t == GC_ENCODER148)
        desired = ls_148(in, o);
      else if (t == GC_DECODER139)
        desired = ls_139(in, o);
      else if (t == GC_SCHMITT14)
        desired = ls_not(in[o]);
      else if (t == GC_TRANSCEIVER245) {
        bool destination = in[16] == CD_HIGH  ? o >= 8
                           : in[16] == CD_LOW ? o < 8
                                              : false;
        desired = in[17] == CD_HIGH                          ? CD_UNDRIVEN
                  : in[17] != CD_LOW || in[16] >= CD_UNKNOWN ? CD_UNKNOWN
                  : destination                              ? in[o ^ 8]
                                                             : CD_UNDRIVEN;
      } else if (t == GC_DRIVER4511) {
        if (in[4] == CD_LOW)
          desired = CD_HIGH; /* Lamp test overrides blanking. */
        else if (in[5] == CD_LOW)
          desired = CD_LOW;
        else if (in[4] >= CD_UNKNOWN || in[5] >= CD_UNKNOWN)
          desired = CD_UNKNOWN;
        else {
          unsigned value = 0;
          bool known = true;
          for (unsigned p = 0; p < 4; p++) {
            known &= e->serial[n].store[p] < CD_UNKNOWN;
            value |= (e->serial[n].store[p] == CD_HIGH) << p;
          }
          desired = known ? ((digits[value] >> o) & 1) : CD_UNKNOWN;
        }
      }
    }
    double delay = 0;
    if (desired == CD_UNDRIVEN) {
      unsigned state=e->logic_state[n][o];
      delay=power?(state<CD_UNKNOWN&&m->disable_ns[state][0]>=0?m->disable_ns[state][0]:m->latch_disable_ns):0;
    }
    else
      for (unsigned p = 0; p < count; p++) {
        bool path = t == GC_SHIFT595
                        ? (o == 8 ? (p == 1 || p == 3) : (p == 2 || p == 4))
                    : t == GC_SHIFT165       ? (p == 9 || p == 10 || p == 11 ||
                                                (p == 7 && in[10] == CD_LOW))
                    : (t == GC_BUFFER244 || t == GC_BUFFER240) ? p==o || p==8+o/4
                    : (t == GC_BUFFER541 || t==GC_BUFFER95) ? p==o || p>=8
                    : t == GC_DRIVER75159 ? p/3==o/2
                    : t == GC_ADDER283 ? p==8 || p%4<=(o<4?o:3)
                    : t == GC_SCHMITT14      ? p == o
                    : t == GC_DECODER139     ? p / 3 == o / 4
                    : t == GC_TRANSCEIVER245 ? p >= 16 || p == (o ^ 8)
                                             : true;
        if (path && (delta[p] || (!any_delta && e->logic_state[n][o] == CD_UNDRIVEN))) {
          double d = desired == CD_HIGH ? m->tplh_ns[p] : m->tphl_ns[p];
          if(t==GC_ADDER283 && o==4 && m->compare_typ_ns[p==8?1:0]>=0)
            d=desired==CD_HIGH?m->compare_typ_ns[p==8?1:0]:m->compare_typ_ns[p==8?3:2];
          if (t == GC_ENCODER148 &&
              m->encoder_ns[p == 8][o < 3 ? 0 : o - 2] >= 0)
            d = m->encoder_ns[p == 8][o < 3 ? 0 : o - 2];
          delay = fmax(delay, d);
        }
      }
    changed |= ls_output(c, n, o, desired, delay);
    if (e->logic_state[n][o] == CD_HIGH)
      mask |= 1u << o;
  }
  for (unsigned p = 0; p < count; p++)
    e->logic_input[n][p] = (unsigned char)in[p];
  c->runtime.output[n] = (uint16_t)mask;
  return changed;
}
