/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* I2C master signal driving and electrical transfer progression. */

/* Advance the simulated I2C master using current bus voltages. */
static bool le_master(cd_circuit *c, unsigned n) {
    CdElectrical *e = c->electrical;
    LeMaster *m = e->master[n];
    if (!m->active)
        return false;
    int ground = e->parent[le_pin(n, false, 3)], power = e->parent[le_pin(n, false, 2)];
    double lo = e->voltage[ground], v = e->voltage[power] - lo, now = c->runtime.time;
    bool levels[2];
    for (unsigned p = 0; p < 2; p++) {
        int pin = e->parent[le_pin(n, false, p)];
        if (e->power_off || !e->logic_ground[n] || v <= 0 || e->floating[pin] || e->unknown[pin]) {
            m->active = false;
            m->failed = true;
            m->scl = m->sda = false;
            snprintf(m->status, sizeof m->status,
                     "Bus unpowered/floating: add external SDA and SCL pull-ups");
            return true;
        }
        levels[p] = e->voltage[pin] - lo >= .7 * v;
        bool previous = p ? m->last_sda : m->last_scl;
        if (!m->observed || levels[p] != previous)
            im_note(m, now, p, levels[p] ? 1 : 0, levels[p] ? 2 : ((p ? m->sda : m->scl) ? 0 : 1));
    }
    m->last_scl = levels[0];
    m->last_sda = levels[1];
    m->observed = true;
    if (now + 1e-15 < m->due)
        return false;
    if (m->pos) {
        ImOp *prev = &m->ops[m->pos - 1];
        if (!prev->scl && !levels[0]) {
            if (!m->stretch)
                m->stretch = now;
            if (now - m->stretch > .1) {
                m->failed = true;
                m->active = m->scl = m->sda = false;
                strcpy(m->status, "SCL held LOW for over 100 ms");
                return true;
            }
            m->due = now + m->half;
            return false;
        }
        m->stretch = 0;
        if (prev->sample == 1 && levels[1] && !m->failed) {
            m->failed = true;
            snprintf(m->status, sizeof m->status, "NACK at transfer clock %u", m->pos / 2);
            m->count = m->pos;
            im_stop(m);
        } else if (prev->sample == 2)
            m->data[prev->byte] = (unsigned char)((m->data[prev->byte] << 1) | levels[1]);
        prev->sample = 0;
    }
    if (m->pos == m->count) {
        m->active = false;
        m->scl = m->sda = false;
        if (!m->failed)
            strcpy(m->status, m->read ? "Read complete" : "Write complete");
        return true;
    }
    ImOp *op = &m->ops[m->pos++];
    bool changed = m->scl != op->scl || m->sda != op->sda;
    if (m->scl != op->scl && !op->scl)
        im_note(m, now, 0, op->scl ? 0 : 2, 0);
    if (m->sda != op->sda && !op->sda)
        im_note(m, now, 1, op->sda ? 0 : 2, 0);
    m->scl = op->scl;
    m->sda = op->sda;
    m->due = now + (op->wait > 0 ? op->wait : m->half);
    return changed;
}
