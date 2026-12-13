/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Bus-level I2C slave. Sample resolved lines, never command a HIGH onto SDA.
   Only bus edges and pending deadlines do work; no fixed high-frequency tick. */
#ifndef CD_I2C_EEPROM_H
#define CD_I2C_EEPROM_H
#include "eeprom_model.h"
#include <stdint.h>
#include "rtcc.h"
typedef struct {
    cd_eeprom_model model;
    bool is_rtc;
    LeRtc rtc;
    unsigned char rtc_buffer[7];
    unsigned char data[CD_EEPROM_BYTES], page[128], valid[128];
    unsigned pointer, page_base, bank, state, next, bits, byte, ack_phase, tx;
    unsigned write_count, write_first;
    unsigned identity, revision;
    bool seen, scl, sda, drive, target, pending, ack, writing, busy, powered;
    double due, busy_due, last_rise;
} LeEeprom;
enum { EI_IDLE, EI_CONTROL, EI_HIGH, EI_LOW, EI_WRITE, EI_READ, EI_MASTER, EI_WAIT };
/* Restore the initial EEPROM state. */
static void ei_reset(LeEeprom *s) {
    /* Committed bytes and model survive reset. Unfinished programming is discarded. */
    s->seen = s->drive = s->target = s->pending = s->busy = s->writing = s->powered = false;
    s->state = EI_IDLE;
    s->ack_phase = s->bits = 0;
    s->last_rise = -1;
    s->pointer = 0;
    memset(s->valid, 0, sizeof s->valid);
}
/* Apply the EEPROM's intended open-drain output state. */
static void ei_output(LeEeprom *s, bool low, double now, double delay) {
    if (s->pending && s->target == low)
        return;
    s->target = low;
    if (s->drive == low) {
        s->pending = false;
        return;
    }
    s->pending = true;
    s->due = now + delay;
}
/* Compute the next EEPROM or RTC address and refresh the RTC latch on wrap. */
static unsigned ei_next(LeEeprom *s) {
    if (s->is_rtc) {
        unsigned next = rtc_next(s->pointer);
        if (next == 0)
            for (unsigned j = 0; j < 7; j++)
                s->rtc_buffer[j] = rtc_read(s->data, j);
        return next;
    }
    return (s->bank << 16) | ((s->pointer + 1) & 65535);
}
/* Read the EEPROM into caller-provided storage. */
static unsigned ei_read(LeEeprom *s) {
    return s->is_rtc ? (s->pointer < 7 ? s->rtc_buffer[s->pointer] : rtc_read(s->data, s->pointer))
                     : s->data[s->pointer];
}
/* Accept an incoming I2C byte into the EEPROM state machine. */
static void ei_receive(LeEeprom *s, unsigned byte, unsigned address) {
    if (s->is_rtc) {
        s->ack = false;
        s->next = EI_WAIT;
        if (s->state == EI_CONTROL) {
            if ((byte >> 1) != 0x6f || !s->rtc.main)
                return;
            s->ack = true;
            s->next = (byte & 1) ? EI_READ : EI_HIGH;
            if (byte & 1)
                for (unsigned j = 0; j < 7; j++)
                    s->rtc_buffer[j] = rtc_read(s->data, j);
        } else if (s->state == EI_HIGH) {
            if (byte >= 96)
                return;
            s->pointer = byte;
            s->ack = true;
            s->next = EI_WRITE;
        } else if (s->state == EI_WRITE) {
            s->ack = rtc_write(s->data, &s->rtc, s->pointer, byte);
            if (s->ack) {
                s->pointer = rtc_next(s->pointer);
                s->revision++;
                s->next = EI_WRITE;
            }
        }
        return;
    }
    s->ack = false;
    s->next = EI_WAIT;
    switch (s->state) {
    case EI_CONTROL:
        if ((byte >> 4) != 10 || ((byte >> 2) & 3) != address || s->busy)
            break;
        s->bank = (byte >> 1) & 1;
        s->pointer = (s->bank << 16) | (s->pointer & 65535);
        s->ack = true;
        s->next = (byte & 1) ? EI_READ : EI_HIGH;
        break;
    case EI_HIGH:
        s->pointer = (s->bank << 16) | (byte << 8) | (s->pointer & 255);
        s->ack = true;
        s->next = EI_LOW;
        break;
    case EI_LOW:
        s->pointer = (s->pointer & ~255u) | byte;
        s->page_base = s->pointer & ~127u;
        s->ack = true;
        s->next = EI_WRITE;
        break;
    case EI_WRITE:
        if (!s->writing) {
            s->write_count = 0;
            s->write_first = s->pointer;
        }
        if (s->write_count < 2)
            s->write_count++;
        s->page[s->pointer & 127] = byte;
        s->valid[s->pointer & 127] = 1;
        s->writing = true;
        s->pointer = s->page_base | ((s->pointer + 1) & 127);
        s->ack = true;
        s->next = EI_WRITE;
        break;
    default:
        break;
    }
}
/* Advance the EEPROM in simulated time. */
static bool ei_advance(LeEeprom *s, double now) {
    bool changed = false;
    if (s->busy && now + 1e-15 >= s->busy_due) {
        bool different = false;
        for (unsigned j = 0; j < 128; j++)
            if (s->valid[j]) {
                different |= s->data[s->page_base + j] != s->page[j];
                s->data[s->page_base + j] = s->page[j];
            }
        if (different)
            s->revision++;
        memset(s->valid, 0, sizeof s->valid);
        s->busy = false;
    }
    if (s->pending && now + 1e-15 >= s->due) {
        changed = s->drive != s->target;
        s->drive = s->target;
        s->pending = false;
    }
    return changed;
}
/* Returns 1 if the output contact changed, -1 on overclock, otherwise 0.
   Unknown bus/address inputs are handled by the electrical adapter. */
