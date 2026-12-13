#!/usr/bin/env python3
"""Offline, isolated Linux regression runner. Needs Python 3 and a C99 compiler."""
import argparse
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile
import zipfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default=os.environ.get("CC", "cc"))
    parser.add_argument("--build-dir", type=Path)
    parser.add_argument("--keep-workdir", action="store_true")
    parser.add_argument("--verbose", action="store_true")
    args = parser.parse_args()
    if not sys.platform.startswith("linux"):
        parser.error("This all-suite runner requires native Linux; use CMake/CTest for portable simulator/storage tests.")
    root = Path(__file__).resolve().parents[1]
    compiler = shlex.split(args.compiler)
    if not compiler or not shutil.which(compiler[0]):
        parser.error("C compiler not found; install GCC/Clang or set --compiler / CC.")
    build = (args.build_dir or root / "build-tests").resolve()
    build.mkdir(parents=True, exist_ok=True)
    work = Path(tempfile.mkdtemp(prefix="run-", dir=build))
    log = open(work / "commands.log", "w", encoding="utf-8")

    def run(command, expected=0, show_output=True, expected_error=None):
        log.write(shlex.join(map(str, command)) + "\n")
        log.flush()
        result = subprocess.run(list(map(str, command)), cwd=work, capture_output=True, text=True)
        log.write(result.stdout + result.stderr)
        log.flush()
        if args.verbose or result.returncode != expected:
            print(result.stdout + result.stderr, end="")
        elif result.stdout and show_output:
            print(result.stdout, end="")
        if result.returncode != expected:
            raise RuntimeError(f"Command failed (expected {expected}, got {result.returncode}): {shlex.join(map(str, command))}")

        if expected_error and expected_error not in result.stderr:
            raise RuntimeError(f"Expected diagnostic: {expected_error}")
        return result.stdout

    success = False
    try:
        print("Building fresh, offline test executables...")
        generated = work / "generated"
        generated.mkdir()
        names = ["channel-test", "simple-melody", "sound-effects", "three-part-demo"]
        chunks, sizes = [], []
        for i, name in enumerate(names):
            data = (root / "audio-examples" / (name + ".vgm")).read_bytes()
            if not 64 <= len(data) <= 65536:
                raise RuntimeError(f"Invalid bundled audio demo size: {name}")
            chunks.append(f"static const unsigned char av_demo_{i}[]={{" + ",".join(map(str, data)) + "};")
            sizes.append(str(len(data)))
        chunks += [
            "static const unsigned char *const av_demo_bytes[]={av_demo_0,av_demo_1,av_demo_2,av_demo_3};",
            "static const size_t av_demo_sizes[]={" + ",".join(sizes) + "};",
            'static const char *const av_demo_names[]={"Channel test","Simple melody","Sound effects","Three-part demo"};',
        ]
        (generated / "audio_demos.h").write_text("\n".join(chunks) + "\n", encoding="ascii")
        archive = root / "sdl3" / "SDL3-3.4.16.zip"
        prefix = "SDL3-3.4.16/include/"
        with zipfile.ZipFile(archive) as bundled:
            for entry in bundled.infolist():
                if not entry.filename.startswith(prefix) or entry.is_dir():
                    continue
                relative = Path(entry.filename[len(prefix):])
                if relative.is_absolute() or ".." in relative.parts:
                    raise RuntimeError("Unsafe path in bundled SDL headers")
                target = work / "sdl-headers" / relative
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(bundled.read(entry))
        flags = ["-std=c99", "-O1", "-g", "-Wall", "-Wextra", "-Wpedantic"]
        flags += shlex.split(os.environ.get("CFLAGS", ""))
        flags += ["-UNDEBUG", "-I", root / "include", "-I", root / "editor", "-I", generated, "-I", work / "sdl-headers"]
        objects = []
        for source in ["src/circuit_dreams.c", "editor/document.c", "editor/defaults.c", "editor/designators.c", "editor/geometry.c"]:
            obj = work / (Path(source).stem + ".o")
            run(compiler + flags + ["-c", root / source, "-o", obj])
            objects.append(obj)
        simulator = work / "simulator-test"
        storage = work / "storage-test"
        recovery = work / "recovery-test"
        menus = work / "menu-test"
        cli = work / "circuit-dreams"
        bus_test = work / "bus-analyser-test"
        bus_ui_test = work / "bus-ui-test"
        run(compiler + flags + [root / "tests/simulator_test.c", objects[0], "-lm", "-o", simulator])
        run(compiler + flags + ["-DCD_TEST_WRAP_TMPFILE", root / "tests/storage_test.c", root / "tests/test_support.c"] + objects + ["-Wl,--wrap=tmpfile", "-lm", "-o", storage])
        run(compiler + flags + ["-ffunction-sections", "-fdata-sections", root / "tests/recovery_test.c"] + objects + ["-Wl,--gc-sections", "-Wl,--wrap=tmpfile", "-lm", "-o", recovery])
        run(compiler + flags + ["-DCD_TEST_WRAP_TMPFILE", root / "tests/bus_analyser_test.c", root / "tests/test_support.c"] + objects + ["-Wl,--wrap=tmpfile", "-lm", "-o", bus_test])
        run(compiler + flags + [root / "tests/bus_ui_test.c"] + objects + ["-lm", "-o", bus_ui_test])
        run(compiler + flags + [root / "tests/menu_test.c", "-lm", "-o", menus])
        run(compiler + flags + [root / "src/main.c", objects[0], "-lm", "-o", cli])
        # Compile the complete editor without requiring SDL libraries or a display.
        run(compiler + flags + ['-DCD_APP_VERSION="test"', "-fsyntax-only", root / "editor/main.c"])
        guides = sorted((root / "guided-templates").glob("*.lg")) + sorted((root / "examples/guided").glob("*.lg"))
        if len(guides) < 31:
            raise RuntimeError("Guided examples are missing")
        # The mixed bus/discrete example uses the same storage/roundtrip checks.
        guides.append(root / "examples/bus-logic-analyser.lg")
        storage_data, recovery_data = work / "storage-data", work / "recovery-data"
        storage_data.mkdir()
        recovery_data.mkdir()
        run([simulator])
        run([storage, storage_data] + guides)
        run([recovery, recovery_data])
        run([menus])
        run([bus_test, storage_data])
        run([bus_ui_test])
        design = root / "examples/and.lg"
        result = run([cli, design, "--set", "2=1", "--set", "3=1", "--seconds", "0.001", "--tick", "0.0001"], show_output=False)
        if "4: 0=1" not in result.splitlines():
            raise RuntimeError("CLI failed to simulate both AND inputs HIGH")
        result = run([cli, design, "--set", "2=1", "--seconds", "0.001"], show_output=False)
        if "4: 0=0" not in result.splitlines():
            raise RuntimeError("CLI failed to simulate one AND input LOW")
        run([cli, design, "--tick", "0"], expected=2, show_output=False)
        run([cli, design, "--seconds", "0.1", "--max-steps", "1"],
            expected=1, show_output=False, expected_error="Simulation work limit reached")
        run([cli, work / "missing.lg"], expected=1, show_output=False)
        print("CLI tests passed: inputs, timed run, invalid tick, missing file")
        print("PASS: simulator, storage, recovery, menus, buses/analyser, CLI, and editor syntax check")
        success = True
    except (OSError, RuntimeError, zipfile.BadZipFile) as error:
        print(f"FAIL: {error}", file=sys.stderr)
        return 1
    finally:
        log.close()
        if args.keep_workdir or not success:
            print(f"Build and command log retained: {work}")
        else:
            shutil.rmtree(work)
    return 0


if __name__ == "__main__":
    sys.exit(main())
