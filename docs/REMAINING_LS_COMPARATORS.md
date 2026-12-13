# SN74LS682, 685, 686 and 687

This patch completes the commercial LS comparator models covered by the supplied
[TI SDLS008 datasheet](https://www.ti.com/lit/ds/symlink/sn74ls684.pdf),
revised March 1988. It does not add 54-series models.

| Model | Palette family | Outputs | Enables | Internal Q bias |
| --- | --- | --- | --- | --- |
| SN74LS682 | COMPARATOR 682/684/685 | Totem-pole | None | Eight 20K pull-ups |
| SN74LS685 | COMPARATOR 682/684/685 | Open collector | None | None |
| SN74LS686 | COMPARATOR 686/687 | Totem-pole | /G1 for /EQ, /G2 for /GT | None |
| SN74LS687 | COMPARATOR 686/687 | Open collector | /G1 for /EQ, /G2 for /GT | None |

The existing SN74LS684 remains in the first family. The existing 688 models
remain separate equality-only comparators. All stay under ICs > COMPARATORS.

## Pins and behaviour

The 20-pin 682/684/685 layout is unchanged: P0-P7 on 2,4,6,8,11,13,15,17;
Q0-Q7 on 3,5,7,9,12,14,16,18; /EQ=19; /GT=1; VCC=20; GROUND=10.

The 24-pin 686/687 layout is P0-P7 on 3,5,8,10,13,15,17,20; Q0-Q7 on
4,6,9,11,14,16,19,21; /G1=2; /G2=23; /EQ=22; /GT=1; VCC=24; GROUND=12.
NC pins 7 and 18 are shown but ignored electrically and by timing traversal.
Circuit check permits them to remain open. The catalog has twenty visible
inputs (sixteen data, two enables, two NCs), two hidden supplies and two outputs.

An enabled output is LOW when its comparison is true. Otherwise it is driven
HIGH on totem-pole models, or released on open-collector models. HIGH on /G1
disables only equality; HIGH on /G2 disables only greater-than. No clock or
state is involved. Known decisive input bits still dominate irrelevant unknowns.

## Electrical modelling

The 682's internal Q pull-ups are conductance stamps from each Q input to the
actual VCC node. The nominal value is configurable with q_pullup_ohms. A zero
value disables the network. Positive values must be between 1e-6 and 1e12 ohm.
External branches form real dividers; for example 20K up and 10K down at 5V
gives 1.667V, which is indeterminate for these LS thresholds. A 1K pull-down
gives 0.238V and a definite LOW. The internal resistor tolerance and the other
TTL input bias/leakage paths are not modelled.

Open-collector outputs use a LOW rail contact or a released contact. They never
create a HIGH rail contact. A released net without a real bias path remains
floating even when connected to a digital input with an implicit return reference.
Multiple open-collector outputs can share a net: an active sink wins. A definite
LOW sink also dominates an uncertain open-collector sink. Ordinary conflicting
totem-pole drivers still trigger the existing short-circuit detection.

cd_terminal_state, cd_logic_output_state and cd_get_output observe the resolved
wire for open-collector outputs. cd_get_output returns false for unknown/floating
OC levels; it does not report the internal HIGH/release request as a physical HIGH.

The driver model is ideal-contact based, as for existing logic. Output current
limits, failure/heating, off-state leakage, voltage clamp damage and the typical
input hysteresis are not modelled. Loaded rise/fall waveforms are simplified.

## Config and timing

The new entries use 4.85-5.25V, VIL=0.8V and VIH=2V from the commercial rows of
SDLS008. The following values come from pages 8 and 10 at 5V, 25C, RL=667 ohm,
CL=45pF. Values are rising/falling typical, then rising/falling maximum, in ns.

| Model | P to /EQ | Q to /EQ | P to /GT | Q to /GT |
| --- | --- | --- | --- | --- |
| 682 | 13/15; 25/25 | 14/15; 25/25 | 20/15; 30/30 | 21/19; 30/30 |
| 685 | 30/19; 45/35 | 24/23; 45/35 | 32/16; 45/35 | 30/20; 45/35 |
| 686 | 13/20; 25/30 | 13/21; 25/30 | 19/15; 30/30 | 18/19; 30/30 |
| 687 | 24/20; 35/30 | 24/20; 35/30 | 24/16; 35/30 | 24/16; 35/30 |

| Model | /G1 to /EQ | /G2 to /GT |
| --- | --- | --- |
| 686 | 11/19; 20/30 | 21/16; 30/25 |
| 687 | 21/18; 35/30 | 24/15; 35/30 |

I0_Y_ through I15_Y_ remain per-input equality timing. P_GT_ and Q_GT_ specify
greater-than groups. For 686/687, I16_Y_ is /G1-to-/EQ and I17_Y_ is /G2-to-/GT.
Cross-enable and NC paths do not exist and are excluded from the timing tool.

Execution uses typical inertial delay to change the output contact. Wire voltage
then follows the attached analog network. Stored maxima are estimator metadata,
not voltage/load/temperature interpolation. The original output transition numbers
already have datasheet test-load conditions; this is not a transistor-level timing model.

open_collector and q_pullup_ohms are saved in an optional logic-topology LG1
record. Old snapshots omit it and keep totem-pole/no-pull-up defaults. Invalid
boolean encodings, non-finite resistance and unsafe tiny nonzero values are rejected.
The catalog capacity is increased to 256 configurable models to leave room for imports.

## Guided examples and HELP

Three fully wired examples are added:
- 20: comparator682-internal-pullups.lg, with Q switches to GROUND and no external Q network.
- 21: comparator686-687-enables.lg, with independent enable controls and 4.7K output pull-ups.
- 22: comparator685-open-collector.lg, with distinct output pull-ups and LED current limiters.

The new HELP pages explain part selection, internal bias, both enable controls,
open-collector wiring and shared outputs. Existing examples remain unchanged.
Apply this changed-files patch over circuit-dreamsV and run bash build.sh.
No application testing code, smoke mode or test targets are added.
