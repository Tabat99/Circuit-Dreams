#!/usr/bin/env bash
# Build the editor from any working directory. Run without sudo.
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
build="${CD_BUILD_DIR:-$root/build-editor}"
cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release
# Patch archives can carry source timestamps older than existing object files.
# Refresh our application translation units so changed public structs and
# included headers cannot leave stale objects. Keep the larger SDL build intact.
for source in "$root"/src/*.c "$root"/editor/*.c; do
    touch "$source"
done
cmake --build "$build" --config Release --target circuit-dreams-editor --parallel "${JOBS:-2}"
