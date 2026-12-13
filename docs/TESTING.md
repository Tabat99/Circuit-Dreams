# Reproducible automated tests

## One-command offline run (native Linux)

From the project directory:

```sh
python3 tests/run_tests.py
```

Requires Python 3.8+ and a C99 compiler with GNU-compatible command-line options
(GCC or Clang). No CMake, display, audio hardware, installed SDL, Python packages
or network access is required. The bundled SDL archive supplies headers only.
Run from a complete project with the previous patches applied; this patch ZIP
contains only changed/new files.

Each invocation generates its own audio header from the supplied VGM files,
extracts the bundled SDL headers, compiles every required source from scratch,
and runs in a private directory beneath `build-tests`. No prebuilt objects or
binaries are reused. Tests do not touch real settings, designs or user recovery
folders. Fixed input patterns and explicit numeric tolerances avoid dependence
on wall-clock timing, screen resolution or listening hardware. Recovery timestamps
are not compared to fixed clock values.

A successful run prints PASS and exits 0. Any build or test failure exits nonzero
and retains the work directory, commands and complete compiler/test output in
`commands.log`. Successful temporary runs are deleted automatically. The empty
`build-tests` parent may remain.

```sh
python3 tests/run_tests.py --verbose --keep-workdir
python3 tests/run_tests.py --compiler clang
python3 tests/run_tests.py --build-dir /path/to/test-builds
```

`CC` selects the compiler if `--compiler` is absent; `CFLAGS` adds compiler flags.
Assertions remain enabled even if CFLAGS contains `-DNDEBUG`. Do not use fast-math
flags when checking analogue numerical behaviour. Independent invocations use
separate work directories, so they can run concurrently. In CI, use the same
command in a native Linux job and treat its exit status as the result.

## Coverage

| Suite | Checked behaviour |
|---|---|
| Simulator | All three-input AND/OR/XOR/NAND/NOR/XNOR combinations and NOT; all 512 adder combinations; all 64 decoder address/enable combinations; buffer drive versus high impedance. |
| Timing and state | 10ns rise / 20ns fall inverter boundaries, rejection of a shorter input pulse, D flip-flop capture on rising edges and holding between edges. |
| Analogue | A 1k/2k voltage divider at 5V (10/3V, tolerance 10uV); a 1k/1uF RC charge after 1ms (1-exp(-1) V, tolerance 10mV). |
| Memory | Boundary-safe imports, rejected overruns without changing existing bytes, reset/seed persistence across eight memory families, and full-capacity save/reload byte comparisons for all seven parallel memories, including 512KiB SRAM. |
| Storage | Load/save/reload of all 31 guided templates, 12 older guided designs and the mixed bus/analyser example; title, types, positions, values, notes, designators and wire topology/geometry; malformed input leaves the original document unchanged. |
| Audio files | All four supplied VGM demos parse; truncated headers and damaged signatures are rejected. |
| Recovery | Timer/empty-new-design behaviour, disk pause/resume and checks on clean designs, settings migration/preservation, custom-folder discovery, locks, recovery choices, failed writes, corrupt-file retention and EEPROM persistence. |
| Buses/analyser | Named-bus isolation and aliases, range/rename validation, connector movement, save/load, missing/X/Z states, solver-event capture, triggers, overflow, and headless placement/drag/drop handlers. |
| Menus | Exact toolbar order, alignment and non-overlap at several window widths, menu actions, submenu selection, separators and keyboard/mouse navigation. |
| CLI | Input switches and timed AND simulation, invalid tick and missing-file exit codes. |
| Editor | Full editor translation-unit syntax check against the bundled SDL headers. |

These are regression tests with known expected outcomes, not a claim of complete
coverage or manufacturer-model accuracy. Memory import tests do not substitute
for exhaustive bus programming/timing tests. Recovery/menu tests simulate dialogs
and drawing; they do not verify native desktop rendering, folder browser behaviour
or Windows-specific disk/locking code.

## CMake / CTest

With CMake and the normal build dependencies installed:

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

For a build that does not require SDL libraries or the visual editor:

```sh
cmake -S . -B build-headless -DCD_BUILD_EDITOR=OFF -DBUILD_TESTING=ON
cmake --build build-headless
ctest --test-dir build-headless --output-on-failure
```

The headless CMake configuration includes simulator, storage and CLI tests.
Native Linux editor builds additionally include the mocked recovery, menu and
bus UI suites. The headless configuration also runs the bus/analyser model tests. Windows/macOS test configuration is provided for simulator/storage/CLI;
it has not been executed in the development environment. Cross-compiling does
not attempt to run native tests. Disable test targets with `-DBUILD_TESTING=OFF`.
Do not run multiple CTest processes against the same build tree simultaneously;
use separate build directories instead.

The offline runner was executed successfully in the development environment.
CMake/CTest could not be executed there because CMake was unavailable.

## Adding a regression

Add a small deterministic case to the relevant C suite and check a concrete
expected result, including a boundary or invalid input when relevant. Keep
fixtures in the run's private directory. Avoid relying on developer-local files,
installed configuration, sleeps, audio playback or GUI screenshots. A failing
CHECK/assertion reports its source location; simulator and storage checks also
name the active case. Add new test binaries to both run_tests.py and CMake when
they need to be available through both workflows.

## CLI and release build limits

The CLI defaults to a budget of one million simulation substeps. Use
`--max-steps N` to adjust the budget or `--max-steps 0` for explicitly unlimited
runs. The library stream reader accepts up to 512 MiB to accommodate designs
with many full memory images. The editor retains its 64 MiB snapshot limit.

AppImage packaging defaults to appimagetool 1.9.1 and the Type 2 runtime
20251108. The script verifies downloaded and cached assets against pinned
SHA-256 digests for x86_64 and aarch64. To override a download URL, supply
its trusted digest in `APPIMAGETOOL_SHA256` or `APPIMAGE_RUNTIME_SHA256`.
You can also set `APPIMAGETOOL` and `APPIMAGE_RUNTIME` to trusted local artifacts.
