#!/usr/bin/env bash
# Called by build_Windows.ps1 inside MSYS2. Do not run from WSL/Cygwin.
set -euo pipefail
root="$1"
export PATH="/ucrt64/bin:/usr/bin:$PATH"
for tool in gcc cmake ninja objdump; do
    [[ -x "/ucrt64/bin/$tool.exe" ]] || { echo "Missing UCRT64 $tool. Run build_Windows.ps1 -InstallDependencies." >&2; exit 1; }
done
build="$root/out/build/windows-package"
stage="$root/out/windows-stage"
cmake -S "$root" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_LIBDIR=lib -DBUILD_SHARED_LIBS=OFF -DCD_BUILD_EDITOR=ON \
    -DCD_PACKAGE_BUILD=ON
# Patch ZIP timestamps can predate existing objects. Always rebuild installer
# inputs so old editor libraries cannot be linked with newer headers.
cmake --build "$build" --clean-first --parallel "${JOBS:-2}"
# This path is fixed below the project out directory, never supplied as a deletion argument.
if [[ -L "$stage" ]]; then echo 'Refusing a symlink stage directory' >&2; exit 1; fi
rm -rf -- "$stage"
cmake --install "$build" --prefix "$(cygpath -m "$stage")" --component Runtime
[[ -f "$stage/bin/circuit-dreams.exe" && -f "$stage/bin/circuit-dreams-editor.exe" ]] || { echo 'Incomplete Windows runtime' >&2; exit 1; }
# Recursively copy non-system imports from UCRT64. System DLLs stay in Windows.
queue=("$stage/bin/circuit-dreams.exe" "$stage/bin/circuit-dreams-editor.exe")
for ((i=0; i<${#queue[@]}; i++)); do
    imports="$(objdump -p "${queue[i]}" | sed -n 's/^[[:space:]]*DLL Name:[[:space:]]*\([^[:space:]]*\).*$/\1/p')"
    while IFS= read -r name; do
        [[ -n "$name" ]] || continue
        [[ "$name" != */* && "$name" != *\\* ]] || { echo 'Invalid DLL import name' >&2; exit 1; }
        if [[ -f "/ucrt64/bin/$name" && ! -f "$stage/bin/$name" ]]; then
            cp "/ucrt64/bin/$name" "$stage/bin/"
            queue+=("$stage/bin/$name")
        fi
    done <<< "$imports"
done
if [[ -d /ucrt64/share/licenses ]]; then
    cp -a /ucrt64/share/licenses "$stage/share/circuit-dreams/licenses/msys2"
fi
# Confirm imported non-system DLLs can actually be resolved from the staged bin.
for binary in "${queue[@]}"; do
    if ldd "$binary" | grep -q 'not found'; then echo "Missing DLL in $binary" >&2; exit 1; fi
done
