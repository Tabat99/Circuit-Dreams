# Up/down counters, HC comparator models and IC palette sections

This patch adds five named devices together:
- SN74LS192: four-bit BCD up/down counter.
- SN74LS193: four-bit binary up/down counter.
- CD74HC688 and CD74HCT688: pin-compatible equality comparator variants.
- CD74HC85: pin-compatible four-bit magnitude comparator variant.

The ICs palette now has COMPARATORS (85, 684, 688) and
ENCODERS/DECODERS (42, 138). Items keep second-level indentation. Opening
any subsection closes the other subsections. There are currently no encoder
devices; the combined section includes all existing decoder devices.

## 192/193 model

Both named models use COUNTER 192-193. Signal inputs, in storage order,
are UP(5), DOWN(4), D0(15), D1(1), D2(10), D3(9), /LOAD(11), CLR(14).
Hidden supplies are VCC(16) and GROUND(8). Outputs are Q0(3), Q1(2),
Q2(6), Q3(7), /CO(12), /BO(13). The 192 counts modulo ten and the 193
modulo sixteen. A rising edge counts while the other clock remains HIGH.

CLR is active HIGH and overrides all other controls. /LOAD is active LOW
and asynchronous: while LOW, the outputs follow preset inputs. Releasing
/LOAD retains the preset. /CO is LOW at the upper terminal count while UP
is LOW. /BO is LOW at zero while DOWN is LOW. Cascade /CO to the next UP
or /BO to the next DOWN, with the unused clocks HIGH.

The state is a set of possible nibbles. Unknown control voltages preserve
all compatible states. Simultaneous definite rising clock edges produce
unknown state. Counting from an invalid BCD preset is deliberately
uncharacterized; clear or load a valid digit to recover. Pause retains state;
depowering discards state. The guided lesson starts with clear asserted.

Reference: [TI SDLS074](https://www.ti.com/lit/ds/symlink/sn74ls193.pdf),
March 1988, commercial LS table on page 8. No 54-series or non-LS models
are introduced. Recommended supply is 4.75-5.25 V; VIL=0.8 V, VIH=2 V.

| Path | Rising typical / max | Falling typical / max |
| --- | --- | --- |
| UP/DOWN to Q | 27 / 38 ns | 30 / 47 ns |
| /LOAD to Q | 24 / 40 ns | 25 / 40 ns |
| CLR to Q | Not applicable | 23 / 35 ns |
| UP to /CO | 17 / 26 ns | 18 / 24 ns |
| DOWN to /BO | 16 / 24 ns | 15 / 24 ns |

These are 5 V, 25 C, CL=15 pF, RL=2K values. Clock/clear/load pulse checks
use 20 ns minimum width. Data setup is 20 ns before /LOAD rises and hold
is 5 ns afterwards. Clear/load recovery before counting is 15 ns.
Timing violations identify the node and stop simulation. Clock pulse checks
apply conservatively to both HIGH and LOW intervals; no additional
artificial simulation rate cap is added.

Execution uses typical inertial delays. Carry/borrow responses to asynchronous
clear or preset changes use a conservative envelope of Q and terminal-output
delays, since the table does not characterize those paths separately. Output
current limits, bounce, metastability, load/temperature-dependent delay and
analog edge waveforms are not modelled.

Existing counter fields configure common constraints and /CO timing.
New borrow_* keys set /BO delays and maxima. load_recovery_ns sets /LOAD
recovery. These are stored in an optional logic-updown snapshot record;
old designs without the record retain generic defaults. The new stateful
counter is excluded from combinational timing paths.

## Comparator variants

References: [TI SCHS196E](https://www.ti.com/lit/ds/symlink/cd74hc688.pdf)
and [TI SCHS136F](https://www.ti.com/lit/ds/symlink/cd74hc85.pdf).
Both HC devices accept 2-6 V, using conservative 0.25/0.75 relative input
thresholds valid over the range. HCT688 accepts 4.5-5.5 V with 0.8/2 V
thresholds. No wiring changes are needed when switching variants of the
same functional device. HC688's A/B and E names map to the existing P/Q
and /G pin-compatible labels.

| Model/path | Typical at 5 V / 15 pF | Stored maximum |
| --- | --- | --- |
| HC688 data | 14 ns | 170 ns |
| HC688 enable | 9 ns | 120 ns |
| HCT688 data | 14 ns | 34 ns |
| HCT688 enable | 9 ns | 24 ns |
| HC85 data to magnitude | 16 ns | 195 ns |
| HC85 data to equality | 14 ns | 175 ns |
| HC85 cascade to magnitude | 11 ns | 140 ns |
| HC85 cascade to equality | 9 ns | 120 ns |

HC maxima are 2 V / 50 pF / 25 C conservative envelopes. HCT688 maxima
are 4.5 V / 50 pF / 25 C. No voltage interpolation is performed. Existing
HCT85, LS688 and all prior device configuration entries are unchanged.

## Guided example and installation

Guided example 19 (examples/counter192-193-up-down.lg) has eight DIP
controls, eight 10K pull-downs, four Q indicators and active-LOW /CO and
/BO indicators. All signal paths are visible wires. It demonstrates manual
up/down pulses, asynchronous loading and clear; select either counter model
in properties. The instructions identify each DIP position.

Overlay this changed-files patch on the preceding 684/688 patch, then run
bash build.sh. No application testing sources, targets or smoke modes are added.
