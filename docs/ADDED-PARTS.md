# Added logic, comparator and parallel-memory parts

This patch targets CircuitDreamsVV. Existing component IDs and existing designs are preserved. Rebuild the whole application after replacing the included files: the internal logic-model structure has gained separate LOW/HIGH output-disable timing.

## Where to find the parts

Under LOGIC:

- **BUFFERS / LINE DRIVERS**: 74LS244, 74LS240, 74LS541/74HCT541, DM81LS95A, 245 and 75159.
- **LATCHES**: 74LS259B.
- **ARITHMETIC**: 74LS283.
- **ENCODERS/DECODERS**: 139. Choose **SN74LS139A** in Properties for LS timing; the existing HCT choice is retained.
- **COMPARATORS**: LM319.
- **MEMORY**: all seven parallel-memory devices, alongside the existing I2C devices.

The existing 245 entry gains an **SN74LS245** model in Properties. Both bus directions are supported. Use Properties to choose LS versus HC timing. The 541 entry includes separate LS and HCT snapshots.

Two corrections to the requested names:

- **74LS244 is non-inverting**. The added **74LS240** supplies the inverted function.
- **DM81LS95A is not pin-compatible with 74LS541/74HCT541**. It has the same common-enable buffering function, but its inputs/outputs alternate around the package. They have separate entries with their actual physical pin numbers. The 95 model uses the published DM81LS95A specification.

New fixed-function parts start with their named timing model, even if external configuration files are absent. Their factory timing is also recorded in `config/defaults_logic.txt` where appropriate. Existing generic gates are unchanged.

## Logic timing and electrical scope

Propagation delays use the simulator's existing inertial event scheduler. Enable paths and output-disable paths are separate from data paths. LOW-to-high-Z and HIGH-to-high-Z delays are preserved independently. Unknown and floating inputs remain uncertain; a numerical solver reference is not treated as a real LOW on the new devices.

Representative working delays in ns:

| Device | Data/output rise / fall | Enable to HIGH / LOW | Disable from HIGH / LOW |
|---|---:|---:|---:|
| SN74LS139A | 18 / 25 (conservative longer select path); enable 16 / 21 | outputs are active LOW, not tri-state | n/a |
| SN74LS245 | 8 / 8 | 25 / 27 | 15 / 15 |
| SN74LS244 | 12 / 12 | 15 / 20 | 15 / 10 |
| SN74LS240 | 9 / 12 | 15 / 20 | 15 / 10 |
| SN74LS541 | 9 / 10 | 20 / 25 | 18 / 10 |
| SN74HCT541 | 13 / 13 | 21 / 21 | 19 / 19 |
| DM81LS95A | 16 / 28 | 25 / 30 | 20 / 27 |
| SN75159 | 16 / 11 | 7 / 14 | 10 / 17 |

LS figures use the datasheets' nominal 5V test conditions. LS240/244/245/541 use 45pF data/enable loads and 5pF disable loads, with 667-ohm test resistors. HCT541 uses the conservative 4.5V/50pF table. DM81LS95A working delays are the published maxima at 50pF (disable at 5pF): its table does not provide typical values. SN75159 uses the 30pF loaded-output table. Published maxima are retained in model snapshots where applicable; a maximum is not a guarantee for arbitrary loading.

