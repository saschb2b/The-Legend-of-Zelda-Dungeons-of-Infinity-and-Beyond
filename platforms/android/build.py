"""Build the Android app with the Android SDK and JDK 17+."""
import argparse
import bz2
import hashlib
import io
import os
import re
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path
from zipfile import ZipFile

import portable
from installer import install
from platforms import gmrunner
from platforms.android.player import compile_player

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]


def write_delta(stream, manifest, patch, original, zip_size):
    """Emit only patch operations, compatibility offsets and integrity checks."""
    patched = portable.reconstruct(original, manifest, patch)
    stream.write(struct.pack('>q', zip_size))
    stream.write(bytes.fromhex(manifest['upstream_sha256']))
    stream.write(struct.pack('>i', len(original)))
    stream.write(bytes.fromhex(manifest['original_game_sha256']))
    stream.write(struct.pack('>i', len(patched)))
    boundary = 32 + install.read_int(patch[8:16])
    end = boundary + install.read_int(patch[16:24])
    control, diff, extra = (io.BytesIO(bz2.decompress(block)) for block in
                            (patch[32:boundary], patch[boundary:end], patch[end:]))
    count = 0
    while count < len(patched):
        add, copy, seek = (install.read_int(control.read(8)) for _ in range(3))
        stream.write(struct.pack('>iii', add, copy, seek))
        stream.write(diff.read(add))
        stream.write(extra.read(copy))
        count += add + copy
    stream.write(bytes.fromhex(manifest['patched_game_sha256']))
    edits = gmrunner.changes(patched)
    stream.write(struct.pack('>i', len(edits)))
    for offset, value in edits.items():
        stream.write(struct.pack('>i', offset))
        stream.write(struct.pack('<I', value))
    stream.write(hashlib.sha256(gmrunner.adapt(patched)).digest())
    for data in ((manifest['version'] + '\n').encode(), gmrunner.CONFIG):
        stream.write(struct.pack('>i', len(data)))
        stream.write(data)


def version_code(version):
    if not re.fullmatch(r'\d{1,3}\.\d{1,2}\.\d{1,2}', version):
        raise ValueError('Use a stable X.Y.Z patch version.')
    major, minor, patch = map(int, version.split('.'))
    return major * 10000 + minor * 100 + patch


def run(*args):
    subprocess.run(args, check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--upstream-zip', type=Path)
    parser.add_argument('--platform', default='android-36')
    parser.add_argument('--build-tools', default='36.0.0')
    signing = parser.add_mutually_exclusive_group()
    signing.add_argument('--keystore', type=Path, help='Release signing key. Set BEYOND_STORE_PASSWORD.')
    signing.add_argument('--prepare-release', metavar='TAG',
                         help='Prepare the aligned release APK for a separate signing step.')
    parser.add_argument('--alias', default='beyond')
    args = parser.parse_args()
    manifest, patch = portable.payload()
    version = manifest['version']
    if args.prepare_release is not None and args.prepare_release != 'v' + version:
        parser.error(f'Release tag must match installer/manifest.json (v{version}).')
    sdk = Path(os.environ['ANDROID_HOME'])
    tools = sdk / 'build-tools' / args.build_tools
    android = sdk / 'platforms' / args.platform / 'android.jar'
    output = ROOT / '.build/android'
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output) as temp:
        work = Path(temp)
        assets = work / 'assets'
        assets.mkdir()
        with portable.archive(args.upstream_zip, manifest, work) as (port, game):
            original = game.read(portable.assets(game)['game.droid'])
            with (assets / 'patch.bin').open('xb') as data:
                write_delta(data, manifest, patch, original, Path(port.filename).stat().st_size)
        shutil.copyfile(ROOT / 'recompa.json', assets / 'recompa.json')
        sdl = compile_player(work, assets)
        classes = work / 'classes'
        classes.mkdir()
        info = work / 'InstallerInfo.java'
        info.write_text(f'''package io.github.saschb2b.beyond;
final class InstallerInfo {{
    static final String ZIP = "{manifest['upstream_url']}";
    static final String GAME = "game-{version}-{manifest['patched_game_sha256'][:16]}";
}}
''')
        run('javac', '--release', '8', '-Xlint:-options', '-encoding', 'UTF-8', '-cp', android,
            '-d', classes, info, *HERE.glob('*.java'), *sdl)
        run(tools / 'd8', '--release', '--lib', android, '--min-api', '24',
            '--output', work, *classes.rglob('*.class'))
        raw = work / 'unsigned.apk'
        resources = work / 'resources.zip'
        run(tools / 'aapt2', 'compile', '--dir', HERE / 'res', '-o', resources)
        run(tools / 'aapt2', 'link', resources, '--manifest', HERE / 'AndroidManifest.xml', '-I', android,
            '--version-code', str(version_code(version)), '--version-name', version, '-A', assets, '-o', raw)
        with ZipFile(raw, 'a') as package:
            package.write(work / 'classes.dex', 'classes.dex')
            for library in sorted((work / 'lib').glob('*/*.so')):
                package.write(library, library.relative_to(work).as_posix())
        aligned = work / 'aligned.apk'
        run(tools / 'zipalign', '-P', '16', '4', raw, aligned)
        if args.prepare_release is not None:
            print(aligned.replace(output / 'doi-beyond-installer-unsigned.apk'))
            return
        if args.keystore:
            sign = ['--ks', args.keystore, '--ks-key-alias', args.alias, '--ks-pass', 'env:BEYOND_STORE_PASSWORD']
            name = 'doi-beyond-installer.apk'
        else:
            key = output / 'debug.jks'
            if not key.exists():
                run('keytool', '-genkeypair', '-keystore', key, '-storepass', 'android', '-keypass', 'android',
                    '-alias', 'debug', '-keyalg', 'RSA', '-validity', '3650', '-dname', 'CN=Local Debug')
            sign = ['--ks', key, '--ks-pass', 'pass:android']
            name = 'doi-beyond-installer-debug.apk'
        apk = work / name
        run(tools / 'apksigner', 'sign', *sign, '--out', apk, aligned)
        run(tools / 'apksigner', 'verify', apk)
        apk.replace(output / name)
        print(output / name)


if __name__ == '__main__':
    main()
