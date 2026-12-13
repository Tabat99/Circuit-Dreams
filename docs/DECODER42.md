# 42 BCD-to-decimal decoder

This patch adds DECODER 42 under ICs, with Generic, CD74HC42 and
CD74HCT42 models. It represents one complete 16-pin device. The two
supply pins are assigned through power-rail properties.

## Operation

A0 is the least-significant input; A3 is the most significant. A binary
input from 0 to 9 drives the matching /Y output LOW and every other output
HIGH. Codes 10 through 15 drive all ten outputs HIGH. There is no enable,
clock or storage. Outputs are push-pull, not open-collector or tri-state.

Indeterminate input voltages propagate uncertainty only to outputs that
could be selected: a known mismatching address bit keeps an output HIGH.
This uses the existing electrical solver and its simplified driver model;
it is not a transistor-level or floating-input leakage model.

| Signal | Physical pin |
| --- | --- |
| A0, A1, A2, A3 | 15, 14, 13, 12 |
| /Y0, /Y1, /Y2, /Y3, /Y4 | 1, 2, 3, 4, 5 |
| /Y5, /Y6, /Y7, /Y8, /Y9 | 6, 7, 9, 10, 11 |
| VCC, GROUND | 16, 8 |

Double-click a placed device to select a variant, inspect its timing or
open the 16-row truth table. Variants share the same terminals, so changing
between HC and HCT does not require rewiring. Supply limits and thresholds
come from the selected model, not from the Generic model.

## Config and datasheet reference

Source: the supplied Texas Instruments CD74HC42/CD74HCT42 datasheet,
SCHS133C, revised May 2003, pages 1-5. No CD54 model is included.
The entries are in config/defaults_logic.txt. All four address-to-output
paths use the datasheet's common input-to-Y propagation figures; they may
be overridden separately using I0_Y_ through I3_Y_ timing keys.

| Variant | Supply | LOW / HIGH boundaries | Typical propagation | Stored maximum |
| --- | --- | --- | --- | --- |
| CD74HC42 | 2-6 V | 0.25 / 0.75 times supply | 12 ns | 150 ns |
| CD74HCT42 | 4.5-5.5 V | 0.8 / 2 V | 14 ns | 35 ns |

HC thresholds deliberately use conservative fractions valid across the
supply range: the 2 V row specifies 0.5 V LOW and 1.5 V HIGH. They do not
interpolate the less restrictive 0.3/0.7 fractions given at higher voltages.

Both typical figures are specified at 5 V, CL=15 pF and 25 C. The HC stored
maximum is the conservative 2 V, CL=50 pF, 25 C value, covering the rated
voltage range; the HCT maximum is at 4.5 V, CL=50 pF, 25 C. These are
reference values with different load/voltage conditions, not the same
operating-point timing pair or full-temperature guarantees.

Execution uses configured typical inertial delays. The timing estimator
can report the stored maximum. Timing is not automatically interpolated
with supply, temperature or output capacitance. Output rise/fall waveforms,
fanout limits, current-limit failure and package power are not modelled.
Out-of-range supplies produce unknown outputs through the shared logic model.

## Guided example 16

examples/decoder42-decimal-leds.lg contains four DIP controls, four 10K
pull-downs and ten labelled LEDs, each with a 1K resistor. Every signal is
connected by visible wires. The LEDs are wired from +5V to the decoder so
the selected LOW output sinks current. Run the example; zero lights LED 0.
Try switches 1+3 for five, then 2+4 for invalid code ten (all LEDs off).

Extract this changed-files ZIP over the preceding counter patch and rebuild
with bash build.sh. No testing sources, binaries or build targets are added.
