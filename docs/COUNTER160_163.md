# 160A–163A synchronous counter family

Place **COUNTER 160-163** under ICs and double-click to choose Generic or a named
SN74LS160A, SN74LS161A, SN74LS162A or SN74LS163A model. They share the same pinout,
so changing models preserves the circuit wiring. Model changes reset simulation
state; assert clear or load a known value again afterward.

| Model | Normal count | Clear |
|---|---|---|
| Generic | Binary 0–15 | Asynchronous, ideal timing checks |
| SN74LS160A | BCD 0–9 | Asynchronous active LOW |
| SN74LS161A | Binary 0–15 | Asynchronous active LOW |
| SN74LS162A | BCD 0–9 | Active LOW, sampled on rising clock |
| SN74LS163A | Binary 0–15 | Active LOW, sampled on rising clock |

All load on a rising clock when /LOAD is LOW, regardless of enables. Otherwise
ENP and ENT must both be HIGH to count; either LOW holds. Clear takes priority.
RCO is combinational and gated by ENT, not ENP. Normal terminal count is 9 or 15.
For cascading, share the clock and feed the low counter's RCO into the higher
counter's ENT. RCO is not an independent overflow latch or the next clock.

Pins: CLK=2; D0–D3=3,4,5,6; /LOAD=9; ENP=7; ENT=10; /CLR=1;
Q0–Q3=14,13,12,11; RCO=15. VCC=16 and GND=8 are selected in properties.
Power-up count is unknown until clear/load establishes it. Pause preserves state;
depowering discards it. Unknown inputs propagate only to states they can affect.

## Example

Guided lesson **15** and `examples/counter160-163-controls.lg` expose the data,
load, enables and clear on eight DIP positions with 10K pull-downs. A 1Hz
oscillator drives the counter. Five independently current-limited LEDs show Q0–Q3
and RCO. The initial clear is LOW. Release DIP 8 after Run to start counting.
Switches 1–4 are parallel data, 5=/LOAD, 6=ENP, 7=ENT, 8=/CLR.

## Timing and limits

Config: `defaults_logic.txt`. Source: TI SDLS060 pp.14–15, commercial SN74LS rows.
Supply 4.75–5.25V; LOW <=0.8V, HIGH >=2.0V. Timing conditions: 5V, 25C, CL=15pF,
RL=2K. No 54-series or S-series models are included.

| Path | LOW→HIGH typ/max ns | HIGH→LOW typ/max ns |
|---|---:|---:|
| CLK→Q | 13/24 | 18/27 |
| CLK→RCO | 20/35 | 18/35 |
| ENT→RCO | 9/14 | 9/14 |
| Clear→Q | — | 20/28 |

For 160A/161A, clear delay is measured from /CLR; for 162A/163A from the rising
clock with clear asserted. Typical values drive simulation; maxima are metadata.
The clear-to-RCO path uses the clear delay as a conservative model envelope.
Setup 20ns, hold 3ns, clear pulse 20ns, clear release 25ns. The 25ns clock-pulse
requirement is conservatively applied to HIGH and LOW intervals. Only inputs
relevant to the sampled action are subject to setup/hold checks. Timing violations
stop simulation and identify the affected node. Generic timing checks default to
zero and can be configured. Settings survive save/load via logic-counter records.

BCD parallel loading accepts raw nibbles 10–15, but their subsequent counting
sequence and carry indication are uncharacterized here: counting becomes unknown
until clear or valid load. Use 0–9 for normal BCD operation. This model does not
claim transistor-level LS drive/current, leakage, edge waveforms or voltage/load
interpolation. Counter interiors are not combinational paths in the timing tool.

No application testing code, targets or smoke modes are included. Rebuild the
whole application after applying this patch, since cd_logic_model has grown.
