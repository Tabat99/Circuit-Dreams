# SN74LS684 and SN74LS688 byte comparators

This patch adds the complete SN74LS684 and carries forward the preceding
SN74LS688 addition, which was absent from the supplied circuit-dreamsU source.
The palette has separate COMPARATOR 682/684/685 and COMPARATOR 688 items, each
with a Generic and named TI model. Both have rail-assigned supplies.

| Condition | 684 /EQ (pin 19) | 684 /GT (pin 1) |
| --- | --- | --- |
| P = Q | LOW | HIGH |
| P > Q | HIGH | LOW |
| P < Q | HIGH | HIGH |

The 688 has one active-LOW /EQ output at pin 19 and an active-LOW /G enable
at pin 1. /G HIGH forces /EQ HIGH; /G LOW permits equality comparison.
Both devices use driven totem-pole outputs, not open-collector outputs.
They compare unsigned bytes without clocks or storage. Do not interchange
the device types in a wired design: pin 1 has a different direction/function.

P0-P7 use pins 2,4,6,8,11,13,15,17; Q0-Q7 use 3,5,7,9,12,14,16,18.
Bit 7 is most significant. VCC is pin 20; ground is pin 10.

## Source and configuration

[Texas Instruments SDLS008 datasheet](https://www.ti.com/lit/ds/symlink/sn74ls684.pdf),
revised March 1988, pages 1-3 and 7-8. Only the commercial 74-series
models are added. The recommended supply row is 4.85-5.25 V; thresholds
are VIL=0.8 V and VIH=2 V. Switching values below use VCC=5 V, TA=25 C,
RL=667 ohm and CL=45 pF. They are reference values, not full-temperature
or arbitrary-load guarantees.

| Model/path | LOW-to-HIGH typical / maximum | HIGH-to-LOW typical / maximum |
| --- | --- | --- |
| 684 P to /EQ | 15 / 25 ns | 17 / 25 ns |
| 684 Q to /EQ | 16 / 26 ns | 15 / 25 ns |
| 684 P to /GT | 22 / 30 ns | 17 / 30 ns |
| 684 Q to /GT | 24 / 30 ns | 20 / 30 ns |
| 688 P or Q to /EQ | 12 / 18 ns | 17 / 23 ns |
| 688 /G to /EQ | 12 / 18 ns | 13 / 20 ns |

config/defaults_logic.txt holds identity, supply, threshold and timing
entries. The ordinary I0_Y_ through I7_Y_ paths describe P inputs;
I8_Y_ through I15_Y_ describe Q inputs. For the 684 these paths apply
to /EQ. The 688 also uses I16_Y_ for /G. Suffixes are tplh_typ_ns,
tphl_typ_ns, tplh_max_ns and tphl_max_ns.

The 684's P_GT_ and Q_GT_ keys accept the same four suffixes for /GT.
These group overrides are saved in an optional logic-magnitude LG1 record.
Unspecified groups fall back to the ordinary input path. No legacy record
is changed. The model validator checks finite, nonnegative timing and
maximum >= typical, while -1 remains the unspecified/fallback sentinel.

Execution uses typical inertial delays. The path estimator uses typical
and maximum values for the actual output being traversed. The properties
window shows P0/Q0 equality timing and P/Q greater timing; independently
configured equality timing on other input pins still applies.

## Unknown inputs and limits

Comparison walks from bit 7 down to bit 0, retaining possible less/equal/
greater relationships. A decisive known higher bit makes lower unknown
bits irrelevant for greater-than. A known mismatch rules out equality.
The work is bounded by eight bit pairs and does not enumerate 65,536
possible byte pairs during simulation.

The 688's disabled /G or a definite mismatch holds /EQ HIGH despite other
indeterminate inputs. Otherwise uncertainty remains. Use pull resistors
for switch inputs. Floating-input leakage, the datasheet's typical 0.4 V
input hysteresis, package power, output current-limit failure, detailed
rise/fall waveforms and load/temperature scaling are not modelled.
Out-of-range supplies produce unknown outputs.

## Editor and examples

Both symbols show physical pin numbers and have compact three-row function
tables rather than enormous binary tables. Guided example 17 demonstrates
the 688 and enable control; example 18 demonstrates the 684's equal,
greater and less cases. Both use two DIP banks with visible signal wires
and 10K pull-down networks. Each active-LOW indicator has its own 1K
resistor and is wired from POWER to the sinking output.

New examples:
- examples/comparator688-equality.lg
- examples/comparator684-magnitude.lg

Extract the changed-files ZIP over circuit-dreamsU and run bash build.sh.
No application testing code, test targets or verification binaries are added.
