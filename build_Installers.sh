#!/usr/bin/env bash
# Debian/Ubuntu native build: AppImage + .deb. Run without sudo.
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
original_args=("$@")
mode=both; stage_only=0; package_only=0
extra=()
while (($#)); do
    case "$1" in
        --deb-only) mode=deb ;;
        --appimage-only) mode=appimage ;;
        --stage-only) stage_only=1 ;;
        --package-only) package_only=1 ;;
        --help) echo 'Usage: bash build_Installers.sh [--deb-only|--appimage-only] [--stage-only] [--package-only] [-- CMake options]'; exit 0 ;;
        --) shift; extra=("$@"); break ;;
        *) echo "Unknown option: $1" >&2; exit 2 ;;
    esac
    shift
done
build="$root/out/build/linux-package"
stage="$root/out/linux-stage"
out="$root/installers"
mkdir -p "$out" "$root/out/logs"
log="$root/out/logs/build-Installers.log"
# A normal pipe also works in containers without /dev/fd (process substitution).
if [[ "${CD_INSTALLER_LOG_ACTIVE:-}" != "$root" ]]; then
    set +e
    CD_INSTALLER_LOG_ACTIVE="$root" bash "$root/build_Installers.sh" "${original_args[@]}" 2>&1 | tee "$log"
    statuses=("${PIPESTATUS[@]}")
    if ((statuses[0])); then exit "${statuses[0]}"; fi
    exit "${statuses[1]}"
fi
phase=initialisation
finish() {
    status=$?
    if ((status)); then
        echo "ERROR: Installer build failed during: $phase (exit $status)." >&2
        echo "Full log: $log" >&2
        echo 'A .deb created before this failure does not mean the AppImage succeeded.' >&2
        echo 'After fixing the error, retry: bash build_Installers.sh --appimage-only --package-only' >&2
    fi
}
trap finish EXIT
for tool in python3 ldd; do command -v "$tool" >/dev/null || { echo "Missing tool: $tool" >&2; exit 1; }; done
if (( ! package_only )); then
    for tool in cmake; do command -v "$tool" >/dev/null || { echo "Missing tool: $tool" >&2; exit 1; }; done
    phase='CMake configuration'
    cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr \
        -DCMAKE_INSTALL_LIBDIR=lib -DBUILD_SHARED_LIBS=OFF -DCD_BUILD_EDITOR=ON \
        -DCD_PACKAGE_BUILD=ON "${extra[@]}"
    phase='compilation'
    # ZIP timestamps may predate existing objects: rebuild all installer inputs.
    cmake --build "$build" --clean-first --parallel "${JOBS:-2}"
    phase='runtime staging'
    python3 "$root/packaging/linux_package.py" clean-stage "$stage"
    DESTDIR="$stage" cmake --install "$build" --component Runtime
