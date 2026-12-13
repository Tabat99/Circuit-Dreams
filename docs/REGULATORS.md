# Regulators and rail markers

Six appended component IDs preserve old LG1 numbering: REG7805/7809/7812,
REG7905/7909/7912, POWER_MARKER and GROUND_MARKER. Existing files are unchanged.
Regulators use input 0=IN, input 1=GND and output 0=OUT. The UI labels give
TO-220 pin numbers (78xx: 1/2/3; 79xx: 2/1/3 for IN/GND/OUT).

These are educational family models, not exact vendor models. Nominal outputs
are +5/+9/+12 and -5/-9/-12 V. The pass branch transfers current between IN and
OUT with a 0.1-ohm regulation slope, 2 V dropout, 1 A limit and 5 mA ground
current. The ground-current shunt is independent of output conduction: it
rises continuously from zero to 5 mA over 0..2 V input magnitude, then stays
at 5 mA. An output capacitor holding the output above the dropout target
turns off the pass current without removing the ground-current load. Negative
parts reverse current direction. Wrong input polarity below
-0.3 V in the part's signed frame, or input magnitude above 35 V, faults.
No thermal, SOA, stability, noise, reverse-current or startup model is claimed.

Positive pinout and example capacitor guidance:
https://www.st.com/resource/en/datasheet/l78.pdf
Negative pinout and capacitor requirements:
https://www.st.com/resource/en/datasheet/l79.pdf
https://www.ti.com/lit/ds/symlink/lm79.pdf
The six labels describe family equivalents; the -9 V option is not a claim
that each linked vendor currently sells that exact fixed-voltage variant.

Both markers expose output-side terminal 0 as a bidirectional electrical net
connection. They participate in stable rail IDs, unique rail names, default
selection, links, assignment, deletion warnings, undo and LG1 serialization.
POWER_MARKER never stamps a voltage source, even when rail-external is false.
GROUND_MARKER stamps a local zero reference without unioning separate islands.
Default selection is exclusive across POWER + POWER_MARKER and across
GROUND + GROUND_MARKER. Existing assignments do not silently change.

A power marker's supply metadata is not a nominal voltage constraint. The
editor accepts it as a rail candidate and runtime models evaluate the actual
supply voltage. Its card shows the measured wire voltage, not the rail label.
A disconnected pin warns in Check; regulator IN/GND/OUT pins must all be wired.
