# 85 magnitude comparator

Place **COMPARATOR 85** under **ICs**, then double-click to select Generic or
**CD74HCT85**. VCC (16) and GND (8) are assigned through properties. Outputs are
active HIGH: GT=A>B (5), EQ=A=B (6), LT=A<B (7).

Inputs are A0-A3 (10,12,13,15), B0-B3 (9,11,14,1), I_GT (4), I_EQ (3), I_LT (2).
Bit 3 is most significant. For a standalone chip, tie I_EQ HIGH and I_GT/I_LT LOW.
For series expansion, feed the lower-word comparator's GT/EQ/LT outputs into the
corresponding inputs of the higher-word comparator; read the higher-word outputs.

When local words differ, their comparison overrides cascade inputs. For equal
local words, I_EQ HIGH forces EQ HIGH and GT/LT LOW. With I_EQ LOW, GT=NOT(I_LT)
and LT=NOT(I_GT). Thus both magnitude outputs can legitimately be HIGH or LOW.
This includes the datasheet's parallel-cascading rows; no output is three-state.
Unknown inputs affect outputs only when compatible binary assignments disagree.

**Guided lesson 14** and `examples/comparator85-eight-bit.lg` compare two bytes
using two chips, two DIP blocks, pull-down resistor networks and three LEDs with
individual 1K resistors. All signal and cascade connections are physical wires.

The Logic table displays all 2048 binary combinations. IGT/IEQ/ILT are cascade
inputs and OGT/OEQ/OLT are outputs. HELP includes step-by-step use and cascading.

## Model and timing

TI CD74HCT85, SCHS136F, sections 5.2, 5.4, 5.5 and 7.3. Supply 4.5-5.5V;
LOW threshold 0.8V and HIGH threshold 2.0V. No 54-series device is added.

Typical delays reference the datasheet's 5V/15pF note. Conservative maxima use the
4.5V full-temperature commercial CD74HCT85 column (-55 to 125C):

| Path group | Typical ns | Maximum ns |
|---|---:|---:|
| A/B data to GT/LT | 15 | 56 |
| A/B data to EQ | 17 | 60 |
| Cascade to GT/LT | 12 | 45 |
| Cascade to EQ | 13 | 47 |

The cascade-to-EQ value uses the characterized I_GT-to-EQ envelope for all cascade
inputs. Execution uses typical inertial delays; maxima support timing inspection.
Four group overrides in defaults_logic.txt are saved as an optional logic-compare
snapshot record. Generic/older model records retain their ordinary per-input timing.
Voltage/load interpolation and transistor-level drive, leakage and edge waveforms
are outside this logic/timing model. Existing component type IDs are unchanged.

Rebuild the whole project: the public cd_logic_model structure has grown to store
these timing groups. No testing code, test targets or smoke modes are included.
