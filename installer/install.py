import argparse
import bz2
import hashlib
import io
import json
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request
import xml.etree.ElementTree as ET
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

try:
    import gmrunner  # beside this file in the installer
except ImportError:
    from platforms import gmrunner

LAUNCHER = 'Zelda Dungeons of Infinity and Beyond.sh'
GAME_DIR = 'zeldadoi-beyond'
INSTALLER_LAUNCHER = 'Install Zelda Dungeons of Infinity and Beyond.sh'
PAYLOAD_DIR = 'zeldadoi-beyond-installer'
PLAYER = 'beyond.aarch64'
GAME_FILES = {'game.droid', 'audiogroup1.dat', 'audiogroup2.dat', 'options.ini', 'polyglot.bin',
              'data/data_d', 'data/data_r'}
# What this edition keeps of the PortMaster package besides the game itself.
PACKAGE_FILES = ('cover.png', 'screenshot.png', 'splash.png', 'tools/splash', 'license/LICENSE.zeldadoi.png')
# Releases before 2.3.0 ran the game in GameMaker's Android player with these files.
OLD_PLAYER = ('gmloadernext.aarch64', 'lib', 'libs.aarch64', 'zeldadoi.port', 'gmloader.json', 'zeldadoi.md',
              'license/LICENSE.gmloadernext.md', 'license/LICENSE.libcrypto.txt', 'license/LICENSE.libzip.txt',
              'license/LICENSE.openal.txt')
# Releases before 2.0.0 were the 4:3 edition and installed under these names.
LEGACY_LAUNCHER = 'Zelda Dungeons of Infinity 4-3.sh'
LEGACY_GAME_DIR = 'zeldadoi-43'
LEGACY_INSTALLER_LAUNCHER = 'Install Zelda Dungeons of Infinity 4-3.sh'
LEGACY_PAYLOAD_DIR = 'zeldadoi-43-installer'
ROOT = Path(__file__).resolve().parent


def verify(data, expected, label):
    if hashlib.sha256(data).hexdigest() != expected:
        raise ValueError(f'{label} checksum mismatch. Installation stopped.')


def read_int(data):
    if len(data) != 8:
        raise ValueError('Truncated patch integer.')
    # BSDIFF40 stores negative offsets as sign and magnitude.
    value = int.from_bytes(data, 'little') & ((1 << 63) - 1)
    return -value if data[7] & 128 else value


def apply_patch(original, patch, expected_size):
    if patch[:8] != b'BSDIFF40' or len(patch) < 32:
        raise ValueError('Invalid binary patch header.')
    control_size = read_int(patch[8:16])
    diff_size = read_int(patch[16:24])
    size = read_int(patch[24:32])
    if min(control_size, diff_size) < 0 or size != expected_size:
        raise ValueError('Invalid binary patch size.')
    boundary = 32 + control_size + diff_size
    if boundary > len(patch):
        raise ValueError('Truncated binary patch.')
    control = io.BytesIO(bz2.decompress(patch[32:32 + control_size]))
    diff = io.BytesIO(bz2.decompress(patch[32 + control_size:boundary]))
    extra = io.BytesIO(bz2.decompress(patch[boundary:]))
    output = bytearray()
    old_position = 0
    while len(output) < size:
        add_size, copy_size, seek = (read_int(control.read(8)) for _ in range(3))
        if min(add_size, copy_size) < 0:
            raise ValueError('Invalid binary patch operation.')
        if len(output) + add_size + copy_size > size:
            raise ValueError('Binary patch exceeds the expected output size.')
        block = bytearray(diff.read(add_size))
        literal = extra.read(copy_size)
        if len(block) != add_size or len(literal) != copy_size:
            raise ValueError('Truncated binary patch operation.')
        for index in range(add_size):
            source_index = old_position + index
            if 0 <= source_index < len(original):
                block[index] = (block[index] + original[source_index]) & 255
        output.extend(block)
        output.extend(literal)
        old_position += add_size + seek
    return bytes(output)


def ensure_game_stopped(destination, proc=Path('/proc')):
    if not proc.exists():
        return
    for entry in proc.iterdir():
        if not entry.name.isdigit():
            continue
        try:
            # Match the executable only; gptokeyb names the player in its arguments and outlives the game.
            program = (entry / 'cmdline').read_bytes().split(b'\0', 1)[0]
            if Path(program.decode(errors='replace')).name in (PLAYER, OLD_PLAYER[0]):
                if (entry / 'cwd').resolve() == destination.resolve():
                    raise RuntimeError('Close Dungeons of Infinity before installing the update.')
        except (OSError, PermissionError):
            continue


