#!/usr/bin/env python3
"""Packaging helpers. Invoked by build_Installers.sh; no root privileges needed."""
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

APP_ID = 'io.github.mjd.CircuitDreams'

def run(args, **kwargs):
    return subprocess.check_output(args, text=True, **kwargs).strip()

def clean_stage(path):
    path = Path(path).absolute()
    if path.name not in ('linux-stage', 'CircuitDreams.AppDir') or path.parent.name != 'out' or path.is_symlink():
        raise ValueError('Refusing to clean a path outside the named packaging stages')
    if path.exists():
        shutil.rmtree(path)

def validate_stage(stage):
    stage = Path(stage).resolve()
    for name in ('circuit-dreams', 'circuit-dreams-editor'):
        if not (stage / 'usr/bin' / name).is_file():
            raise ValueError('Missing staged binary: ' + name)
    return stage

def deb(stage, output, version):
    stage = validate_stage(stage)
    if not re.fullmatch(r'[A-Za-z0-9]+(?:\.[A-Za-z0-9]+)*', version):
        raise ValueError('Invalid package version')
    # Debian requires a digit at the start of the upstream version.
    deb_version = version if version[0].isdigit() else '0+' + version
    arch = run(['dpkg', '--print-architecture'])
    with tempfile.TemporaryDirectory(prefix='circuitdreams-deb-') as tmp:
        tmp = Path(tmp)
        # dpkg-shlibdeps expects source metadata, not the installed DEBIAN directory.
        (tmp / 'debian').mkdir()
        (tmp / 'debian/control').write_text(
            'Source: circuitdreams\nSection: electronics\nPriority: optional\n'
            'Maintainer: mjd\n\n'
            'Package: circuitdreams\nArchitecture: any\nDescription: Logic circuit editor\n')
        dependencies = run(['dpkg-shlibdeps', '-O',
                            '-e' + str(stage / 'usr/bin/circuit-dreams'),
                            '-e' + str(stage / 'usr/bin/circuit-dreams-editor')], cwd=tmp)
        dependencies = next((line.split('=', 1)[1] for line in dependencies.splitlines()
                             if line.startswith('shlibs:Depends=')), '')
        if not dependencies:
            raise ValueError('dpkg-shlibdeps returned no dependencies')
        pkg = tmp / 'pkg'
        shutil.copytree(stage / 'usr', pkg / 'usr', symlinks=True)
        control = pkg / 'DEBIAN'
        control.mkdir()
        size = sum(p.stat().st_size for p in (pkg / 'usr').rglob('*') if p.is_file())
        (control / 'control').write_text(
            f'Package: circuitdreams\nVersion: {deb_version}\nArchitecture: {arch}\n'
            'Section: electronics\nPriority: optional\n'
            'Maintainer: mjd\n'
            f'Depends: {dependencies}, shared-mime-info, desktop-file-utils\nInstalled-Size: {(size + 1023) // 1024}\n'
            'Description: Circuit Dreams circuit editor and simulator\n'
            ' SDL3 circuit editor with gates, flip-flops, resistors, capacitors,\n'
            ' switches and LED indicators. Includes a command-line simulator,\n'
            ' circuit examples and documentation.\n')
        # Refresh MIME/desktop databases on installation and removal. These
        # are system registrations, not changes to any user's chosen default.
        for script in ('postinst', 'postrm'):
            refresh = control / script
            refresh.write_text('#!/bin/sh\nset -e\n'
                'if command -v update-mime-database >/dev/null 2>&1; then update-mime-database /usr/share/mime; fi\n'
                'if command -v update-desktop-database >/dev/null 2>&1; then update-desktop-database /usr/share/applications; fi\n'
                'if command -v gtk-update-icon-cache >/dev/null 2>&1; then gtk-update-icon-cache -q -t -f /usr/share/icons/hicolor || true; fi\n'
                'exit 0\n')
            refresh.chmod(0o755)
        copyright_dir = pkg / 'usr/share/doc/circuitdreams'
        copyright_dir.mkdir(parents=True)
        shutil.copy2(stage / 'usr/share/circuit-dreams/NOTICE', copyright_dir / 'copyright')
        # Root ownership is written into the archive, not applied to this workspace.
        for directory, dirs, files in os.walk(pkg):
            os.chmod(directory, 0o755)
            for name in files:
                path = Path(directory) / name
                if not path.is_symlink():
                    os.chmod(path, 0o755 if path.parent == pkg / 'usr/bin' or (path.parent == control and path.name in ('postinst', 'postrm')) else 0o644)
        output = Path(output).resolve()
        output.mkdir(parents=True, exist_ok=True)
        subprocess.run(['dpkg-deb', '--root-owner-group', '--build', str(pkg),
                        str(output / f'circuitdreams_{deb_version}_{arch}.deb')], check=True,
                       env={**os.environ, 'TMPDIR': str(tmp)})

