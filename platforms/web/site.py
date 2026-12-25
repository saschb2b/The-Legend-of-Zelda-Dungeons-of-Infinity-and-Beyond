"""Stage the GitHub Pages site from a built player and a verified installer delta."""
import argparse
import gzip
import hashlib
import json
import shutil
import tarfile
import tempfile
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

import portable
from platforms import build_runner, desktop, gmrunner
from platforms.android.build import write_delta
from platforms.web.build import copy_controls

ROOT = portable.ROOT
ASSETS = (
    'index.html', 'home.js', 'statistics.js', 'site.css', 'key.svg', 'entrance.png',
    'fonts/cinzel.woff2', 'fonts/OFL-Cinzel.txt', 'fonts/silkscreen-400.woff2', 'fonts/OFL-Silkscreen.txt',
    'play/app.webmanifest', 'play/key-192.png', 'play/key-512.png',
    'play/index.html', 'play/play.js', 'play/patch.js', 'play/install-worker.js',
)
SCREENS = ('title', 'adventure-setup', 'playfield', 'village-claw', 'inventory-actions', 'map', 'widescreen')
# PortMaster's 2024-12-03_1532 sources support browser downloads. The release
# ZIP remains the source of truth for both the joined file and license hashes.
SOURCE = ('https://raw.githubusercontent.com/PortsMaster-MV/PortMaster-MV-New/'
          '1ad33356c0f94a7949a4ad46eb670d3387e7078c/ports/zeldadoi/zeldadoi/')
FFLATE_URL = 'https://registry.npmjs.org/fflate/-/fflate-0.8.2.tgz'
FFLATE_SHA = '61fd5061e2fc8e5e3e3129f7f2fec7bd78a313e1bf4becbf1cc1cc9998d141dc'


def libraries(player, play, work):
    for name in ('player.js', 'player-jspi.js'):
        shutil.copyfile(player / name, play / name)
    source = player / 'src' / ('gmrunner-' + build_runner.COMMIT)
    # Retain exactly the modified runner sources used to produce this WebAssembly build.
    # Never deploy the compiler's working tree or link any files from an exported game.
    runner_zip = build_runner.BUILD / 'gmrunner-0.3.1.zip'
    portable.verify_file(runner_zip, build_runner.SHA256)
    with ZipFile(play / 'gmrunner-source.zip', 'x', ZIP_DEFLATED) as archive:
        with ZipFile(runner_zip) as original:
            for entry in original.namelist():
                name = entry.partition('/')[2]
                if name and not name.endswith('/') and (name.startswith(('src/', 'third_party/', 'licenses/'))
                        or name in ('LICENSE', 'CMakeLists.txt', 'VERSION', 'tools/gmdump.cpp', 'README.md')):
                    archive.write(source / name, name)
        archive.write(source / 'src/Startup.h', 'src/Startup.h')
        archive.write(ROOT / 'platforms/web/index.html', 'index.html')
        for name in ('touch.css', 'touch.js', 'buttons/LICENSE.txt', 'buttons/manifest.json'):
            archive.write(play / name, name)
        archive.write(ROOT / 'platforms/web/build.py', 'browser-build.py')
        archive.writestr('BUILD.txt', '''gmRunner 0.3.1 modified for browser use by Saschb2b, December 2026.
See browser-build.py for the changes. The source here already includes them.
Using Emscripten 6.0.10 from this directory, run
emcmake cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_DISABLE_FIND_PACKAGE_PkgConfig=ON -DCMAKE_CXX_FLAGS=-fexceptions
cmake --build build --target player
emcmake cmake -S . -B modern -DCMAKE_BUILD_TYPE=Release -DCMAKE_DISABLE_FIND_PACKAGE_PkgConfig=ON -DBROWSER_JSPI=ON -DCMAKE_CXX_FLAGS=-fwasm-exceptions
cmake --build modern --target player
''')
    lib = work / 'fflate.tgz'
    portable.download(FFLATE_URL, lib, FFLATE_SHA)
    with tarfile.open(lib, 'r:gz') as package:
        (play / 'fflate.js').write_bytes(package.extractfile('package/umd/index.js').read())
        notices = ['fflate 0.8.2\n' + package.extractfile('package/LICENSE').read().decode()]
    for name in ('GPL-3.0', 'SDL2', 'stb', 'gamemaker-html5', 'Apache-2.0', 'bzip2'):
        notices.append((source / 'licenses' / (name + '.txt')).read_text())
    notices.append((play / 'buttons/LICENSE.txt').read_text())
    (play / 'licenses.txt').write_text('\n\n'.join(notices))