def refresh_artwork(ports):
    # EmulationStation caches metadata; its API updates the live list and gamelist.xml together.
    base = 'http://127.0.0.1:1234'
    client = urllib.request.build_opener(urllib.request.ProxyHandler({}))

    def request(path, data=None, content_type='application/json'):
        req = urllib.request.Request(base + path, data=data, headers={'Content-Type': content_type})
        with client.open(req, timeout=3) as response:
            return response.read()

    try:
        request('/reloadgames')
        for _ in range(5):
            games = json.loads(request('/systems/ports/games'))
            game = next((item for item in games if Path(item['path']).resolve() == (ports / LAUNCHER).resolve()), None)
            if game:
                break
            time.sleep(0.5)
        if not game:
            return
        endpoint = '/systems/ports/games/' + game['id']
        xml = ET.parse(ROOT / 'gameinfo.xml').getroot().find('game')
        metadata = {key: xml.findtext(key) for key in ('name', 'desc', 'developer', 'publisher', 'genre', 'players')}
        request(endpoint, json.dumps(metadata).encode())
        cover = (ports / GAME_DIR / 'cover.png').read_bytes()
        for kind in ('image', 'thumbnail'):
            request(endpoint + '/media/' + kind, cover, 'image/png')
    except (OSError, ValueError, KeyError, TypeError, ET.ParseError):
        print('Refresh the Ports game list to display the new entry.', flush=True)


def backup_saves(destination, work, target_schema):
    saves = destination / 'savedata'
    if not (saves / 'Users').is_file():
        return
    schema = destination / 'save-schema.txt'
    current_schema = int(schema.read_text()) if schema.exists() else 0
    names = [name for required, name in ((1, 'before-inventory-v1.zip'), (3, 'before-content-v3.zip'))
             if current_schema < required <= target_schema]
    if not (destination / PLAYER).exists():
        names.append('before-own-player.zip')  # written by GameMaker's player so far
    for name in names:
        backup = destination / 'save-backups' / name
        if backup.exists():
            continue
        temporary = work / name
        with ZipFile(temporary, 'w') as archive:
            for source in sorted(saves.rglob('*')):
                if source.is_file():
                    archive.write(source, source.relative_to(saves))
        backup.parent.mkdir(parents=True, exist_ok=True)
        temporary.replace(backup)
        print(f'Saved a copy of the existing saves in save-backups/{name}.', flush=True)


def prepare_legacy(ports):
    legacy = ports / LEGACY_GAME_DIR
    if not legacy.is_dir():
        return None
    # An interrupted 4:3 update can hold the only complete copy of the game; restore it first.
    recovery = ports / f'.{LEGACY_GAME_DIR}-update' / 'recovery.py'
    if recovery.is_file():
        subprocess.run([sys.executable, str(recovery), 'recover', '--game-dir', str(legacy)], check=True)
    ensure_game_stopped(legacy)
    if (ports / GAME_DIR).exists():
        raise RuntimeError(f'Both {LEGACY_GAME_DIR} and {GAME_DIR} exist. Keep the folder with your saves, then run the installer again.')
    return legacy


def finish_legacy(ports, legacy):
    # One rename on the same file system keeps saves, backups and every other file together.
    legacy.replace(ports / GAME_DIR)
    (ports / LEGACY_LAUNCHER).unlink(missing_ok=True)
    work = ports / f'.{LEGACY_GAME_DIR}-update'
    if work.is_dir() and not (work / 'transaction.json').exists():
        shutil.rmtree(work)
    print(f'Moved the 4:3 edition and its saves to {GAME_DIR}.', flush=True)


def remove_legacy_installer(ports):
    # The old installer would reinstall the 4:3 edition beside this one.
    payload = ports / LEGACY_PAYLOAD_DIR
    if (payload / 'install.py').is_file() and (payload / 'manifest.json').is_file():
        shutil.rmtree(payload)
        (ports / LEGACY_INSTALLER_LAUNCHER).unlink(missing_ok=True)


def assets(game):
    """The files a player needs from GameMaker's archive."""
    files = {}
    for entry in game.infolist():
        if entry.is_dir() or not entry.filename.startswith('assets/'):
            continue
        name = entry.filename[7:]
        if ('\\' in name or ':' in name or any(p in ('', '.', '..') for p in name.split('/'))
                or (name not in GAME_FILES and not name.startswith('data/')) or name in files):
            raise ValueError(f'Unexpected asset path: {name}')
        files[name] = entry
    missing = GAME_FILES - files.keys()
    if missing:
        raise ValueError(f'Incomplete game. Missing {sorted(missing)}.')
    return files


def unpack(upstream_path, stage, work, version, patch):
    """Write the game's folder from the PortMaster package. `patch` turns its game file into ours."""
    def write(name, data):
        target = stage / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
        target.chmod(0o755 if name == 'tools/splash' else 0o644)

    port = work / 'original.port'
    with ZipFile(upstream_path) as upstream:
        for name in PACKAGE_FILES:
            write(name, upstream.read('zeldadoi/' + name))
        with upstream.open('zeldadoi/zeldadoi.port') as source, port.open('wb') as target:
            shutil.copyfileobj(source, target)
    with ZipFile(port) as game:
        files = assets(game)
        patched = patch(game.read(files.pop('game.droid')))
        for name, entry in files.items():
            write('game/' + name, game.read(entry))
    port.unlink()
    write('game/data.win', gmrunner.adapt(patched))
    write('game/gmrunner.ini', gmrunner.CONFIG)
    # The start screens read the version as a file bundled with the game.
    write('game/patch-version.txt', (version + '\n').encode())
    return patched