def appdir(stage, destination):
    stage = validate_stage(stage)
    destination = Path(destination).absolute()
    clean_stage(destination)
    shutil.copytree(stage, destination, symlinks=True)
    library_dir = destination / 'usr/lib'
    library_dir.mkdir(parents=True, exist_ok=True)
    # SDL is static. Bundle other directly linked runtime libraries, recursively,
    # while leaving glibc and the ELF loader to the host distribution.
    exclude = re.compile(r'^(?:ld-linux.*|ld64.*|lib(?:c|m|pthread|dl|rt|resolv|util|anl|nss_[^.]+)\.so(?:\..*)?)$')
    queue = list((destination / 'usr/bin').iterdir())
    seen = set()
    notices = destination / 'usr/share/circuit-dreams/licenses/system-libraries'
    while queue:
        binary = queue.pop()
        if str(binary.resolve()) in seen:
            continue
        seen.add(str(binary.resolve()))
        listing = run(['ldd', str(binary)])
        if 'not found' in listing:
            raise ValueError(f'Unresolved runtime dependency of {binary}:\n{listing}')
        for line in listing.splitlines():
            match = re.match(r'\s*(\S+)\s+=>\s+(.+?)\s+\(0x[0-9a-fA-F]+\)', line)
            if not match:
                continue
            soname, source = match.groups()
            if exclude.fullmatch(soname):
                continue
            target = library_dir / soname
            if target.exists():
                continue
            shutil.copy2(Path(source).resolve(), target)
            queue.append(target)
            # Keep Debian/Ubuntu copyright notices for copied system libraries.
            owner = None
            candidates = [source, str(Path(source).resolve())]
            if source.startswith('/lib/'):
                candidates.append('/usr' + source)
            for candidate in dict.fromkeys(candidates):
                try:
                    owner = run(['dpkg-query', '-S', candidate], stderr=subprocess.DEVNULL).splitlines()[0].split(': ', 1)[0]
                    break
                except subprocess.CalledProcessError:
                    pass
            if owner is None:
                raise ValueError('Cannot locate copyright package for bundled library: ' + source)
            for package in owner.split(', '):
                notice = Path('/usr/share/doc') / package.split(':')[0] / 'copyright'
                if notice.exists():
                    notices.mkdir(parents=True, exist_ok=True)
                    shutil.copy2(notice, notices / (package.replace(':', '_') + '-copyright'))
    shutil.copy2(destination / f'usr/share/applications/{APP_ID}.desktop', destination / f'{APP_ID}.desktop')
    shutil.copy2(destination / f'usr/share/icons/hicolor/scalable/apps/{APP_ID}.svg', destination / f'{APP_ID}.svg')
    # Current appimagetool requires a raster .DirIcon. Ship a rendered icon so
    # packaging does not depend on ImageMagick, Inkscape or librsvg on the host.
    png = Path(__file__).with_name(f'{APP_ID}.png')
    if not png.is_file() or png.read_bytes()[:8] != b'\x89PNG\r\n\x1a\n':
        raise ValueError('Missing/invalid packaged PNG icon: ' + str(png))
    shutil.copy2(png, destination / f'{APP_ID}.png')
    (destination / '.DirIcon').symlink_to(f'{APP_ID}.png')
    for extension in ('png', 'svg'):
        name = 'application-x-circuitdreams-design.' + extension
        shutil.copy2(Path(__file__).with_name(name), destination / name)
    shutil.copy2(Path(__file__).with_name(f'{APP_ID}.xml'), destination / f'{APP_ID}.xml')
    (destination / 'AppRun').write_text('''#!/bin/sh
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
export LD_LIBRARY_PATH="$here/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
# Keep the caller's working directory so relative circuit paths keep working.
if [ "${1:-}" = "--install-desktop" ]; then
    shift
    command -v python3 >/dev/null 2>&1 || { echo 'Desktop registration requires python3.' >&2; exit 1; }
    exec python3 "$here/usr/share/circuit-dreams/install_appimage_desktop.py" "${APPIMAGE:?Run this option through the AppImage file}" "$@"
fi
if [ "${1:-}" = "--cli" ]; then
    shift
    exec "$here/usr/bin/circuit-dreams" "$@"
fi
exec "$here/usr/bin/circuit-dreams-editor" "$@"
''')
    (destination / 'AppRun').chmod(0o755)

def elf_check(path, arch):
    """Catch truncated/HTML downloads and wrong-architecture runtime/tool files."""
    with Path(path).open('rb') as source:
        header = source.read(20)
    if len(header) < 20 or header[:4] != b'\x7fELF' or header[4] != 2 or header[5] not in (1, 2):
        raise ValueError('Not a 64-bit ELF executable (remove a corrupt cached download): ' + str(path))
    machine = int.from_bytes(header[18:20], 'little' if header[5] == 1 else 'big')
    if machine != {'x86_64': 62, 'aarch64': 183}.get(arch):
        raise ValueError('Wrong ELF architecture for ' + arch + ': ' + str(path))

def verify(path, expected):
    if not re.fullmatch(r'[0-9a-fA-F]{64}', expected):
        raise ValueError('SHA-256 must contain 64 hexadecimal characters')
    digest = hashlib.sha256()
    with Path(path).open('rb') as artifact:
        for chunk in iter(lambda: artifact.read(1024 * 1024), b''):
            digest.update(chunk)
    if digest.hexdigest() != expected.lower():
        raise ValueError('SHA-256 mismatch: ' + str(path))

def checksums(directory):
    directory = Path(directory)
    lines = []
    for path in sorted(directory.iterdir()):
        if path.suffix in ('.deb', '.AppImage', '.exe', '.zip') and path.is_file():
            lines.append(hashlib.sha256(path.read_bytes()).hexdigest() + '  ' + path.name)
    (directory / 'SHA256SUMS').write_text('\n'.join(lines) + '\n')

if __name__ == '__main__':
    actions = {'clean-stage': clean_stage, 'deb': deb, 'appdir': appdir,
               'verify': verify, 'checksums': checksums, 'elf-check': elf_check}
    try:
        actions[sys.argv[1]](*sys.argv[2:])
    except (OSError, ValueError, subprocess.CalledProcessError, KeyError, TypeError) as error:
        sys.exit('Packaging error: ' + str(error))
