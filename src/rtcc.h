/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* MCP7940N register/calendar engine, DS20005010J. No host timezone conversion. */
#ifndef CD_RTCC_H
#define CD_RTCC_H
#include <math.h>
#include <string.h>
#include <stdbool.h>
typedef struct {
    double fraction, phase, raw_phase, last_sim, rate, startup, failure, ext_last, ext_period;
    double sample_time,sample_voltage;
    bool sample_valid;
    bool ext_high, ext_seen;
    bool main, backup, initialized, oscillator, mfp, stamp_wait;
} LeRtc;
/* Convert an integer to packed binary-coded decimal. */
static inline unsigned rtc_bcd(unsigned v) { return (v / 10) * 16 + v % 10; }
/* Convert packed binary-coded decimal to an integer. */
static inline unsigned rtc_dec(unsigned v) { return (v >> 4) * 10 + (v & 15); }
/* Read the hour from a 12-hour or 24-hour register. */
static inline unsigned rtc_hour(unsigned v) {
    unsigned h = rtc_dec(v & (v & 64 ? 31 : 63));
    return v & 64 ? (h % 12) + ((v & 32) ? 12 : 0) : h;
}
/* Encode the RTC hour in its stored form. */
static inline unsigned rtc_hour_encode(unsigned h, bool twelve) {
    return twelve ? 64 | ((h >= 12) ? 32 : 0) | rtc_bcd(h % 12 ? h % 12 : 12) : rtc_bcd(h);
}
/* Calculate the number of days in a calendar month. */
static inline unsigned rtc_month_days(unsigned m, unsigned y) {
    static const unsigned d[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return m >= 1 && m <= 12
               ? d[m - 1] + (m == 2 && (y % 4 == 0 && (y % 100 != 0 || (y >= 400 && y % 400 == 0))))
               : 31;
}
/* Initialise the RTC registers to their power-on values. */
static inline void rtc_por(unsigned char *r) {
    memset(r, 0, 96);
    r[3] = 1;
    r[4] = 1;
    r[5] = 1;
    r[13] = r[20] = 1;
    r[14] = r[21] = 1;
    r[15] = r[22] = 1;
}
/* Calculate the next RTC register address with its register-bank wrap rules. */
static inline unsigned rtc_next(unsigned a) { return a < 32 ? (a + 1) & 31 : a == 95 ? 32 : a + 1; }
/* Read the RTC into caller-provided storage. */
static inline unsigned rtc_read(unsigned char *r, unsigned a) {
    if (a >= 96)
        return 255;
    if (a == 9 || a == 16 || a == 23)
        return 0;
    if (a == 5)
        return (r[5] & 31) | ((rtc_dec(r[6]) != 0 && rtc_dec(r[6]) % 4 == 0) ? 32 : 0);
    if (a == 12 || a == 19)
        return (r[a] & 63) | (r[2] & 64);
    if (a == 20)
        return (r[a] & 127) | (r[13] & 128);
    return r[a];
}
/* Write the RTC. */
static inline bool rtc_write(unsigned char *r, LeRtc *s, unsigned a, unsigned v) {
    if (a >= 96)
        return false;
    if (a == 9 || a == 16 || a == 23)
        return true;
    if (a >= 32) {
        r[a] = v;
        return true;
    }
    static const unsigned char mask[32] = {255, 127, 127, 31,  63, 31,  255, 255, 255, 0,   127,
                                           127, 63,  247, 63,  31, 0,   127, 127, 63,  119, 63,
                                           31,  0,   127, 127, 63, 255, 127, 127, 63,  255};
    if (a == 3) {
        if (!(v & 16)) {
            memset(r + 24, 0, 8);
            s->stamp_wait = false;
        }
        r[a] = (r[a] & 48) | (v & 15);
        if (!(v & 16))
            r[a] &= ~16u;
        return true;
    }
    if (a == 13 || a == 20) {
        r[a] = v & mask[a];
        return true;
    }
    r[a] = v & mask[a];
    if (a == 0)
        s->fraction = 0;
    return true;
}
/* Compare the current RTC time against the selected alarm fields. */
static inline bool rtc_alarm_match(const unsigned char *r, unsigned base) {
    unsigned mask = (r[base + 3] >> 4) & 7;
    bool eq[6] = {(r[0] & 127) == r[base],
                  r[1] == r[base + 1],
                  rtc_hour(r[2]) == rtc_hour((r[base + 2] & 63) | (r[2] & 64)),
                  (r[3] & 7) == (r[base + 3] & 7),
                  r[4] == r[base + 4],
                  (r[5] & 31) == r[base + 5]};
    if (mask <= 4)
        return eq[mask];
    if (mask != 7)
        return false;
    for (unsigned j = 0; j < 6; j++)
        if (!eq[j])
            return false;
    return true;
}
/* Evaluate both alarms and update their pending flags. */
static inline void rtc_alarms(unsigned char *r) {
    if ((r[7] & 16) && rtc_alarm_match(r, 10))
        r[13] |= 8;
    if ((r[7] & 32) && rtc_alarm_match(r, 17))
        r[20] |= 8;
}
/* Advance the RTC calendar by one second. */
static inline void rtc_second(unsigned char *r) {
    unsigned sec = rtc_dec(r[0] & 127) + 1;
    if (sec < 60) {
        r[0] = (r[0] & 128) | rtc_bcd(sec);
        rtc_alarms(r);
        return;
    }
    r[0] &= 128;
    unsigned min = rtc_dec(r[1]) + 1;
    if (min < 60) {
        r[1] = rtc_bcd(min);
        rtc_alarms(r);
        return;
    }
    r[1] = 0;
    unsigned hour = rtc_hour(r[2]) + 1;
    if (hour < 24) {
        r[2] = rtc_hour_encode(hour, r[2] & 64);
        rtc_alarms(r);
        return;
    }
    r[2] = rtc_hour_encode(0, r[2] & 64);
    r[3] = (r[3] & ~7u) | ((r[3] & 7) % 7 + 1);
    unsigned day = rtc_dec(r[4]) + 1, month = rtc_dec(r[5] & 31), year = rtc_dec(r[6]);
    if (day > rtc_month_days(month, year)) {
        day = 1;
        if (++month > 12) {
            month = 1;
            year = (year + 1) % 100;
        }
    }
    r[4] = rtc_bcd(day);
    r[5] = rtc_bcd(month) | ((year != 0 && year % 4 == 0) ? 32 : 0);
    r[6] = rtc_bcd(year);
    rtc_alarms(r);
}
/* Add the RTC contribution to the electrical equations. */
static inline void rtc_stamp(unsigned char *r, unsigned base) {
    r[base] = r[1];
    r[base + 1] = r[2];
    r[base + 2] = r[4];
    r[base + 3] = (r[5] & 31) | ((r[3] & 7) << 5);
}
/* Update RTC power and battery-backup state. */
static inline void rtc_power(unsigned char *r, LeRtc *s, bool main, bool battery) {
    bool backup = !main && battery && (r[3] & 8);
    if (!main && !backup) {
        rtc_por(r);
        s->fraction = s->phase = s->raw_phase = 0;
        s->stamp_wait = false;
    }
    if (s->initialized && s->main && !main && backup && !(r[3] & 16)) {
        rtc_stamp(r, 24);
        r[3] |= 16;
        s->stamp_wait = true;
    }
    if (s->initialized && !s->main && main && s->stamp_wait) {
        rtc_stamp(r, 28);
        s->stamp_wait = false;
    }
    s->main = main;
    s->backup = backup;
    s->initialized = true;
}
/* Advance the RTC in simulated time. */
static inline void rtc_advance(unsigned char *r, LeRtc *s, double dt) {
    bool run = (s->main || s->backup) && s->oscillator && ((r[0] & 128) || (r[7] & 8));
    if (run) {
        s->failure = 0;
        s->startup = fmin(32, s->startup + fmax(0, dt) * 32768 * s->rate);
        if (s->startup >= 32)
            r[3] |= 32;
    } else {
        s->startup = 0;
        s->failure = fmin(.001, s->failure + fmax(0, dt));
        if (s->failure >= .001 || !(s->main || s->backup))
            r[3] &= ~32u;
    }
    if (!run || dt <= 0)
        return;
    double trim = (r[8] & 127) * 2.0 * ((r[8] & 128) ? 1 : -1);
    double rate = s->rate + trim * ((r[7] & 4) ? 128 : 1.0 / 60) / 32768;
    rate = fmax(.000001, rate);
    s->fraction += dt * rate;
    s->phase += dt * rate;
    s->raw_phase += dt * s->rate;
    while (s->fraction >= 1) {
        s->fraction -= 1;
        rtc_second(r);
    }
}
/* Determine the signal on the RTC multifunction pin. */
static inline bool rtc_mfp(unsigned char *r, LeRtc *s) {
    if (r[7] & 64) {
        if (!s->main || !s->oscillator || !(r[3] & 32))
            return false;
        double hz = (r[7] & 4) ? 64 : (double[]){1, 4096, 8192, 32768}[r[7] & 3];
        return fmod((((r[7] & 3) == 3 && !(r[7] & 4)) ? s->raw_phase : s->phase) * hz, 1) < .5;
    }
    unsigned en = (r[7] >> 4) & 3;
    if (en) {
        bool f0 = r[13] & 8, f1 = r[20] & 8, pol = r[13] & 128;
        bool out = en == 3 ? (pol ? (f0 || f1) : !(f0 && f1))
                           : (pol ? (en == 1 ? f0 : f1) : !(en == 1 ? f0 : f1));
        return !out;
    }
    return s->main && !(r[7] & 128);
}
#endif
