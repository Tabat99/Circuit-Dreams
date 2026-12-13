# Audio devices and original examples

The amplifier set includes LM358, MCP6002, LM324 and classic TL072 sections, LM386N-1, SN76489AN,
PSG PLAYER, AUDIO OUTPUT and SPEAKER. IDs are appended to preserve existing LG1 files.
The previous manual scope-scale settings remain supported. POWER/GROUND MARKER
cards now match POWER/GROUND in size and retain one pin and their rail settings.

## Try the examples

Open HELP > Guided examples > SN76489AN sound player and LM386 amplifier (#30).
Run starts the original channel test. Double-click PSG PLAYER to select a demo,
Play, Stop, Loop, or change Start on Run. Selecting a different file resets the
circuit, as other model changes do. Play powers and runs the circuit. Stop
sends four volume-mute writes over the actual bus; if simulation is paused,
those writes complete when simulation resumes. Pause immediately silences the
computer's audio output without resetting chip/capacitor state.

The four original, CC0 demos are channel-test.vgm, simple-melody.vgm,
sound-effects.vgm and three-part-demo.vgm in audio-examples/. They are also
embedded in the binary so installed copies need no external demo paths.
The original compositions are deliberately short and contain no third-party
recordings. Load VGM embeds the validated bytes in the .lg file on Save.
Undo/clipboard copies share immutable imported data; unused files are collected.

Open #31 for LM358/MCP6002 voltage followers. Change the potentiometer and compare
input and output. LM358's input common-mode limit differs from MCP6002's.

## Wiring and supply

PSG PLAYER drives D0..D7, /CE, /WE and CLK. Wire its READY input to the sound
chip's READY output. Data is set up before /WE goes LOW and held until READY
returns HIGH after 32 clock cycles. The player never calls the chip's register
writer. Missing CLK or READY prevents the transfer from completing. Player CLK
uses the file's master-clock frequency and runs while the player is powered,
even after Stop. A separately wired OSCILLATOR can clock SN76489AN instead. Other wired clock waveforms are counted on their
actual rising edges; they are not compressed.
When an oscillator net has only PSG clock consumers, complete groups of master
clock cycles are evaluated together; attaching a normal observer disables this
compression. Scope resolution still limits which high-frequency clock edges it
can display. No analogue solve is required for every 4MHz tick in the demo.

SN76489AN physical pins: D0=3 D1=2 D2=1 D3=15 D4=13 D5=12 D6=11 D7=10,
READY=4 /WE=5 /CE=6 AUDIO=7 CLK=14 VCC=16 GND=8. NC pin 9 is not displayed.
The model has three 10-bit tone divisors, four 2dB attenuation controls (15=mute),
periodic or white noise, a 15-bit LFSR with feedback mask 0003 and seed 4000.
Tone zero is treated as a divisor of 1024. Noise may follow tone channel 2.
Supply must be 4.5..5.5V and a valid wired clock must be at most 4MHz.
Its audio buffer is approximate: 1V DC bias, up to 0.2V per channel and 1k output
resistance. Analogue output transfer and 25mA quiescent draw are behavioural
approximations, not a transistor-level TI output model.

The LM386 demo AC-couples this output through 1uF and a 10K pot (initially 20% of
the incoming signal) into IN+. IN- is grounded. GAIN pins 1/8 remain open for
gain 20. An internal 1350-ohm feedback branch can be bypassed by an external
capacitor for AC gain towards 200; series resistance affects that gain through
the actual feedback network. BYPASS pin 7 has 10uF to ground. OUT rests near
half the supply, so a 220uF capacitor feeds the 8-ohm audio load. A 100nF supply
capacitor is present. Positive terminals of polar capacitors face positive DC.

All amplifier types have normal named-rail properties. Use wired supply
pins in their properties exposes V+/V- (or VS/GND) for explicit wiring, including
split supplies on the op-amps. Never apply an LM386N-4's higher voltage rating
to the N-1: N-1's operating range is 4..12V, with ground-referenced +/-0.4V inputs.

## Analogue model limits

The op-amps use a dominant pole, 100000 open-loop gain, supply limits,
input common-mode checks, output swing limits, slew limits and current limiting.
Representative LM358 settings: 3..30V, 0.7MHz GBW, 0.3V/us, 30mA, output
headroom 1.5V from V+ and 5mV from V-. MCP6002: 1.8..6V, 1MHz GBW,
0.6V/us, 23mA, 25mV output headroom. These load/headroom limits are approximations,
not guaranteed limits at all supply/load/temperature conditions. Outputs are
unknown/high impedance outside the supported supply/input range.

LM386 uses an explicit feedback/bypass network, approximate gain-20 bandwidth
of 300kHz, 0.5-ohm output slope and 0.3A current limit. Its 4mA quiescent draw
and output load currents are taken from its supply. Noise, offset, heating,
thermal protection, precise distortion, detailed input bias, supply rejection,
phase reversal and parasitic/capacitive-load stability are not modelled.
A successful simulated circuit is not a prediction of those behaviours.

AUDIO OUTPUT is an 8-ohm resistive load and a differential voltage monitor,
not a mechanical loudspeaker model. Listening volume and mute do not change
that load. The monitor averages the accepted waveform over 48kHz bins, removes
DC, mixes mono and applies a soft limiter. It is for listening, not precision
spectrum/distortion analysis. Electrical scope readings are unchanged by the
listening processing. Audio follows simulated time: a circuit that cannot run
at real time can produce playback gaps. Excess queued audio is dropped to avoid
playing stale sound after pause/reset. Missing audio hardware does not stop
simulation. Start with a low listening volume.

## Supported file subset and bounds

Uncompressed VGM 1.10..1.71; one mono TI SN76489AN, 15-bit noise and feedback 0003;
master clock <=4MHz; writes 50 dd; waits 61 nn nn, 62, 63, 70..7F; end 66.
Maximum 65536 bytes, 16384 writes, one-hour logged duration. Optional loop offsets
must point at command boundaries and have positive loop duration. The player
honours bus time even for writes logged at the same instant. VGZ, WAV/MP3, PCM,
data blocks, stereo writes, dual chips and other sound-chip commands are rejected.
Imported bytes are stored as bounded vgm-size/vgm-data records in the design.
The API/CLI and editor use the same validator. Invalid imports are transactional.

## References

- https://www.ti.com/lit/ds/symlink/lm358.pdf
- https://ww1.microchip.com/downloads/aemDocuments/documents/MSLD/ProductDocuments/DataSheets/MCP6001-1R-1U-2-4-1-MHz-Low-Power-Op-Amp-DS20001733L.pdf
- https://www.ti.com/lit/ds/symlink/lm386.pdf
- https://map.grauw.nl/resources/sound/texas_instruments_sn76489an.pdf
- https://github.com/vgmrips/vgmplay-legacy/blob/master/VGMPlay/vgmspec171.txt

## Individual op-amp sections

Place ICs > OP-AMPS > OP-AMP, then double-click to select LM358, MCP6002,
LM324 or TL072. The triangle has + and - inputs and one output, with its own
IC designator. Supply rails are assigned in Properties. Use wired supply pins
exposes V+ above and V- below the triangle for explicit or split supplies.
The selected model is stored in the LG1 node token and survives save/load,
copy/paste and undo. Switching model preserves connections and resets simulation;
check the selected supply and signal range afterwards.

Each new triangle is one section of a dual/quad part; the editor does not group
sections into physical packages. Pin labels are functional, not package pin
numbers. Existing LM358/MCP6002 dual blocks retain their type, both sections,
shared supplies and pin numbering. They are no longer offered for new placement.
LM386 stays separate, including GAIN/BYPASS pins and its output coupling needs.

Representative room-temperature model values (not guaranteed specifications):

| Model | Supply V | GBW MHz | Slew V/us | Input range | Output range | Current limit mA | Quiescent mA/section |
|---|---:|---:|---:|---|---|---:|---:|
| LM358 | 3..30 | 0.7 | 0.3 | V- to V+ - 1.5 | V- + .005 to V+ - 1.5 | 30 | .350 |
| MCP6002 | 1.8..6 | 1 | .6 | V- - .3 to V+ + .3 | V- + .025 to V+ - .025 | 23 | .100 |
| LM324 | 3..30 | 1.2 | .5 | V- to V+ - 1.5 | V- + .005 to V+ - 2 | 40 | .175 |
| TL072 | 7..30 | 3 | 13 | V- + 3 to V+ | V- + 1.5 to V+ - 1.5 | 10 | 1.400 |

All use 100000 open-loop gain and 10-ohm output slope with the existing
behavioural dominant-pole solver. Supply current is charged per represented
section. Headroom/current figures are simplified typical values; they do not
model the full load- and temperature-dependent curves. TL072 means the classic
TI TL072, not the faster/wider-supply TL072H. It needs a suitable higher or split
supply for signals near zero. Unsupported input/supply conditions release the
output as unknown; these models do not predict phase reversal or damage.

Additional primary references:
- https://www.ti.com/product/LM324
- https://www.ti.com/lit/ds/symlink/lm324.pdf
- https://www.ti.com/product/TL072
- https://www.ti.com/lit/ds/symlink/tl072.pdf

## Audible 8-ohm, 0.5W speaker

ICs > AUDIO contains SPEAKER, SN76489AN and PSG PLAYER. SPEAKER is a new,
appended component ID; existing AUDIO OUTPUT nodes and their settings remain
unchanged and available under MEASUREMENTS. Guided example 30 now uses SPEAKER.
The speaker symbol exposes two left-hand terminals: + (input 0), - (input 1).
It needs no assigned supply rails. Use the LM386 output coupling capacitor.

The actual differential terminal waveform feeds the existing 48kHz playback
monitor. No file connection is required: AC sources, oscillators, amplifiers
and other circuits can produce the signal. Mute and volume affect listening
only. Power stays electrical: p(t) = (V+ - V-)^2 / 8 ohms, including DC.
The display uses a 100ms exponential smoothing time constant, integrating the
previous accepted sample-and-hold power over elapsed simulated time. Newton
retries and UI frame rates do not affect it. Rating is 0.5W; an amber OVER/
OVERLOAD warning enters above 0.505W and clears below 0.495W. These small bands
avoid threshold flicker. 2V RMS across an ideal 8-ohm load corresponds to 0.5W.

The warning does not clamp the amplifier or stop playback. There is no damage,
cone excursion, coil inductance or acoustic response simulation. The source
and circuit determine actual delivered power; the rating is not a power source.
DC is included in electrical power but removed by the listening high-pass;
constant DC can cause a startup click, not a continuous tone. Undriven/unknown
or unpowered terminals are silent and have no valid power indication. A solved
isolated AC, battery or transformer circuit can drive the differential speaker
without adding GROUND merely for playback. Reset
clears power history. Paused simulation preserves it and silences playback.

The public cd_speaker_status() API reports smoothed watts and warning state;
legacy AUDIO OUTPUT has no new rating imposed on it. Save/load uses the SPEAKER
node token plus existing audio-config settings; instantaneous power is runtime
state, not saved in the design. Computer audio remains a softened monitor of
simulated time; it is not a calibrated sound-pressure measurement.
