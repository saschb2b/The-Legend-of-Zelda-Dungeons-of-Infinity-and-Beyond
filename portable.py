"""Install the verified Beyond patch for a local runner, keeping game data off GitHub."""
import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
import urllib.request
from contextlib import contextmanager
from pathlib import Path, PurePosixPath
from zipfile import BadZipFile, ZipFile, ZIP_DEFLATED

from installer import install
from platforms import gmrunner

ROOT = Path(__file__).resolve().parent
PAYLOAD = ROOT / 'installer'
REQUIRED = {'game.droid', 'audiogroup1.dat', 'audiogroup2.dat', 'options.ini', 'polyglot.bin',
            'data/data_d', 'data/data_r'}
GMR = 'https://github.com/KliffDesaix/gmrunner/releases/download/v0.3.1/'
RUNNERS = {
    'android': ('gmrunner-0.3.1-android.apk', '8ff1b239050c4504b2eb6446f69c50a70be3b2f44c93e76c8eb4f84ac01c9711'),
    'ios': ('gmrunner-0.3.1-ios.ipa', '9bdddd690385542aea281440a9911a1573ec6832ddc41fc237f30baa1385fd31'),
    'switch': ('gmrunner.nro', 'fbd0e0d67dd83913b8d7bafd18ede25b510960b7bc6386fc975a4b1221e31a35'),
}
TARGETS = ('desktop', 'web', 'android', 'ios', 'switch', 'vita', 'ps4', 'ps5')


def download(url, destination, digest):
    print(f'Downloading {destination.name}…', flush=True)
    with urllib.request.urlopen(url, timeout=90) as response, destination.open('xb') as stream:
        shutil.copyfileobj(response, stream)
    verify_file(destination, digest)


def verify_file(path, digest):
    with path.open('rb') as stream:
        if hashlib.file_digest(stream, 'sha256').hexdigest() != digest:
            raise ValueError(f'{path.name} checksum mismatch. Use the pinned PortMaster or gmRunner download.')


def payload():
    manifest = json.loads((PAYLOAD / 'manifest.json').read_text())
    patch = (PAYLOAD / 'patches/game.droid.bsdiff').read_bytes()
    install.verify(patch, manifest['patch_sha256'], 'Patch')
    return manifest, patch


def reconstruct(original, manifest, patch):
    install.verify(original, manifest['original_game_sha256'], 'Original game')
    patched = install.apply_patch(original, patch, manifest['patched_game_size'])
    install.verify(patched, manifest['patched_game_sha256'], 'Patched game')
    return patched


@contextmanager
def archive(upstream, manifest, work):
    if upstream is None:
        upstream = work / 'zeldadoi.zip'
        download(manifest['upstream_url'], upstream, manifest['upstream_sha256'])
    else:
        verify_file(upstream, manifest['upstream_sha256'])
    with ZipFile(upstream) as outer:
        inner = work / 'original.port'
        with outer.open('zeldadoi/zeldadoi.port') as source, inner.open('xb') as target:
            shutil.copyfileobj(source, target)
        with ZipFile(inner) as game:
            yield outer, game


def assets(game):
    files = {}
    for entry in game.infolist():
        if entry.is_dir() or not entry.filename.startswith('assets/'):
            continue
        name = entry.filename[7:]
        if ('\\' in name or ':' in name or any(p in ('', '.', '..') for p in name.split('/'))
                or (name not in REQUIRED and not name.startswith('data/')) or name in files):
            raise ValueError(f'Unexpected asset path: {name}')
        files[name] = entry
    missing = REQUIRED - files.keys()
    if missing:
        raise ValueError(f'Incomplete game. Missing {sorted(missing)}.')
    return files


def copy_member(archive, entry, path):
    path.parent.mkdir(parents=True, exist_ok=True)
    with archive.open(entry) as source, path.open('xb') as output:
        shutil.copyfileobj(source, output)


def vita_package(template, destination, files, game, patched, version):
    # YoYo Loader reads an archive, not an installable/signed Android APK.
    # The PortMaster port has only arm64-v8a, which cannot run on Vita.
    library = 'lib/armeabi-v7a/libyoyo.so'
    destination.parent.mkdir(parents=True)
    with ZipFile(template) as runner, ZipFile(destination, 'x', ZIP_DEFLATED) as out:
        if library not in runner.namelist():
            raise ValueError('No ARMv7 libyoyo.so in the Vita template.')
        lib = runner.read(library)
        if lib[:6] != b'\x7fELF\x01\x01' or lib[18:20] != b'\x28\x00':
            raise ValueError('Vita needs a 32-bit ARM runner.')
        out.writestr(library, lib)
        for name, entry in files.items():
            out.writestr('assets/' + name, patched if name == 'game.droid' else game.read(entry))
        out.writestr('assets/patch-version.txt', version)


