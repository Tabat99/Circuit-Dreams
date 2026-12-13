/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Electrical integration of the simulated real-time clock. */

/* Update the RTC from the current state. */
static bool le_rtc_update(cd_circuit *c, unsigned n, double wall) {
    CdElectrical *e = c->electrical;
    LeEeprom *s = e->eeprom[n];
    LeRtc *r = &s->rtc;
    int ground = e->parent[le_pin(n, false, 7)], power = e->parent[le_pin(n, false, 6)],
        bat = e->parent[le_pin(n, false, 4)];
    double lo = e->voltage[ground], v = e->voltage[power] - lo, b = e->voltage[bat] - lo;
    bool main = !e->power_off && e->logic_ground[n] && !e->floating[power] && v >= 1.5 && v <= 5.5;
    bool fitted = false;
    for (unsigned k = 0; k < c->circuit.nodes; k++)
        if (c->circuit.node[k].type == GC_BATTERY && e->parent[le_pin(k, false, 0)] == ground) {
            int positive = e->parent[le_pin(k, true, 0)];
            fitted |= positive == bat;
            for (unsigned j = 0; j < c->circuit.nodes; j++)
                if (c->circuit.node[j].type == GC_RESISTOR ||
                    cd_is_diode((cd_type)c->circuit.node[j].type)) {
                    int a = e->parent[le_pin(j, false, 0)], bpin = e->parent[le_pin(j, true, 0)];
                    fitted |= (a == positive && bpin == bat) || (bpin == positive && a == bat);
                }
        }
    bool battery = fitted && e->logic_ground[n] && !e->floating[bat] && b >= 1.3 && b <= 5.5;
    if (!e->floating[bat] && b > 5.5) {
        e->fault_node = n;
        le_error(c, "MCP7940N: VBAT exceeds 5.5 V maximum");
        return false;
    }
    unsigned char old[96];
    memcpy(old, s->data, 96);
    rtc_power(s->data, r, main, battery);
    bool osc = false;
    double rate = 1;
    bool ext_edge = false;
    bool external = s->data[7] & 8;
    int x1 = e->parent[le_pin(n, false, 2)];
    double bias=.5*fmin(1.2,main?v:b);
    e->rtc_bias[n]=bias;
    double input=e->voltage[x1]-lo;
    if(!external&&(s->data[0]&128)&&(main||r->backup)&&wall<=0&&fabs(input-bias-e->rtc_linear[n])>1e-8)return memcmp(old,s->data,96)!=0;
    bool valid=!e->floating[x1]&&!e->unknown[x1];
    double low=external?.3*v:bias-.01,high=external?.7*v:bias+.01;
    bool level=r->ext_high;
    if(valid){if(input>=high)level=true;else if(input<=low)level=false;}
    if(wall<=0){
        if(valid&&r->ext_seen&&level&&!r->ext_high){
            ext_edge=true;
            double edge=c->runtime.time;
            if(r->sample_valid&&c->runtime.time>r->sample_time&&input>r->sample_voltage)
                edge=r->sample_time+(c->runtime.time-r->sample_time)*fmax(0,fmin(1,(high-r->sample_voltage)/(input-r->sample_voltage)));
            if(r->ext_last>0)r->ext_period=edge-r->ext_last;
            r->ext_last=edge;
        }
        r->ext_high=level;r->ext_seen=valid;
        r->sample_valid=valid;r->sample_time=c->runtime.time;r->sample_voltage=input;
    }
    osc=((s->data[0]&128)||external)&&valid&&r->ext_period>0&&(wall>0||c->runtime.time-r->ext_last<4*r->ext_period);
    rate=r->ext_period>0?1/(32768*r->ext_period):1;
    r->oscillator = osc;
    r->rate = rate;
    double dt = wall > 0 ? (battery ? wall : 0) : fmax(0, c->runtime.time - r->last_sim);
    r->last_sim = c->runtime.time;
    if (wall <= 0) {
        r->rate = 1;
        rtc_advance(s->data, r, osc ? (ext_edge ? 1.0 / 32768 : 0) : dt);
        r->rate = rate;
    } else
        rtc_advance(s->data, r, dt);
    rtc_alarms(s->data);
    bool mfp=rtc_mfp(s->data,r);
    if(wall<=0&&(s->data[7]&0x47)==0x43&&r->main&&r->oscillator&&(s->data[3]&32))mfp=level;
    bool changed=mfp!=r->mfp;
    r->mfp = mfp;
    if (memcmp(old, s->data, 96))
        s->revision++;
    return changed;
}
