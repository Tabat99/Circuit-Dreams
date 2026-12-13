/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Command-line simulator argument handling and output. */
#include "record_scan.h"
#include "circuit_dreams.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* Load a circuit, apply command-line inputs, and print the final node states. */
int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: circuit-dreams FILE [--set NODE=0|1] [--seconds N] [--tick N] [--max-steps N (0 = unlimited)]\n");
        return 2;
    }
    char error[256];
    cd_circuit *c = cd_load(argv[1], error, sizeof error);
    if (!c) {
        fprintf(stderr, "%s\n", error);
        return 1;
    }
    cd_require_ground(c, true);
    if (!cd_reset(c)) {
        fprintf(stderr, "%s\n", cd_error(c));
        cd_destroy(c);
        return 1;
    }
    double seconds = 0, tick = 1.0 / 60;
    unsigned max_steps = 1000000;
    for (int i = 2; i < argc; i++) {
        if (i + 1 >= argc)
            goto usage;
        const char *option = argv[i++], *arg = argv[i];
        if (!strcmp(option, "--set")) {
            unsigned n, v;
            char tail;
            if (cd_record_scan(arg, "%u=%u%c", &n, &v, &tail) != 2 || v > 1 || !cd_set_input(c, n, v != 0))
                goto usage;
        } else if (!strcmp(option, "--max-steps")) {
            char tail;
            if (cd_record_scan(arg, "%u%c", &max_steps, &tail) != 1)
                goto usage;
        } else if (!strcmp(option, "--seconds") || !strcmp(option, "--tick")) {
            char *end;
            double v = strtod(arg, &end);
            if (end == arg || *end || !isfinite(v) || v < 0)
                goto usage;
            if (!strcmp(option, "--seconds"))
                seconds = v;
            else {
                if (v <= 0)
                    goto usage;
                tick = v;
            }
        } else
            goto usage;
    }
    if (!cd_step(c, 0))
        goto failed;
    unsigned remaining_steps = max_steps;
    while (seconds > 0) {
        double dt = seconds < tick ? seconds : tick;
        double remaining = seconds - dt;
        if (!(remaining < seconds)) {
            fprintf(stderr, "Time tick is too small to advance the requested duration\n");
            cd_destroy(c);
            return 2;
        }
        if (!cd_step_limited(c, dt, max_steps ? &remaining_steps : NULL))
            goto failed;
        seconds = remaining;
    }
    for (unsigned i = 0; i < cd_node_count(c); i++) {
        bool v;
        printf("%u:", i);
        for (unsigned p = 0; cd_get_output(c, i, p, &v); p++) {
            cd_signal_state state = cd_terminal_state(c, i, true, p);
            if (cd_is_logic(cd_node_type(c, i)) && state >= CD_UNKNOWN)
                printf(" %u=%s", p, state == CD_UNKNOWN ? "X" : "Z");
            else
                printf(" %u=%d", p, v);
        }
        cd_type type = cd_node_type(c, i);
        if (type == CD_VOLTMETER || type == CD_AMMETER) {
            double reading;
            if (cd_meter_reading(c, i, &reading))
                printf(" meter=%.9g %s", reading, type == CD_VOLTMETER ? "V" : "A");
            else
                printf(" meter=FLOAT");
        }
        putchar('\n');
    }
    cd_destroy(c);
    return 0;
usage:
    fprintf(stderr, "Invalid argument. Use --set NODE=0|1, --seconds N, --tick N, or --max-steps N.\n");
    cd_destroy(c);
    return 2;
failed:
    fprintf(stderr, "%s\n", cd_error(c));
    cd_destroy(c);
    return 1;
}
