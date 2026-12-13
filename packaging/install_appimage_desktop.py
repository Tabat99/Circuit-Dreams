#!/usr/bin/env python3
"""Register this AppImage for the current desktop user; invoked explicitly."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess

APP_ID = 'io.github.mjd.CircuitDreams'
MIME = 'application/x-circuitdreams-design'

def exec_quote(value):
    # Exec-argument escaping followed by desktop string escaping.
    if any(c in value for c in '\r\n\x00'):
        raise ValueError('Executable path contains an unsupported control character')
    value = value.replace('%', '%%')
    value = ''.join('\\' + c if c in '\\"`$' else c for c in value)
    return '"' + value.replace('\\', '\\\\') + '"'

def register(image, resources, data):
    image = Path(image).expanduser().absolute()
    if not image.is_file() or not os.access(image, os.X_OK):
        raise ValueError('AppImage must exist and be executable: ' + str(image))
    for tool in ('update-mime-database', 'xdg-mime'):
        if not shutil.which(tool):
            raise ValueError('Install shared-mime-info and xdg-utils; missing ' + tool)
    resources, data = Path(resources), Path(data).expanduser().absolute()
    desktop = data / 'applications' / (APP_ID + '.desktop')
    mime = data / 'mime/packages' / (APP_ID + '.xml')
    icon = data / 'icons/hicolor/256x256/apps' / (APP_ID + '.png')
    for path in (desktop, mime, icon):
        path.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(resources / (APP_ID + '.xml'), mime)
    shutil.copy2(resources / (APP_ID + '.png'), icon)
    for folder, extension in (('256x256', 'png'), ('scalable', 'svg')):
        document_icon = data / 'icons/hicolor' / folder / 'mimetypes' / ('application-x-circuitdreams-design.' + extension)
        document_icon.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(resources / document_icon.name, document_icon)
    # Optional: desktops can also notice the changed theme directory directly.
    if shutil.which('gtk-update-icon-cache'):
        subprocess.run(['gtk-update-icon-cache', '-q', '-t', '-f', str(data / 'icons/hicolor')], check=False)

    desktop.write_text('[Desktop Entry]\nType=Application\nName=Circuit Dreams\n'
                       'Comment=Build and simulate electronic circuits\n'
                       'Exec=' + exec_quote(str(image)) + ' %f\n'
                       'Icon=' + APP_ID + '\nStartupWMClass=' + APP_ID + '\nTerminal=false\n'
                       'Categories=Education;Electronics;Engineering;\n'
                       'MimeType=' + MIME + ';\n', encoding='utf-8')
    subprocess.run(['update-mime-database', str(data / 'mime')], check=True)
    if shutil.which('update-desktop-database'):
        subprocess.run(['update-desktop-database', str(desktop.parent)], check=True)
    subprocess.run(['xdg-mime', 'default', desktop.name, MIME], check=True)
    print('Registered .lg designs with ' + str(image))
    print('Keep the AppImage at this path; repeat registration if you move it.')

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image')
    parser.add_argument('--resources', type=Path)
    args = parser.parse_args()
    resources = args.resources or Path(__file__).parent
    # In an AppImage these files live at its root and in usr/share/mime/packages.
    if not (resources / (APP_ID + '.png')).is_file():
        appdir = Path(__file__).resolve().parents[3]
        resources = appdir
        # The XML is copied to the AppDir root by the packaging helper.
    try:
        register(args.image, resources, os.environ.get('XDG_DATA_HOME', str(Path.home() / '.local/share')))
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, 'Desktop registration failed: ' + str(error) + '\n')