SN74LS259B models all four modes: addressable latch, memory, demultiplexer and clear. It checks 20ns data setup, 17ns address setup before /G rises, 17ns /G LOW pulse and 10ns /CLR LOW pulse. Its address, data, gate and clear paths are distinct (TI's 15pF/2k test conditions).

SN74LS283 sums A1..A4 and B1..B4 plus C0. A1/B1 are weight 1. C4 is the fifth result bit. Sum paths use 15ns (C0 rise 16ns); carry paths use 11ns rise, 12ns data fall and 11ns C0 fall. Carry maxima are 17ns except C0 falling-to-carry at 22ns; sum maxima are 24ns. Unknown inputs are resolved conservatively by possible outcomes.

The SN75159 is a **dual differential line driver**, not a receiver: with EN HIGH, Y = A AND B and Z is its complement; EN LOW releases both outputs in that channel. This is a timed logical driver model, not an RS-422 cable/termination simulation.

As with existing logic parts, driven outputs use ideal contacts to the actual connected supply/return. Datasheet current limits, VOH/VOL droop, slew and transmission-line effects are not a transistor-level simulation.

## LM319

The dual comparator exposes all functional connections explicitly:

| Function | Physical DIP pin |
|---|---:|
| Comparator 1 + / - | 4 / 5 |
| Comparator 1 output / collector return | 12 / 3 |
| Comparator 2 + / - | 9 / 10 |
| Comparator 2 output / collector return | 7 / 8 |
| V+ / V- | 11 / 6 |

Use the DIP connection drawing in the TI datasheet; its tabulated package-number columns contain an inconsistency. NC pins 1, 2, 13 and 14 are omitted.

Each output sinks to its **own** collector-return connection when IN+ < IN-. Otherwise it releases: an external pull-up is required. It compares analogue voltages, rather than converting the inputs into digital LOW/HIGH first. Equal inputs are uncertain. The nominal model has zero offset; offset tolerance, bias current, output saturation and sink-current limiting are not simulated.

The model checks the published common-mode endpoints (1..3V on a 0/5V supply, -12..+12V on +/-15V), interpolating between those endpoints. It also rejects operation outside the supply/common-mode/differential-input bounds. Both collector returns and both supply connections must be wired.

**Timing limitation:** TI specifies **80ns typical at +/-15V**, for a 100mV input step with 5mV overdrive. It does not provide a guaranteed maximum or a universal 5V delay. This patch uses a clearly approximate 200ns working response at 5V, interpolating to 80ns at a 30V total supply. Real response also depends on overdrive and output loading. This is a behavioural comparator, not a precision analogue timing/SPICE model. Properties and the function panel identify the estimate.

## Attaching ROM and RAM images

Open a parallel memory's Properties and choose **Import binary...**. Files are raw bytes in increasing address order, starting at address 00000. `.bin` and `.rom` are accepted, including raw `.bin` SRAM images. The bytes are embedded in the `.lg` design, so the original file is not needed when reopening or sharing it. Oversized, empty and truncated embedded images are rejected. Short files have FF padding; on SRAM, bytes beyond the attached image remain unknown.

The viewer has a hex jump field, page navigation and bank navigation. It uses each part's real capacity. Unknown bytes display `??`. **Export binary...** exports live contents; export is refused if unknown bits cannot be represented faithfully in a binary file. Imports update the stored image; they do not emulate high-voltage EPROM programming.

| Part | Organisation | Address bits | Address / CE access | OE access | Output disable |
|---|---:|---:|---:|---:|---:|
| NCR23128-25 (default 23128 model) | 16K x 8 | 14 | 250ns address; 120ns selects | n/a | 120ns |
| AT27C256R-70PU | 32K x 8 | 15 | 70ns | 30ns | 25ns |
| AT27C512R-70PU | 64K x 8 | 16 | 70ns | 30ns | 25ns |
| AT28C64B-15SU | 8K x 8 | 13 | 150ns | 70ns | 50ns |
| AS6C62256-55PCN | 32K x 8 | 15 | 55ns | 30ns | 20ns |
| AS6C4008-55PIN | 512K x 8 | 19 | 55ns | 30ns | 20ns |
| AS6C1008-55PCN | 128K x 8 | 17 | 55ns | 30ns | 20ns |

Memory access maxima are used as conservative working delays because typicals are not supplied for these speed grades. Address and enable deadlines overlap; their delays are not simply added together. Output values are held during access latency; detailed undefined bus waveforms inside that interval are not simulated.

23128 is a family of mask-programmed ROMs, not one universal chip-select polarity. The supplied model is the NCR23128-25 with three AND-qualified selects (pins 20, 22, 27). Click each CS polarity in Properties to set active HIGH/LOW for the image/design. This setting is saved. The optional internal OR-select mask variant is not implemented.

AT27C256R and AT27C512R implement **normal read mode**. AT27C256R exposes VPP (pin 1); connect it to VCC for reading. VPP must be close to VCC, not merely a logical HIGH. AT27C512R exposes its combined /OE-VPP pin. High-voltage programming algorithms and electronic identification modes are not implemented; use file import for the programmed image.

AT28C64B is an **EEPROM**, not an EPROM. It models timed writes, a 64-byte page buffer, 150us inter-byte load timeout, data polling/toggle polling and a conservative 10ms completion time from the last accepted byte. Address is latched at write start; data at write end. It checks 100ns write pulse, 50ns data setup, 50ns address hold after write starts, and 50ns HIGH time between write pulses. Unknown programming addresses/data or invalid write timing stop the simulation. Software data-protection enable/disable sequences are supported; protection and completed contents persist in the design. Programming interrupted by power loss leaves affected bytes uncertain; uncertain bytes cannot be exported faithfully. Uncertain interrupted EEPROM programming is not a persistent physical-cell damage model.

The SRAMs support /CE, /OE and /WE, a real bidirectional 8-bit bus and timed writes. The AS6C1008 also exposes its active-HIGH **CE2** on pin 30. Write termination checks include 45ns write pulse, 50ns address/chip-enable setup and 25ns data setup, with a 55ns minimum repeat write cycle. Unknown data bits remain unknown. The AS6C1008 uses its supply-dependent 0.7 x VCC HIGH threshold; AS6C4008 uses the specified 5V/lower-voltage thresholds.

**SRAM is volatile.** Its attached binary is a startup seed, separate from runtime writes. Reset restores the seed; saving a design does not silently turn runtime SRAM contents into nonvolatile storage. Export live SRAM if you want to keep them. Power loss invalidates volatile contents; reduced-voltage battery-backup retention is not modelled.

## Sources

Original manufacturer datasheets were used, including manufacturer documents mirrored by distributors for obsolete parts:

- TI SN74LS139A: https://www.ti.com/lit/ds/symlink/sn74ls139a.pdf
- TI SN74LS245: https://www.ti.com/lit/ds/symlink/sn74ls245.pdf
- TI SN74LS240/244: https://www.ti.com/lit/ds/symlink/sn74ls244.pdf
- TI SN74LS541: https://www.ti.com/lit/ds/symlink/sn74ls541.pdf
- TI SN74HCT541: https://www.ti.com/lit/ds/symlink/sn74hct541.pdf
- Fairchild DM81LS95A, DS006435, May 1999: https://media.digikey.com/pdf/Data%20Sheets/Fairchild%20PDFs/DM81LS95A-97A.pdf
- TI SN74LS259B: https://www.ti.com/lit/ds/symlink/sn74ls259b.pdf
- TI SN74LS283: https://www.ti.com/lit/ds/symlink/sn74ls283.pdf
- TI SN75159: https://www.ti.com/lit/ds/slls088b/slls088b.pdf
- TI LM319-N, SNOSBJ2B: https://www.ti.com/lit/ds/symlink/lm319-n.pdf
- NCR 1985 data book, 23128 pages 41-43: https://bitsavers.trailing-edge.com/components/ncr_symbios/1985_NCR_Microlectronics_Data_Book.pdf
- Microchip AT27C256R: https://ww1.microchip.com/downloads/en/DeviceDoc/doc0014.pdf
- Microchip AT27C512R: https://ww1.microchip.com/downloads/en/DeviceDoc/doc0015.pdf
- Microchip AT28C64B, 0270L: https://ww1.microchip.com/downloads/en/DeviceDoc/doc0270.pdf
- Alliance AS6C62256 (manufacturer PDF mirror): https://www.triopak.fi/files/product/Alliance/AS6C62256-55PCN.pdf
- Alliance AS6C1008, March 2023: https://www.alliancememory.com/wp-content/uploads/AS6C1008_Mar_2023V1.2.pdf
- Alliance AS6C4008, August 2009: https://www.alliancememory.com/wp-content/uploads/AS6C4008.pdf

## Validation performed

- Core and editor translation units compile/syntax-check with C99.
- All 512 adder combinations; all 64 decoder combinations; both transceiver directions across 512 patterns.
- Buffer data/inversion and tri-state controls; independent differential-driver channels; latch clear/set/hold and short-pulse rejection.
- Explicit 15ns buffer-disable and 70ns EPROM address-access boundaries.
- Reads across every memory family, SRAM timed writes and volatile reset.
- EEPROM delayed byte/page programming, polling, bus-command data-protection enable/disable and protection persistence.
- Full-capacity image import, embedding, save/reload and cloning for all seven memories, including the 512 KiB device; oversized/truncated image rejection.
- LM319 analogue comparison with two independently pulled-up collector outputs.
- All 31 existing guided templates load and build for inspection.

The desktop GUI was syntax-checked, not launched in this environment. Internal validation harnesses and binaries are not included in this patch.