def stage(site, player, upstream):
    manifest, patch = portable.payload()
    (site / 'play').mkdir(parents=True)
    (site / 'fonts').mkdir()
    (site / 'screens').mkdir()
    for name in ASSETS:
        original = ROOT / 'web' / name
        if name.endswith('.html'):
            html = original.read_text().replace('@@VERSION@@', manifest['version'])
            (site / name).write_text(html.replace('@@UPSTREAM@@', manifest['upstream_url']))
        else:
            shutil.copyfile(original, site / name)
    for name in SCREENS:
        shutil.copyfile(ROOT / 'docs/screenshots' / (name + '.png'), site / 'screens' / (name + '.png'))
    desktop.write_archive(site / 'Beyond.zip')
    digest = hashlib.sha256((site / 'Beyond.zip').read_bytes()).hexdigest()
    (site / 'Beyond.zip.sha256').write_text(f'{digest}  Beyond.zip\n')
    play = site / 'play'
    copy_controls(play)
    with tempfile.TemporaryDirectory(dir=site.parent) as temp:
        work = Path(temp)
        libraries(player, play, work)
        with portable.archive(upstream, manifest, work) as (port, game):
            original = game.read(portable.assets(game)['game.droid'])
            size = Path(port.filename).stat().st_size
            with Path(game.filename).open('rb') as raw:
                port_hash = hashlib.file_digest(raw, 'sha256').hexdigest()
                port_size = Path(game.filename).stat().st_size
            licenses = {name.removeprefix('zeldadoi/'): hashlib.sha256(port.read(name)).hexdigest()
                        for name in port.namelist() if name.startswith('zeldadoi/license/') and not name.endswith('/')}
            with gzip.GzipFile(play / 'patch.bin', 'wb', compresslevel=6, mtime=0) as delta:
                write_delta(delta, manifest, patch, original, size)
    switch = build_runner.BUILD / 'Beyond.nro'
    for name in ('Beyond.nro', 'switch-source.zip'):
        shutil.copyfile(build_runner.BUILD / name, play / name)
    config = dict(switchHash=hashlib.sha256(switch.read_bytes()).hexdigest(), source=SOURCE, portHash=port_hash, portSize=port_size, licenses=licenses,
                  size=size, sha256=manifest['upstream_sha256'],
                  delta=hashlib.sha256((play / 'patch.bin').read_bytes()).hexdigest(),
                  switchConfig=gmrunner.SWITCH_CONFIG.decode())
    (play / 'config.js').write_text('const beyondConfig = ' + json.dumps(config) + ';\n')

    offline = ['../site.css', '../entrance.png', '../key.svg', '../fonts/cinzel.woff2', '../fonts/silkscreen-400.woff2', '../statistics.js',
               'index.html', 'app.webmanifest', 'key-192.png', 'key-512.png', 'touch.css', 'touch.js',
               'play.js', 'install-worker.js', 'config.js', 'fflate.js', 'patch.js', 'patch.bin',
               'player.js', 'player-jspi.js']
    worker = (ROOT / 'web/play/offline.js').read_text()
    digest = hashlib.sha256(worker.encode())
    for name in offline:
        digest.update((play / name).read_bytes())
    # Both the directory URL and index.html use the same shell.
    worker = worker.replace('@@ASSETS@@', json.dumps(['./', *offline])).replace('@@HASH@@', digest.hexdigest())
    (play / 'offline.js').write_text(worker)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--player', type=Path, default=build_runner.BUILD / 'pages-player')
    parser.add_argument('--upstream-zip', type=Path)
    args = parser.parse_args()
    site = build_runner.BUILD / 'pages'
    # Always stage into a new directory so stale exports can never be uploaded.
    with tempfile.TemporaryDirectory(dir=build_runner.BUILD) as temp:
        upstream = args.upstream_zip or build_runner.BUILD / 'port.zip'
        if args.upstream_zip is None and not upstream.exists():
            manifest, _ = portable.payload()
            new = Path(temp) / upstream.name
            portable.download(manifest['upstream_url'], new, manifest['upstream_sha256'])
            new.replace(upstream)
        stage(Path(temp) / 'site', args.player, upstream)
        if site.exists():
            shutil.rmtree(site)
        (Path(temp) / 'site').rename(site)
    print(site)


if __name__ == '__main__':
    main()
