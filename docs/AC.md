# AC sources, transformers and scopes

This first AC implementation uses time-domain simulation. It is not a phasor,
frequency-sweep, magnetic-core or mains safety simulator.

## Source

`AC_SOURCE` has negative input terminal 0 and positive output terminal 0.
Its open-circuit voltage is
`offset + peak * sin(2*pi*frequency*time + phase*pi/180)`.
The source includes its configured series resistance. The component displays
nominal AC-only RMS (`peak/sqrt(2)`); actual terminal voltage depends on loading.
Frequency is 0.01 Hz to 100 kHz, amplitude 0 to 1000 V peak, offset +/-1000 V,
phase +/-360 degrees, resistance 0.01 ohm to 1 megohm. Settings outside these
finite bounds are rejected on input and load. High frequencies require more
solver steps and run more slowly. Reset/depower clears time and stored energy.

## Transformer

`TRANSFORMER` has primary P1/P2 at inputs 0/1 and secondary S1/S2 at outputs
0/1. These input/output names are editor terminal conventions: the electrical
coupling is bidirectional. Currents are positive into P1 and S1.

For primary:secondary turns ratio `n:1`, `Ls=Lp/(n*n)` and
`M=sign*k*sqrt(Lp*Ls)`. Reversing the secondary changes the sign and its dot.
Each winding has its own series resistance. The solver stamps the coupled
backward-Euler companion, `(L/h+R)*i = v + (L/h)*i_previous`, including the
cross terms. At zero time step the winding currents are held. Load reflection
therefore follows the circuit equations rather than a voltage multiplication.

The windings do not union electrical nets or ground references. Floating
secondary components still evolve in their local numerical reference frame.
A gauge anchor is only a solver coordinate; it does not ground the secondary.
Scope differential measurements do not stamp an electrical connection.

The ratio range is 0.01 to 100, primary inductance 1uH to 1000H, winding
resistances 0.01 ohm to 1 megohm, and coupling 0 to 0.9999. Secondary inductance
must remain between 1nH and 1MH. A combination requiring a leakage time-scale
below 32ns is rejected. The time step resolves the source with at least 256
observations per period and also bounds winding time scales.

There is no saturation, core loss, hysteresis, thermal or insulation model,
current rating or damage prediction. Applying DC is not a realistic test of
transformer safety: in this linear model the final current is resistance-limited.
Backward Euler introduces numerical damping; this is an educational model,
not a replacement for a validated SPICE model of a particular transformer.

## Scope and persistence

Scope input 0 is SIG +. Optional input 1 is REF -. With REF - wired, the trace
is differential and can observe an ungrounded secondary. The terminals must
belong to the same conductive island, or both have a defined ground reference;
otherwise samples are invalid. With
REF - unwired, legacy single-ended behaviour is retained. Existing one-input
scope records are upgraded on load without changing signal-wire indices.

Trace autoscale includes signed values and a zero line. The expanded trace
shows the sample-window RMS including DC, and observed minimum and maximum.
Frequency tracks real solver observations with an adaptive voltage envelope
and hysteresis. It requires several consistent cycles and rejects inadequate
solver or display-grid resolution, rather than reporting an aliased trace
frequency. Digital scopes can retain frequency tracking with a short window. The trigger remains an
explicit voltage setting, so zero volts is appropriate for a centred sine.

`ac-source` and `transformer` LG1 records store all settings, shared by the
editor and core loaders. Their parsers validate finite ranges, field counts,
node type, polarity flag and trailing input. Old designs default safely.
Transformers use the configurable T designator prefix; existing prefix files
receive its default when the key is absent. AC sources use the oscillator X
category. No test code is included in production targets or the patch.

Examples 28 and 29 demonstrate the deliberately isolated secondary. Complete floating analogue sections now receive information rather than a
missing-GROUND error. Open returns and device reference requirements still
warn. Their notes also explain the unused editor DC POWER rail.

## RMS meters

Voltage and current meters retain instantaneous mode by default. Per-device
AC-only RMS subtracts the measured DC mean; AC+DC RMS retains it. The window
is configurable from 100us to 1000s. Allow a full window before reading, and
include whole cycles for a stable result. Labels AC and A+D distinguish the
two RMS modes. WAIT is warm-up; FLOAT remains an invalid measurement.

Every accepted solver observation contributes a time-weighted integral of
voltage/current and its square. A bounded 256-bin rolling window retains those
integrals; partially expired bins are proportionally removed. This avoids
aliasing from sparse meter display samples. Values remain steady while paused
and history resets on reset/depower. The meter does not impose a solver step;
very rapid transients still require adequate circuit solver resolution.
`meter-mode` records save mode and window, with finite/type/range validation.

## RMS entry and reference diagnostics

The editor stores source voltage canonically in peak volts and saves the
Peak/RMS entry preference in optional `# editor-ac-rms` metadata. Old files
without that metadata keep their original peak interpretation. The RMS/Peak
buttons convert pending input; Cancel does not change the component. The
240V RMS / 50Hz preset uses 240*sqrt(2) peak volts, zero offset/phase and the
existing source resistance. This is a waveform preset, not a rated mains source.

Reference checks use the solver's resolved conductive net IDs, including
live contacts and net labels. A candidate source/winding needs an alternate
return path; an isolated differential instrument counts as a measurement path.
Unconnected ends of two-terminal parts and transformer windings still warn.
Power/ground checks remain for devices that need assigned rails. The absence
of a DC POWER block alone is not an error for an AC/battery analogue circuit.
Floating battery circuits evolve their local passive state, and ordinary LEDs
use differential current rather than requiring a global GROUND reference.
An informational reference message is not a general guarantee of correctness.
