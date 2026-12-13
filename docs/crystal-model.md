# Crystal resonators

A CRYSTAL is a passive two-terminal resonator. It does not generate a clock by
itself. Use it in an oscillator circuit, such as the MCP7940N X1/X2 stage, with
appropriate load capacitors. A powered CLOCK remains a digital square-wave
source. The RTC MFP clock output is also square-wave, with its usual pull-up.
Use a scope on X1/X2 to examine the analogue oscillation; its DC bias and shape
depend on the oscillator circuit. Not every oscillator node is a perfect sine.

## Equivalent circuit and properties

The electrical model is a Butterworth-Van Dyke branch: series motional
resistance Rm, inductance Lm and capacitance Cm, in parallel with shunt C0.
Properties exposes nominal frequency, Rm (ohms), Cm (fF), C0 (pF), and the
manufacturer's rated load CL (pF). These are saved in the .lg design using a
`crystal-model` record. CL is the load at which nominal frequency is specified;
it is not an extra internal capacitor. Add the real loading components to the
design. With two load capacitors, their series equivalent plus parasitics gives
approximately CL.

For nominal frequency fn:

- fs = fn / sqrt(1 + Cm / (C0 + CL))
- Lm = 1 / ((2*pi*fs)^2 * Cm)
- unloaded parallel resonance fp = fs * sqrt(1 + Cm / C0)

Rm dissipates stored energy. An unexcited crystal supplies none. The motional
branch uses an exact state transition for a linearly varying terminal voltage;
C0 and capacitors attached to crystal terminals use trapezoidal integration.
Timestep is bounded to at most 1/(64*fn). This makes MHz crystal circuits
computationally expensive; there is no frequency-label clock shortcut.

The sub-1-MHz factory default uses representative 32.768-kHz ABS07-120 parameters:
Rm=55 kohm, Cm=3.7 fF, C0=1.2 pF, CL=6 pF. These do not describe every crystal.
These sub-1-MHz defaults also need replacing for other crystal families.
For frequencies >=1 MHz the generic defaults (50 ohm, 10 fF, 3 pF, 12 pF) are
illustrative, not a fitted manufacturer model. Enter parameters for the actual
part. The model requires positive finite values and Q >=10; CL may be zero.
Changing crystal properties requires the simulation's normal rebuild/reset.

Legacy designs without `crystal-model` receive defaults. Legacy minimum/maximum
load-capacitor fields are retained for file compatibility but no longer act as
an artificial oscillator enable/disable test. New records need this patched
version; older binaries will not understand them.

## MCP7940N oscillator and limits

The old RTC shortcut (matching crystal label and capacitors implies a clock)
is removed. A current-limited Pierce stage drives X2 and senses X1. It includes
3 pF typical pin capacitance on each X pin. Startup comes from a tiny driver
perturbation; the crystal itself has no source. Actual X1 crossings clock the
calendar divider. No sustained oscillation means no running crystal clock.
EXTOSC still accepts an externally supplied digital clock.

The internal transistor parameters are not published by Microchip. This stage
is explicitly a behavioural approximation: gm=4 uS, feedback resistance=10 Mohm,
output resistance=1 Mohm and tanh limiting. These are modelling choices, not
claimed Microchip specifications. Startup time, drive level and terminal
amplitude are consequently illustrative; this is not a validated transistor
model or an oscillator margin sign-off tool. Temperature, aging, tolerance,
overtones, nonlinear crystal drive effects and PCB/probe parasitics are not
modelled automatically. The passive RLC model is meaningful near its selected
resonance when supplied with appropriate part parameters.

## Validation

Automated checks cover zero-energy passivity, decaying free oscillation, load
pulling, timestep convergence, actual RTC startup, no sustained clock with the
crystal disconnected, square-wave MFP transitions, and ST stopping the clock.
Core/editor .lg roundtrips preserve all four parameters; legacy files load and
invalid parameters are rejected. Existing 31 guided designs load/build. Core
compilation and editor C syntax checks pass; a native SDL GUI build was not
available in the validation environment.

## References

- ST AN2867, quartz equivalent circuit and Pierce oscillator design:
  https://www.st.com/resource/en/application_note/an2867-guidelines-for-oscillator-design-on-stm8afals-and-stm32-mcusmpus-stmicroelectronics.pdf
- Microchip MCP7940N DS20005010F, crystal interface, pin capacitance and MFP:
  https://ww1.microchip.com/downloads/en/DeviceDoc/20005010F.pdf
- Abracon ABS07-120 manufacturer datasheet (distributor-hosted copy), typical
  motional parameters; check the current datasheet for your ordering code:
  https://uploadcdn.oneyac.com/attachments/files/brand_pdf/abracon/E9/06/0900766b8161ae20.pdf

For inverter-based oscillators, NOT now has an optional analogue/unbuffered
mode. See [unbuffered-inverter.md](unbuffered-inverter.md) and the separate
`examples/crystal-unbuffered.lg` demonstration.
