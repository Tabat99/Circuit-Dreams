/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Construction and tracking of simulated I2C master transfers. */
#ifndef CD_I2C_MASTER_PRIVATE_H
#define CD_I2C_MASTER_PRIVATE_H
#define IM_MAX_BYTES 512
#define IM_MAX_OPS 20000
#define IM_MAX_LOG 8192
typedef struct {
    unsigned char scl, sda, sample;
    unsigned short byte;
    double wait;
} ImOp;
typedef struct {
    ImOp *ops;
    unsigned count, pos;
    cd_i2c_log_entry *log;
    unsigned logs;
    unsigned char data[IM_MAX_BYTES];
    unsigned bytes;
    bool active, failed, logging, truncated, scl, sda, observed, last_scl, last_sda, read;
    double due, half, stretch;
    char status[128];
} LeMaster;
/* Append an entry to the I2C transfer log. */
static void im_note(LeMaster *m, double now, unsigned line, unsigned state, unsigned owner) {
    if (!m->logging)
        return;
    if (m->logs == IM_MAX_LOG) {
        m->truncated = true;
        return;
    }
    m->log[m->logs++] = (cd_i2c_log_entry){now, line, state, owner};
}
/* Append a bus operation to the I2C master sequence. */
static bool im_op(LeMaster *m, bool scl, bool sda, unsigned sample, unsigned byte, double wait) {
    if (m->count >= IM_MAX_OPS)
        return false;
    m->ops[m->count++] = (ImOp){scl, sda, (unsigned char)sample, (unsigned short)byte, wait};
    return true;
}
/* Start the I2C and initialise its state. */
static bool im_start(LeMaster *m) {
    return im_op(m, 1, 0, 0, 0, 0) && im_op(m, 0, 0, 0, 0, 0) && im_op(m, 0, 1, 0, 0, 0) &&
           im_op(m, 1, 1, 0, 0, 0);
}
/* Stop the active I2C. */
static bool im_stop(LeMaster *m) {
    return im_op(m, 1, 1, 0, 0, 0) && im_op(m, 0, 1, 0, 0, 0) && im_op(m, 0, 0, 0, 0, 0);
}
/* Add the clock and data operations for sending one I2C byte. */
static bool im_send(LeMaster *m, unsigned byte) {
    for (unsigned mask = 128; mask; mask >>= 1)
        if (!im_op(m, 1, !(byte & mask), 0, 0, 0) || !im_op(m, 0, !(byte & mask), 0, 0, 0))
            return false;
    return im_op(m, 1, 0, 0, 0, 0) && im_op(m, 0, 0, 1, 0, 0);
}
/* Read the I2C into caller-provided storage. */
static bool im_read(LeMaster *m, unsigned byte, bool last) {
    for (unsigned j = 0; j < 8; j++)
        if (!im_op(m, 1, 0, 0, 0, 0) || !im_op(m, 0, 0, 2, byte, 0))
            return false;
    return im_op(m, 1, !last, 0, 0, 0) && im_op(m, 0, !last, 0, 0, 0);
}
/* Construct the bus sequence for the requested I2C transaction. */
static bool im_prepare(LeMaster *m, unsigned dev, unsigned address, unsigned width,
                       const unsigned char *data, unsigned count, bool read, double hz,
                       bool logging, double now) {
    if (m->active || dev > 127 || width > 2 || !count || count > IM_MAX_BYTES || hz < 1 ||
        hz > 1e6 || !isfinite(hz) || address > (width == 2 ? 131071u : 255u) ||
        (width == 2 && count > 131072 - address))
        return false;
    if (!m->ops)
        m->ops = calloc(IM_MAX_OPS, sizeof *m->ops);
    if (logging && !m->log)
        m->log = calloc(IM_MAX_LOG, sizeof *m->log);
    if (!m->ops || (logging && !m->log))
        return false;
    m->count = m->pos = m->logs = 0;
    m->logging = logging;
    m->truncated = m->failed = false;
    m->bytes = count;
    m->read = read;
    m->half = .5 / hz;
    m->due = now;
    m->scl = m->sda = false;
    m->observed = false;
    m->stretch = 0;
    memset(m->data, 0, sizeof m->data);
    if (!read)
        memcpy(m->data, data, count);
    unsigned done = 0;
    while (done < count) {
        unsigned addr = address + done, chunk = count - done;
        if (width == 2) {
            unsigned limit = read ? 65536 - (addr & 65535) : 128 - (addr & 127);
            if (chunk > limit)
                chunk = limit;
        }
        unsigned slave = width == 2 ? ((dev & ~1u) | ((addr >> 16) & 1)) : dev;
        if (!im_start(m))
            return false;
        if (width) {
            if (!im_send(m, slave << 1))
                return false;
            if (width == 2 && !im_send(m, (addr >> 8) & 255))
                return false;
            if (!im_send(m, addr & 255))
                return false;
            if (read && !im_start(m))
                return false;
        }
        if (read) {
            if (!im_send(m, (slave << 1) | 1))
                return false;
            for (unsigned j = 0; j < chunk; j++)
                if (!im_read(m, done + j, j + 1 == chunk))
                    return false;
        } else {
            if (!width && !im_send(m, slave << 1))
                return false;
            for (unsigned j = 0; j < chunk; j++)
                if (!im_send(m, data[done + j]))
                    return false;
        }
        if (!im_stop(m))
            return false;
        if (!read && width == 2 && !im_op(m, 0, 0, 0, 0, .005))
            return false;
        done += chunk;
    }
    m->active = true;
    strcpy(m->status, "Transfer running");
    return true;
}
#endif
