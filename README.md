# Circuit Dreams

Circuit Dreams is a desktop schematic editor and mixed-signal simulator for experimenting with electronics. Build a circuit, apply power, and watch signals change as you adjust inputs. The built-in guide and worked examples introduce wiring, logic, analogue components, and measurement.

<a href="CircuitDreams01.png"><img src="CircuitDreams01.png" alt="Main Circuit Dreams window" width="760"></a>


## What you can do

- Draw schematics with power rails, named nets, multi-bit buses, and annotations. Save designs as `.lg` files.
- Simulate logic gates, flip-flops, counters, and memory alongside resistors, capacitors, transistors, op-amps, and 555 timers.
- Inspect signals with meters, oscilloscopes, and an eight-channel logic analyser. Use **Check** to look for wiring and configuration issues.
- Try I²C EEPROM and real-time clock examples, or play the included SN76489AN audio demos.
- Reopen designs from **File → Recent Files**, or use automatic recovery to restore unsaved work.

## Get started

1. Launch **Circuit Dreams** and open **Help → Guided examples**.
2. Choose a circuit and read its notes. Click **Run** to apply power and start the simulation.
3. Open **Help → Guide** or press **F1** for instructions.

For a first circuit, try the [AND gate](examples/and.lg). Other examples include a [555 oscillator](examples/ne555-astable.lg), an [I²C EEPROM bus](examples/i2c-eeprom-bus.lg), and the [bus and logic analyser demo](examples/bus-logic-analyser.lg).

## Build from source

You'll need a C99 compiler and CMake 3.16 or newer. The desktop editor uses SDL3. CMake can use an installed SDL3 or build from the SDL3 source archive bundled in [`sdl3/`](sdl3/). Linux desktop builds need the development libraries for the windowing backend they use.

### Linux desktop and CLI

From the project root:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/circuit-dreams-editor
```

To build the command-line simulator and C library without the editor:

```sh
cmake -S . -B build-headless -DCD_BUILD_EDITOR=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-headless --parallel
./build-headless/circuit-dreams examples/and.lg --set 2=1 --set 3=1 --seconds 0.001
```

The last command sets both switches in the example to high, runs the circuit for 1 ms, and prints each node’s outputs.

### Installers

| Platform | Build command | Output |
| --- | --- | --- |
| Debian or Ubuntu | `bash build_Installers.sh` | Debian package and AppImage |
| Windows x64 | `.\build_Windows.ps1 -InstallDependencies` in PowerShell | Windows setup executable |

The Windows script requires MSYS2 with the UCRT64 toolchain and Inno Setup 6.3 or newer. The Linux script also accepts `--deb-only` or `--appimage-only`. Installer files are written to `installers/`. See the [testing and release notes](docs/TESTING.md) for details on AppImage downloads and CLI limits.

## Documentation and tests

- [Built-in guide source](config/help.txt) and [guided example format](docs/GUIDED_TEMPLATES.md)
- [Buses and logic analyser](docs/BUSES_AND_ANALYSER.md)
- [AC sources, transformers, and scopes](docs/AC.md)
- [Audio devices and demos](docs/AUDIO.md)
- [Automatic recovery](docs/RECOVERY.md)
- [Regression tests](docs/TESTING.md)

On Linux, run the offline regression suite with:

```sh
python3 tests/run_tests.py
```

## Licence

Original Circuit Dreams project by **mjd**. The project is licensed under the [GNU General Public License, version 3 or later](LICENSE). See [NOTICE](NOTICE) for the attribution and origin terms under GPLv3 sections 7(b) and 7(c), and for third-party notices.