def export(platform, output, upstream=None, with_runner=False, vita_template=None):
    if platform not in TARGETS:
        raise ValueError(f'Unsupported platform: {platform}')
    if platform == 'vita' and not vita_template:
        raise ValueError('Vita needs --vita-template from your own ARMv7 GameMaker VM export.')
    if with_runner and platform not in RUNNERS:
        raise ValueError('Automatic runner downloads are available for Android, iOS and Switch only.')
    if output.exists() or output.is_symlink():
        raise FileExistsError(f'Choose a new folder. Keeping {output} intact.')
    manifest, patch = payload()
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent, prefix='.beyond-') as tmp:
        work = Path(tmp)
        stage = work / 'export'
        stage.mkdir()
        with archive(upstream, manifest, work) as (outer, game):
            files = assets(game)
            patched = reconstruct(game.read(files['game.droid']), manifest, patch)
            version = (manifest['version'] + '\n').encode()
            if platform == 'vita':
                folder = stage / 'data/gms/Beyond'
                vita_package(vita_template, folder / 'game.apk', files, game, patched, version)
            else:
                folder = stage / 'Beyond'
                if platform == 'switch':
                    folder = stage / 'switch/gmrunner/games/Beyond'
                elif platform == 'android':
                    folder = stage / 'gmrunner/Beyond'
                if platform in ('ps4', 'ps5'):
                    folder = stage / 'games/beyond'
                    folder.mkdir(parents=True)
                    (folder / 'game.win').write_bytes(patched)
                    shutil.copyfile(ROOT / 'platforms/boot.gml', stage / 'boot.gml')
                else:
                    folder.mkdir(parents=True)
                    (folder / 'data.win').write_bytes(gmrunner.adapt(patched))
                    config = gmrunner.CONFIG + (gmrunner.SWITCH_CONFIG if platform == 'switch' else b'')
                    (folder / 'gmrunner.ini').write_bytes(config)
                (folder / 'patch-version.txt').write_bytes(version)
                for name, entry in files.items():
                    if name != 'game.droid':
                        copy_member(game, entry, folder / name)
            for entry in outer.infolist():
                if entry.filename.startswith('zeldadoi/license/') and not entry.is_dir():
                    copy_member(outer, entry, folder / 'license' / PurePosixPath(entry.filename).name)
        if with_runner:
            name, digest = RUNNERS[platform]
            location = stage / 'switch/gmrunner' if platform == 'switch' else stage
            download(GMR + name, location / name, digest)
        stage.rename(output)


def play(data, upstream, runner):
    local = ROOT / '.build/gmrunner' / ('gmrunner.exe' if os.name == 'nt' else 'gmrunner')
    program = runner or (local if local.is_file() else shutil.which('gmrunner'))
    if not program:
        raise ValueError('Run python -m platforms.build_runner or provide gmRunner 0.3.1 with --runner. See docs/PLATFORMS.md.')
    manifest, _ = payload()
    # Updates get fresh assets. Never write into a previous game or its saves.
    game = data / ('game-1-' + manifest['version'] + '-' + manifest['patched_game_sha256'][:16])
    if not game.exists():
        export('desktop', game, upstream)
    elif upstream is not None:
        verify_file(upstream, manifest['upstream_sha256'])
    saves = data / 'savedata'
    saves.mkdir(exist_ok=True)
    return subprocess.call([str(Path(program).resolve()), (game / 'Beyond').as_posix(), '--save-dir', saves.as_posix()])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('platform', choices=('play', *TARGETS))
    parser.add_argument('--upstream-zip', type=Path, help='Use the pinned zeldadoi.zip offline.')
    parser.add_argument('--output', type=Path, help='New local export folder. Never redistribute it.')
    parser.add_argument('--data-dir', type=Path, default=Path.home() / 'Dungeons of Infinity and Beyond')
    parser.add_argument('--runner', type=Path, help='gmRunner 0.3.1 executable for desktop play.')
    parser.add_argument('--with-runner', action='store_true', help='Fetch the pinned mobile app or Switch NRO.')
    parser.add_argument('--vita-template', type=Path, help='Your own blank GameMaker VM APK with an ARMv7 runner.')
    args = parser.parse_args()
    if args.platform == 'play' and (args.output or args.with_runner or args.vita_template):
        parser.error('Use --data-dir and --runner with play.')
    if args.platform != 'play' and (not args.output or args.runner):
        parser.error('Exports need --output. Use --runner with play only.')
    if args.vita_template and args.platform != 'vita':
        parser.error('--vita-template is for Vita only.')
    try:
        if args.platform == 'play':
            return play(args.data_dir.resolve(), args.upstream_zip, args.runner)
        export(args.platform, args.output, args.upstream_zip, args.with_runner, args.vita_template)
        print(f'Created {args.output}. For personal use only. See docs/PLATFORMS.md.')
    except (OSError, ValueError, KeyError, BadZipFile) as error:
        print(f'Installation failed: {error}', file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