def remove_old_player(destination, keep):
    for name in OLD_PLAYER:
        path = destination / name
        if name in keep:
            continue
        if path.is_dir():
            shutil.rmtree(path)
        else:
            path.unlink(missing_ok=True)


def install(ports, upstream_path=None, refresh=True):
    ports = ports.resolve()
    ports.mkdir(parents=True, exist_ok=True)
    destination = ports / GAME_DIR
    legacy = prepare_legacy(ports)
    ensure_game_stopped(destination)
    manifest = json.loads((ROOT / 'manifest.json').read_text())
    delta = (ROOT / 'patches/game.droid.bsdiff').read_bytes()
    verify(delta, manifest['patch_sha256'], 'Patch')
    player = (ROOT / PLAYER).read_bytes()
    verify(player, manifest['player_sha256'], 'Player')

    def patch(original):
        verify(original, manifest['original_game_sha256'], 'Original game')
        patched = apply_patch(original, delta, manifest['patched_game_size'])
        verify(patched, manifest['patched_game_sha256'], 'Patched game')
        return patched

    with tempfile.TemporaryDirectory(prefix='.doi-install-', dir=ports) as temporary:
        work = Path(temporary)
        if upstream_path is None:
            print('Downloading the official PortMaster package (44 MiB)...', flush=True)
            upstream_path = work / 'upstream.zip'
            req = urllib.request.Request(manifest['upstream_url'], headers={'User-Agent': 'DOI-Beyond-Installer/' + manifest['version']})
            with urllib.request.urlopen(req, timeout=60) as response, upstream_path.open('wb') as output:
                shutil.copyfileobj(response, output)
        verify(upstream_path.read_bytes(), manifest['upstream_sha256'], 'PortMaster package')
        print('Applying the patch...', flush=True)
        stage = work / GAME_DIR
        patched = unpack(upstream_path, stage, work, manifest['version'], patch)
        (stage / PLAYER).write_bytes(player)
        (stage / PLAYER).chmod(0o755)
        for name in ('gameinfo.xml', 'README.md', 'controller.py', 'updater.py', 'install.py', 'gmrunner.py'):
            shutil.copyfile(ROOT / name, stage / name)
        for source in (ROOT / 'license').iterdir():
            shutil.copyfile(source, stage / 'license' / source.name)
        (stage / 'patch-version.txt').write_text(manifest['version'] + '\n')
        # An update from inside the game of a release before 2.3.0 is run by that release. It checks
        # the game in this archive and needs gmloader.json to recover from a power loss.
        # The launcher removes both.
        keep = ()
        if not refresh and (destination / 'gmloader.json').is_file():
            keep = ('zeldadoi.port', 'gmloader.json')
            with ZipFile(stage / 'zeldadoi.port', 'w', ZIP_DEFLATED) as archive:
                archive.writestr('assets/game.droid', patched)
        backup_saves(legacy or destination, work, manifest['save_schema'])
        (stage / 'save-schema.txt').write_text(str(manifest['save_schema']) + '\n')
        staged_launcher = work / LAUNCHER
        shutil.copyfile(ROOT / LAUNCHER, staged_launcher)
        staged_launcher.chmod(0o755)
        print('Installing files and keeping existing saves...', flush=True)
        if legacy:
            finish_legacy(ports, legacy)
        destination.mkdir(exist_ok=True)
        for source in sorted(stage.rglob('*')):
            if source.is_file():
                target = destination / source.relative_to(stage)
                target.parent.mkdir(parents=True, exist_ok=True)
                source.replace(target)
        staged_launcher.replace(ports / LAUNCHER)
        remove_old_player(destination, keep)
    remove_legacy_installer(ports)
    if refresh:
        refresh_artwork(ports)
    print('Installation complete. Launch Zelda Dungeons of Infinity and Beyond from Ports.', flush=True)


def main():
    parser = argparse.ArgumentParser(description='Install the Dungeons of Infinity and Beyond patch on ROCKNIX.')
    parser.add_argument('--ports-dir', type=Path, required=True)
    parser.add_argument('--upstream-zip', type=Path, help='Use a previously downloaded official PortMaster ZIP.')
    parser.add_argument('--no-refresh', action='store_true', help='Skip the local EmulationStation metadata update.')
    args = parser.parse_args()
    try:
        install(args.ports_dir, args.upstream_zip, not args.no_refresh)
    except (OSError, ValueError, RuntimeError) as error:
        print(f'Installation failed: {error}', file=sys.stderr, flush=True)
        return 1
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