static int ei_sample(LeEeprom *s, bool scl, bool sda, unsigned address, bool wp, double now,
                     double voltage) {
    bool changed = ei_advance(s, now);
    if (!s->seen) {
        s->seen = true;
        s->scl = scl;
        s->sda = sda;
        return changed;
    }
    double delay = (voltage < 2.5 ? s->model.low_taa_ns : s->model.taa_ns) * 1e-9;
    bool start = scl && s->scl && s->sda && !sda;
    bool stop = scl && s->scl && !s->sda && sda;
    bool rise = scl && !s->scl, fall = !scl && s->scl;
    if (start) {
        if (!s->busy)
            memset(s->valid, 0, sizeof s->valid);
        s->writing = false;
        s->state = EI_CONTROL;
        s->bits = s->byte = s->ack_phase = 0;
        s->last_rise = -1;
        ei_output(s, false, now, 0);
    } else if (stop) {
        if (s->writing && !s->busy) {
            if (s->write_count == 1)
                s->pointer = (s->bank << 16) | ((s->write_first + 1) & 65535);
            if (!wp) {
                s->busy = true;
                s->busy_due = now + s->model.write_ms * .001;
            } else
                memset(s->valid, 0, sizeof s->valid);
        }
        s->writing = false;
        s->state = EI_IDLE;
        s->ack_phase = 0;
        ei_output(s, false, now, 0);
    } else if (rise) {
        if (s->state != EI_IDLE && s->state != EI_WAIT) {
            double hz = voltage < 2.5 ? s->model.low_hz : s->model.max_hz;
            if (s->last_rise >= 0 && now - s->last_rise + 1e-12 < 1 / hz)
                return -1;
            s->last_rise = now;
        }
        if (s->ack_phase == 2)
            s->ack_phase = 3;
        else if (!s->ack_phase) {
            if (s->state == EI_READ) {
                if (++s->bits == 8)
                    s->pointer = ei_next(s);
            } else if (s->state == EI_MASTER) {
                s->ack = !sda;
                s->bits = 1;
            } else if (s->state >= EI_CONTROL && s->state <= EI_WRITE) {
                s->byte = (s->byte << 1) | (sda ? 1 : 0);
                if (++s->bits == 8) {
                    ei_receive(s, s->byte, address);
                    s->ack_phase = 1;
                }
            }
        }
    } else if (fall) {
        if (s->ack_phase == 1) {
            ei_output(s, s->ack, now, delay);
            s->ack_phase = 2;
        } else if (s->ack_phase == 3) {
            s->ack_phase = 0;
            s->bits = s->byte = 0;
            s->state = s->next;
            if (s->state == EI_READ) {
                s->tx = ei_read(s);
                ei_output(s, !(s->tx & 128), now, delay);
            } else
                ei_output(s, false, now, delay);
        } else if (!s->ack_phase) {
            if (s->state == EI_READ) {
                if (s->bits == 8) {
                    s->state = EI_MASTER;
                    s->bits = 0;
                    ei_output(s, false, now, delay);
                } else
                    ei_output(s, !(s->tx & (128u >> s->bits)), now, delay);
            } else if (s->state == EI_MASTER && s->bits) {
                s->bits = 0;
                if (s->ack) {
                    s->state = EI_READ;
                    s->tx = ei_read(s);
                    ei_output(s, !(s->tx & 128), now, delay);
                } else {
                    s->state = EI_WAIT;
                    ei_output(s, false, now, delay);
                }
            }
        }
    }
    s->scl = scl;
    s->sda = sda;
    if (s->pending && now + 1e-15 >= s->due) {
        changed |= s->drive != s->target;
        s->drive = s->target;
        s->pending = false;
    }
    return changed;
}
#endif