else
    [[ -f "$build/package-version.txt" && -f "$build/CMakeCache.txt" ]] || {
        echo 'No previous package build. Run without --package-only first.' >&2; exit 1;
    }
    if ((${#extra[@]})); then echo '--package-only cannot apply CMake options' >&2; exit 2; fi
    echo 'Reusing previously built runtime (source changes are not rebuilt).'
fi
[[ -x "$stage/usr/bin/circuit-dreams-editor" && -x "$stage/usr/bin/circuit-dreams" ]] || { echo 'Incomplete runtime installation; run without --package-only' >&2; exit 1; }
version="$(cat "$build/package-version.txt")"
[[ "$version" =~ ^[A-Za-z0-9]+(\.[A-Za-z0-9]+)*$ ]] || { echo 'Invalid project version' >&2; exit 1; }
if ((stage_only)); then echo "Staged runtime: $stage"; exit 0; fi
if grep -q '^SDL_UNIX_CONSOLE_BUILD:BOOL=ON$' "$build/CMakeCache.txt"; then
    echo 'Refusing to package a headless SDL build. Install X11/Wayland development packages and use a fresh out/build/linux-package directory.' >&2; exit 1
fi
if [[ "$mode" != appimage ]]; then
    phase='Debian package assembly'
    for tool in dpkg dpkg-deb dpkg-shlibdeps; do command -v "$tool" >/dev/null || { echo "Missing tool: $tool" >&2; exit 1; }; done
    python3 "$root/packaging/linux_package.py" deb "$stage" "$out" "$version"
fi
if [[ "$mode" != deb ]]; then
    case "$(uname -m)" in x86_64|amd64) arch=x86_64;; aarch64|arm64) arch=aarch64;; *) echo 'AppImage supports x86_64 and aarch64 builds only' >&2; exit 1;; esac
    # Asset digests from the upstream GitHub release metadata for these tags.
    tool_tag=1.9.1
    runtime_tag=20251108
    case "$arch" in
        x86_64)
            tool_sha=ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0
            runtime_sha=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d
            ;;
        aarch64)
            tool_sha=f0837e7448a0c1e4e650a93bb3e85802546e60654ef287576f46c71c126a9158
            runtime_sha=00cbdfcf917cc6c0ff6d3347d59e0ca1f7f45a6df1a428a0d6d8a78664d87444
            ;;
    esac
    verified_download() {
        local target="$1" url="$2" digest="$3" setting="$4"
        if [[ ! "$digest" =~ ^[[:xdigit:]]{64}$ ]]; then
            echo "Set $setting to the trusted SHA-256 for the custom download." >&2
            return 1
        fi
        if [[ -s "$target" ]]; then
            python3 "$root/packaging/linux_package.py" verify "$target" "$digest"
            return
        fi
        command -v curl >/dev/null || { echo 'Install curl, or provide local APPIMAGETOOL and APPIMAGE_RUNTIME files.' >&2; return 1; }
        local partial
        partial="$(mktemp "$target.XXXXXX")"
        echo "Downloading $url"
        if ! curl --fail --location --retry 3 --connect-timeout 20 --max-time 300 -o "$partial" "$url" ||
           ! python3 "$root/packaging/linux_package.py" verify "$partial" "$digest"; then
            rm -f -- "$partial"
            return 1
        fi
        mv -- "$partial" "$target"
    }
    phase='appimagetool preparation'
    tool="${APPIMAGETOOL:-}"
    mkdir -p "$root/out/tools"
    if [[ -z "$tool" ]]; then
        tool="$root/out/tools/appimagetool-$tool_tag-$arch.AppImage"
        tool_url="https://github.com/AppImage/appimagetool/releases/download/$tool_tag/appimagetool-$arch.AppImage"
        if [[ -n "${APPIMAGETOOL_URL:-}" || -n "${APPIMAGETOOL_SHA256:-}" ]]; then
            tool_url="${APPIMAGETOOL_URL:-$tool_url}"
            tool_sha="${APPIMAGETOOL_SHA256:-}"
            tool="$root/out/tools/appimagetool-custom-$arch-$tool_sha.AppImage"
        fi
        verified_download "$tool" "$tool_url" "$tool_sha" APPIMAGETOOL_SHA256
        python3 "$root/packaging/linux_package.py" elf-check "$tool" "$arch"
        chmod +x "$tool"
    else
        tool="$(command -v "$tool")" || { echo 'APPIMAGETOOL is missing or not executable' >&2; exit 1; }
        if [[ -n "${APPIMAGETOOL_SHA256:-}" ]]; then
            python3 "$root/packaging/linux_package.py" verify "$tool" "$APPIMAGETOOL_SHA256"
        fi
    fi
    phase='AppImage runtime preparation'
    runtime="${APPIMAGE_RUNTIME:-${APPIMAGETOOL_RUNTIME_FILE:-}}"
    if [[ -z "$runtime" ]]; then
        runtime="$root/out/tools/runtime-$runtime_tag-$arch"
        runtime_url="https://github.com/AppImage/type2-runtime/releases/download/$runtime_tag/runtime-$arch"
        if [[ -n "${APPIMAGE_RUNTIME_URL:-}" || -n "${APPIMAGE_RUNTIME_SHA256:-}" ]]; then
            runtime_url="${APPIMAGE_RUNTIME_URL:-$runtime_url}"
            runtime_sha="${APPIMAGE_RUNTIME_SHA256:-}"
            runtime="$root/out/tools/runtime-custom-$arch-$runtime_sha"
        fi
        verified_download "$runtime" "$runtime_url" "$runtime_sha" APPIMAGE_RUNTIME_SHA256
    elif [[ -n "${APPIMAGE_RUNTIME_SHA256:-}" ]]; then
        python3 "$root/packaging/linux_package.py" verify "$runtime" "$APPIMAGE_RUNTIME_SHA256"
    fi
    python3 "$root/packaging/linux_package.py" elf-check "$runtime" "$arch"
    phase='AppDir creation and library bundling'
    appdir="$root/out/CircuitDreams.AppDir"
    python3 "$root/packaging/linux_package.py" appdir "$stage" "$appdir"
    phase='AppImage assembly'
    image="$out/CircuitDreams-$version-$arch.AppImage"
    temporary="$image.part"
    rm -f -- "$temporary"
    echo "Creating: $image"
    if ! ARCH="$arch" APPIMAGE_EXTRACT_AND_RUN=1 "$tool" --runtime-file "$runtime" "$appdir" "$temporary"; then
        rm -f -- "$temporary"
        echo 'appimagetool failed; see its output above. Check disk space, tool compatibility and runtime permissions.' >&2
        exit 1
    fi
    [[ -s "$temporary" ]] || { echo 'appimagetool returned success without producing an image' >&2; exit 1; }
    python3 "$root/packaging/linux_package.py" elf-check "$temporary" "$arch"
    chmod +x "$temporary"
    mv -- "$temporary" "$image"
    echo "Created AppImage: $image"
fi
phase='checksums'
python3 "$root/packaging/linux_package.py" checksums "$out"
echo "Installers: $out"
echo "Build log: $log"
