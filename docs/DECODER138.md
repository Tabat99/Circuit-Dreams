# 138 decoder addition

Place **DECODER 138** under **ICs** and double-click it to choose Generic,
SN74HCT138 or SN74LS138. POWER and GROUND are selected in properties. The
symbol shows physical pin numbers; VCC is pin 16 and GND is pin 8.

Signal order: A, B, C, /G2A, /G2B, G1. A is the least-significant address bit.
Both /G2 inputs must be LOW and G1 HIGH. Exactly one /Y output is driven LOW;
the others are driven HIGH. Disabled outputs are driven HIGH, not high impedance.
Unknown inputs only make outputs unknown when they can affect their value.

The Logic table button shows all 64 binary input combinations. The new guided
lesson (13) and `examples/decoder138-leds.lg` use actual signal wires, a 10K
pull-down resistor network and eight current-limited LEDs. Only the selected
LOW output lights its LED. DIP switches 1-3 select A/B/C, 4/5 control /G2A and
/G2B, and 6 controls G1. Switches 7/8 are unused.

## Models and timing

Config entries are in `config/defaults_logic.txt`. HCT operates at 4.5-5.5V;
LS at 4.75-5.25V; both use 0.8V/2.0V input thresholds. Inertial execution uses
typical delays. Maximum delays are metadata for inspection and timing analysis.
Address and enable paths have separate configurable delays.

- **SN74HCT138:** TI SCLS171F section 5.5, CL=50pF. Uses the fixed 4.5V row:
  address 23ns typical / 45ns full-temperature maximum; enables 22ns / 42ns.
- **SN74LS138:** TI SDLS014, VCC=5V, TA=25C, RL=2K, CL=15pF. Uses the larger
  values over the two/three-level paths for each edge: address LOW-to-HIGH
  21ns/27ns, HIGH-to-LOW 20ns/41ns; enables 14ns/26ns and 20ns/38ns.

These are documented conservative path envelopes, not exact per-output
transistor paths. Timing is not interpolated with voltage or load. As with the
existing logic engine, output levels are ideal rail drives; LS/HCT output-current
limits, input currents, package power and edge waveforms are not transistor-level
models. No 54-series devices have been added.

## Terminal storage

Capacity is now 32 electrical inputs (including hidden power connections) and
16 electrical outputs per node. Output masks and cached masks use 16 bits;
logic event storage and pin indexing use the corresponding shared limits.
The node and wire-count limits and analogue solver unknown-count limit are
unchanged. Existing type IDs and existing LG1 wire pin numbers are preserved.
The larger public logic-model structure requires rebuilding downstream C clients.

No application test files, test targets or smoke modes have been added.
