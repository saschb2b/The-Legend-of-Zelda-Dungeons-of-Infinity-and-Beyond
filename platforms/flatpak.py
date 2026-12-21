"""Build a local Linux or Steam Deck Flatpak. Only the patch is included as game input."""
import shutil
import subprocess
import tempfile
from pathlib import Path

from platforms import build_runner, desktop

APP = 'io.github.saschb2b.Beyond'
BUILD = build_runner.BUILD


def flatpak(*args):
    subprocess.run(['flatpak', *args], check=True)


def main():
    BUILD.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=BUILD) as temp:
        work = Path(temp)
        app = work / 'app'
        files = app / 'files'
        source = build_runner.unpack(work)
        flatpak('build-init', app, APP, 'org.freedesktop.Sdk', 'org.freedesktop.Platform', '25.08')
        flatpak('build', f'--filesystem={work}', f'--build-dir={work}', app,
                'cmake', '-S', source, '-B', 'build', '-DCMAKE_BUILD_TYPE=Release')
        flatpak('build', f'--filesystem={work}', f'--build-dir={work}', app,
                'cmake', '--build', 'build', '--target', 'gmrunner', '-j4')
        (files / 'bin').mkdir(exist_ok=True)
        shutil.copy2(work / 'build/gmrunner', files / 'bin/gmrunner')
        for name in desktop.FILES:
            target = files / 'share/beyond' / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(desktop.ROOT / name, target)
        shutil.copytree(source / 'licenses', files / 'share/licenses/gmrunner')
        launcher = files / 'bin/beyond'
        launcher.write_text('''#!/bin/sh
exec python3 /app/share/beyond/portable.py play --data-dir "$XDG_DATA_HOME/beyond" "$@"
''')
        launcher.chmod(0o755)
        icons = files / 'share/icons/hicolor/scalable/apps'
        icons.mkdir(parents=True)
        shutil.copyfile(desktop.ROOT / 'platforms/beyond.svg', icons / f'{APP}.svg')
        apps = files / 'share/applications'
        apps.mkdir()
        (apps / f'{APP}.desktop').write_text(f'''[Desktop Entry]
Type=Application
Name=Dungeons of Infinity and Beyond
Exec=beyond
Icon={APP}
Categories=Game;AdventureGame;
Terminal=false
''')
        flatpak('build-finish', '--command=beyond', '--share=network', '--share=ipc', '--socket=wayland',
                '--socket=fallback-x11', '--socket=pulseaudio', '--device=dri', '--device=input', app)
        # Load the real runtime libraries before exporting, without touching a player's profile.
        flatpak('build', '--runtime', '--readonly', app, '/app/bin/gmrunner', '--help')
        flatpak('build-export', work / 'repo', app)
        flatpak('build-bundle', work / 'repo', work / 'Beyond.flatpak', APP)
        (work / 'Beyond.flatpak').replace(BUILD / 'Beyond.flatpak')
        print(BUILD / 'Beyond.flatpak')


if __name__ == '__main__':
    main()
