#!/usr/bin/env python3
"""Builds the package of a platform around the program in engine/ into dist/. engine/docs/PLATFORMS.md describes the packages.

  python3 platforms/build.py android|handheld|linux|macos|web|web-beta|windows [--trial] [--version X.Y.Z[-beta.N|-rc.N]] [--program FILE]

A trial is for a device of one's own: it has another name, another folder and other saves than the game itself, and lies in dist/trial/.
web-beta is the page that lies beside the game on the website for whoever wants to play the next version early (site.py).
The compilers are Docker images, made from platforms/docker. JOBS=3 leaves them three processors and 4 GB of memory. Only the app for
macOS is made by the Mac on which this runs. Nobody has signed the app for Android yet, see platforms/apk/sign.sh.
"""
import argparse
import hashlib
import json
import os
import plistlib
import re
import shutil
import stat
import struct
import subprocess
import sys
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

ROOT = Path(__file__).resolve().parents[1]
HERE = ROOT / 'platforms'
WORK = ROOT / '.build/packages'
DIST = ROOT / 'dist'
NAME = 'Dungeons-of-Infinity-and-Beyond'
TITLE = 'Dungeons of Infinity and Beyond'
TRIAL = 'Beyond Trial'
BETA = 'Beyond Beta'
PACKAGE = 'io.github.saschb2b.beyond'
PACK_INSIDE = '-DBEYOND_PACK=/out/beyond.pack'


def run(*command):
    subprocess.run([str(part) for part in command], check=True)


def image(target):
    name = f'doi-beyond-{target}'
    run('docker', 'build', '--quiet', '-t', name, '-f', HERE / f'docker/{target}.Dockerfile', HERE / 'docker')
    return name


def in_container(target, out, *command):
    """Runs a command in the image of this target. It reads this checkout as /source and can only write to `out`, as /out. Where a
    tool writes a date, it is always the same one."""
    jobs = os.environ.get('JOBS')
    limits = ('--cpus', jobs, '--memory', '4g') if jobs else ()
    run('docker', 'run', '--rm', '--network', 'none', *limits, '--user', f'{os.getuid()}:{os.getgid()}', '-e', 'SOURCE_DATE_EPOCH=1767225600',
        '-v', f'{ROOT}:/source:ro', '-v', f'{out}:/out', image(target), 'nice', *command)


def additions(out, touch=True):
    """beyond.pack with our additions. A device without a touch screen needs none of its buttons."""
    game = ROOT / 'game'
    if not touch:
        game = out / 'game'
        shutil.rmtree(game, ignore_errors=True)
        shutil.copytree(ROOT / 'game', game, ignore=shutil.ignore_patterns('scripts', 'touch'))
        listed = game / 'additions.txt'
        listed.write_text(re.sub(r'(?m)^file touch/.*\n', '', listed.read_text()))
    run(sys.executable, ROOT / 'engine/tools/additions.py', game, out / 'beyond.pack')


def number_anew(out):
    """The compiler of the scripts remembers the numbers that names got in earlier builds. With them the same source would not give the
    same program as in an empty folder."""
    for name in ('numbers.json', 'made.txt'):
        (out / 'scripts' / name).unlink(missing_ok=True)


def compile(target, version, *options, folder='', result='beyond', before='', after='', touch=True):
    """The program from engine/ and game/ alone, and beside it beyond.pack with our additions."""
    out = WORK / target / folder
    out.mkdir(parents=True, exist_ok=True)
    number_anew(out)
    additions(out, touch)
    jobs = os.environ.get('JOBS') or len(os.sched_getaffinity(0))
    in_container(target, out, 'sh', '-ec', '\n'.join((
        before, f'cmake -S /source/engine -B /out -DCMAKE_BUILD_TYPE=Release -DBEYOND_VERSION={version} {" ".join(options)}',
        f'cmake --build /out --target beyond -- -j{jobs}', after)))
    return out / result


def needs(program):
    """The libraries that a Linux program asks for, and the newest glibc of its functions as the number after 2."""
    data = program.read_bytes()
    table, size, count = *struct.unpack_from('<Q', data, 32), *struct.unpack_from('<2H', data, 54)
    segments = [struct.unpack_from('<2I6Q', data, table + size * index) for index in range(count)]
    start, length = next((offset, file) for kind, _, offset, _, _, file, *_ in segments if kind == 2)
    dynamic = list(struct.iter_unpack('<qQ', data[start:start + length]))
    address = next(value for tag, value in dynamic if tag == 5)
    names = next(address - virtual + offset for kind, _, offset, virtual, _, file, *_ in segments
                 if kind == 1 and virtual <= address < virtual + file)
    return ({data[names + value:data.index(b'\0', names + value)].decode() for tag, value in dynamic if tag == 1},
            max(int(minor) for minor in re.findall(rb'\0GLIBC_2\.(\d+)', data)))


def licenses(system=''):
    """Ours, and those of what the program contains, as one text for the player. Some systems have more inside than others."""
    texts = [ROOT / 'LICENSE', HERE / 'licenses.txt', *HERE.glob(f'licenses-{system}.txt')]
    return '\n\n'.join(text.read_text() for text in texts)


def check_needs(program, libraries, glibc):
    asked, newest = needs(program)
    if asked - libraries:
        raise SystemExit(f'{program.name} asks for {", ".join(sorted(asked - libraries))}. Not every system has that.')
    if newest > glibc:
        raise SystemExit(f'{program.name} asks for glibc 2.{newest}. Some systems have 2.{glibc}.')


def numbers(version):
    """The version for a system that only knows numbers. The last one is N for a beta.N, 50 + N for an rc.N and 99 for the release itself."""
    first, _, stage = version.partition('-')
    kind, _, count = stage.partition('.')
    result = [*map(int, first.split('.')), {'': 99, 'beta': 0, 'rc': 50}[kind] + int(count or 0)]
    if max(result[1:]) > 99 or kind and int(count) > 48:
        raise SystemExit(f'{version} does not fit into the number that Android compares. A part of it has two digits there, and a stage ends at 48.')
    return result


def one_number(version):
    """The same as one number with two digits for each of them. Up to version 2.2.4, which had 20204, they had no last one."""
    major, minor, patch, last = numbers(version)
    return ((major * 100 + minor) * 100 + patch) * 100 + last


def write_zip(target, files):
    """`files` has a path or a text for each name. A name that ends with a slash is an empty folder. Programs of Linux and macOS and shell
    scripts can be started. The same files always give the same package."""
    target.parent.mkdir(parents=True, exist_ok=True)
    with ZipFile(target, 'w') as package:
        for name, content in files.items():
            data = content.read_bytes() if isinstance(content, Path) else content.encode()
            entry = ZipInfo(name, (2026, 1, 1, 0, 0, 0))
            entry.create_system = 3
            entry.compress_type = ZIP_DEFLATED
            starts = data.startswith((b'\x7fELF', b'\xca\xfe\xba\xbe', b'#!'))
            entry.external_attr = (stat.S_IFREG | (0o755 if starts else 0o644)) << 16
            if entry.is_dir():
                entry.external_attr = (stat.S_IFDIR | 0o755) << 16 | 0x10  # the second for Windows
            package.writestr(entry, data, compresslevel=9)
    return finished(target)


def release(target):
    """A file of a release has its checksum beside it."""
    digest = hashlib.sha256(target.read_bytes()).hexdigest()
    target.with_name(target.name + '.sha256').write_text(f'{digest}  {target.name}\n')
    return target


def finished(target):
    size = sum(file.stat().st_size for file in (target, *target.rglob('*')) if file.is_file())
    print(f'{target.relative_to(ROOT) if target.is_relative_to(ROOT) else target}: {size / 1e6:.1f} MB')
    return target


# Handhelds with PortMaster

LAUNCHER = 'Zelda Dungeons of Infinity and Beyond.sh'
PORTMASTER = {
    'upstream_url': 'https://github.com/PortsMaster-MV/PortMaster-MV-New/releases/download/2024-12-03_1532/zeldadoi.zip',
    'upstream_sha256': 'cf13009f3f8f5578a17ca4a45de051ea1315280037f01434c187ebc9d9e91353',
}
ORIGINAL_GAME = ('d1c7f76420650d27d1abd6003657e81841efe5c28d35f012166a3ec4b981c047', 5048816)
# Up to version 2.2.4 the game brought itself up to date with a script that refuses a package without these files.
FOR_OLD_VERSIONS = ('controller.py', 'updater.py', 'patches/game.droid.bsdiff')
OLD_LIMIT, OLD_LIMIT_UNPACKED = 8 << 20, 32 << 20


def handheld(version, program=None, out=DIST, trial=False):
    built = not program
    if built:
        program = compile('handheld', version, PACK_INSIDE, '-DCMAKE_TOOLCHAIN_FILE=/opt/toolchain.cmake',
                          # OLD_LIMIT needs a small program. With -Os the scripts are half as large and as fast. The rest leaves out
                          # what nobody calls, and the tables for exceptions, which the engine does not have, and for other addresses
                          '-DBEYOND_SCRIPT_OPTIONS=-Os',
                          "-DCMAKE_CXX_FLAGS='-ffunction-sections -fno-asynchronous-unwind-tables -fno-unwind-tables -fno-pie'",
                          "-DCMAKE_EXE_LINKER_FLAGS='-static-libstdc++ -static-libgcc -no-pie -Wl,--gc-sections'",
                          after='aarch64-linux-gnu-strip /out/beyond', touch=False)
        # ArkOS has the oldest glibc, 2.30.
        check_needs(program, {'libc.so.6', 'libm.so.6', 'libdl.so.2', 'libpthread.so.0', 'librt.so.1', 'libSDL2-2.0.so.0',
                              'ld-linux-aarch64.so.1'}, 30)
    if trial:
        return write_zip(out / 'Beyond-Trial-Handheld.zip', {
            f'{TRIAL}.sh': trial_launcher(), 'beyond-trial/beyond.aarch64': program, 'beyond-trial/savedata/': '',
            'beyond-trial/LICENSE.txt': licenses()})
    note = '# Not used. Versions up to 2.2.4 only accept an update that has a file of this name.\n'
    old_game, old_size = ORIGINAL_GAME  # the changes are in the program now, the game file stays the original
    manifest = {'version': version, 'program_sha256': hashlib.sha256(program.read_bytes()).hexdigest(), **PORTMASTER,
                'original_game_sha256': old_game, 'patched_game_sha256': old_game, 'patched_game_size': old_size,
                'patch_sha256': hashlib.sha256(note.encode()).hexdigest()}
    files = {'install.py': HERE / 'handheld/install.py', LAUNCHER: HERE / 'handheld' / LAUNCHER, 'beyond.aarch64': program,
             'cover.png': HERE / 'handheld/cover.png', 'gameinfo.xml': HERE / 'handheld/gameinfo.xml',
             'README.md': ROOT / 'README.md', 'LICENSE': licenses(), 'manifest.json': json.dumps(manifest, indent=2) + '\n',
             **{name: note for name in FOR_OLD_VERSIONS}}
    package = write_zip(out / f'{NAME}-v{version}-Patch-Installer.zip',
                        {'Install ' + LAUNCHER: HERE / 'handheld' / ('Install ' + LAUNCHER),
                         **{'zeldadoi-beyond-installer/' + name: content for name, content in files.items()}})
    if built:  # The same content, packed as well as this kind of ZIP can be
        in_container('handheld', out, 'advzip', '--recompress', '--shrink-insane', '--quiet', f'/out/{package.name}')
    with ZipFile(package) as archive:
        unpacked = sum(entry.file_size for entry in archive.infolist())
    for size, limit, how in ((package.stat().st_size, OLD_LIMIT, ''), (unpacked, OLD_LIMIT_UNPACKED, ' unpacked')):
        if size > limit:
            raise SystemExit(f'{package.name} is {size - limit:,} bytes too large. Versions up to 2.2.4 take no update of more than {limit >> 20} MiB{how}.')
        print(f'{limit - size:,} bytes are left of the {limit >> 20} MiB{how} that versions up to 2.2.4 take.')
    return release(package)


def trial_launcher():
    """The launcher of the game in another folder. log.txt also tells what took how long."""
    text = (HERE / 'handheld' / LAUNCHER).read_text().replace('zeldadoi-beyond', 'beyond-trial')
    return text.replace('\n./beyond.aarch64\n', '\n./beyond.aarch64 --time\n')


# PCs

def linux(version, program=None, out=DIST, trial=False):
    if not program:
        program = compile('linux', version, PACK_INSIDE, '-DCMAKE_PREFIX_PATH=/opt/sdl2',
                          "-DCMAKE_EXE_LINKER_FLAGS='-static-libstdc++ -static-libgcc -no-pie'",  # file managers do not start a PIE
                          after='strip -g /out/beyond')  # keeps the names of the functions, which say where it hangs or crashes
        check_needs(program, {'libc.so.6', 'libm.so.6', 'libdl.so.2', 'libpthread.so.0', 'librt.so.1', 'ld-linux-x86-64.so.2'}, 31)
    return for_pc('Linux', program, '', out, trial)


def windows(version, program=None, out=DIST, trial=False):
    if not program:
        program = compile('windows', version, PACK_INSIDE, '-DCMAKE_TOOLCHAIN_FILE=/opt/toolchain.cmake', '-DCMAKE_PREFIX_PATH=/opt/sdl2',
                          "-DCMAKE_EXE_LINKER_FLAGS='-static -mwindows /out/resources.o'", result='beyond.exe',
                          # CMake does not know that the program needs the resources, so it always has to be linked anew
                          before='rm -f /out/beyond.exe\nx86_64-w64-mingw32-windres --include-dir /source/platforms/windows '
                                 f'-DNUMBERS={",".join(map(str, numbers(version)))} -DVERSION={version} '
                                 '/source/platforms/windows/beyond.rc /out/resources.o',
                          after='x86_64-w64-mingw32-strip /out/beyond.exe')
    return for_pc('Windows', program, '.exe', out, trial)


def for_pc(system, program, ending, out, trial):
    text = licenses(system.lower())
    if trial:  # with savedata/ beside the program it keeps everything there
        return write_zip(out / f'Beyond-Trial-{system}.zip', {
            f'{TRIAL}/{TRIAL}{ending}': program, f'{TRIAL}/savedata/': '', f'{TRIAL}/LICENSE.txt': text})
    return release(write_zip(out / f'{NAME}-{system}.zip', {
        TITLE + ending: program, 'LICENSE.txt': text, 'recomplauncher.json': HERE / 'recomplauncher.json'}))


OLDEST_MACOS = '10.15'


def macos(version, program=None, out=DIST, trial=False):
    if trial:
        raise SystemExit('There are no trials for macOS.')
    app = WORK / f'macos/{TITLE}.app'
    shutil.rmtree(app, ignore_errors=True)
    for folder in ('MacOS', 'Resources'):
        (app / 'Contents' / folder).mkdir(parents=True)
    shutil.copy(program or compile_on_mac(version), app / 'Contents/MacOS' / TITLE)
    shutil.copy(HERE / 'macos/beyond.icns', app / 'Contents/Resources')
    (app / 'Contents/Info.plist').write_bytes(plistlib.dumps({
        'CFBundleName': TITLE, 'CFBundleExecutable': TITLE, 'CFBundleIdentifier': PACKAGE, 'CFBundleIconFile': 'beyond', 'CFBundlePackageType': 'APPL',
        'CFBundleShortVersionString': version, 'CFBundleVersion': str(one_number(version)), 'LSMinimumSystemVersion': OLDEST_MACOS,
        'LSApplicationCategoryType': 'public.app-category.games', 'NSHighResolutionCapable': True}))
    run('codesign', '--force', '--sign', '-', app)  # no Mac with Apple's processor starts a program without a signature. This one names nobody
    files = {f'{app.name}/{file.relative_to(app)}': file for file in sorted(app.rglob('*')) if file.is_file()}
    return release(write_zip(out / f'{NAME}-macOS.zip', {
        **files, 'How to open it.txt': HERE / 'macos/How to open it.txt', 'LICENSE.txt': licenses(), 'recomplauncher.json': HERE / 'recomplauncher.json'}))


def compile_on_mac(version):
    """One program for Apple's processors and Intel's."""
    out = WORK / 'macos'
    both = '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64', f'-DCMAKE_OSX_DEPLOYMENT_TARGET={OLDEST_MACOS}'
    if not (out / 'sdl2/lib/libSDL2.a').exists():
        run('env', f'PREFIX={out}/sdl2', 'sh', HERE / 'docker/sdl2.sh', *both)
    number_anew(out)
    additions(out)
    run('cmake', '-S', ROOT / 'engine', '-B', out, '-DCMAKE_BUILD_TYPE=Release', f'-DBEYOND_VERSION={version}', f'-DBEYOND_PACK={out}/beyond.pack',
        f'-DCMAKE_PREFIX_PATH={out}/sdl2', *both)
    run('cmake', '--build', out, '--target', 'beyond', '-j', os.cpu_count())
    run('strip', '-S', out / 'beyond')  # keeps the names of the functions, too
    return out / 'beyond'


# Android

ABIS = ('arm64-v8a', 'x86_64')
KEY = ROOT / '.build/trial.jks'  # a phone only takes a new trial in the place of the last one if both were signed with the same key


def android(version, program=None, out=DIST, trial=False):
    """`program` is a folder with lib/ABI/libmain.so, lib/ABI/libSDL2.so and assets/beyond.pack."""
    app = program or compile_app(version)
    (app / 'assets/licenses.txt').write_text(licenses())
    in_container('android', app, 'sh', '/source/platforms/apk/make.sh', version, one_number(version), *['trial'] * trial)
    out.mkdir(parents=True, exist_ok=True)
    if not trial:
        return finished((app / 'app.apk').replace(out / 'doi-beyond-installer-unsigned.apk'))
    if not KEY.exists():
        in_container('android', KEY.parent, 'keytool', '-genkeypair', '-keystore', f'/out/{KEY.name}', '-storepass', 'android', '-alias', 'trial',
                     '-keyalg', 'RSA', '-keysize', '2048', '-validity', '10000', '-dname', f'CN={TRIAL}')
    in_container('android', app, '/opt/sdk/tools/apksigner', 'sign', '--ks', f'/source/.build/{KEY.name}', '--ks-pass', 'pass:android',
                 '--out', '/out/signed.apk', '/out/app.apk')
    return finished((app / 'signed.apk').replace(out / 'Beyond-Trial.apk'))


def compile_app(version):
    app = WORK / 'android/app'
    for abi in ABIS:
        folder = app / 'lib' / abi
        folder.mkdir(parents=True, exist_ok=True)
        built = compile('android', version, '-DCMAKE_TOOLCHAIN_FILE=/opt/ndk/build/cmake/android.toolchain.cmake', f'-DANDROID_ABI={abi}',
                        '-DANDROID_PLATFORM=android-24', f'-DSDL2_DIR=/opt/sdl2/{abi}/lib/cmake/SDL2', folder=abi, result='beyond.pack',
                        after=f'for name in /out/libmain.so /opt/sdl2/{abi}/lib/libSDL2.so; do '
                              '/opt/ndk/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip -o /out/stripped-${name##*/} $name; done')
        for name in ('libmain.so', 'libSDL2.so'):
            built.with_name('stripped-' + name).replace(folder / name)
        (app / 'assets').mkdir(exist_ok=True)
        shutil.copy(built, app / 'assets')
    return app


# The browser

HOME = 'https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/'


def web(version, program=None, out=DIST, trial=False):
    return finished(play_page(out / 'web', TRIAL if trial else TITLE, version, program))


def web_beta(version, program=None, out=DIST, trial=False):
    """The same with another name and other saves. It begins with a copy of those that the game itself has (browser/page.js)."""
    return finished(play_page(out / 'web-beta', BETA, version, program, '/doi-beyond-beta-saves'))


def play_page(page, name, version, program, saves='/doi-beyond-saves'):
    """The page with the game (platforms/browser). It needs nothing from outside its folder but the original game. `program` is beyond.js,
    with beyond.wasm and beyond.pack beside it."""
    program = program or compile('web', version, '-DCMAKE_TOOLCHAIN_FILE=/emsdk/upstream/emscripten/cmake/Modules/Platform/Emscripten.cmake',
                                 "-DCMAKE_EXE_LINKER_FLAGS='-sEXPORTED_RUNTIME_METHODS=FS,callMain'", result='beyond.js')
    # The page asks for these ones with the hash of everything behind their name (offline.js). The names of the others stay as they are.
    ours = ['beyond.js', 'beyond.wasm', 'beyond.pack', 'page.js', 'original.js', 'statistics.js', 'page.css', 'scene.png', 'title.png']
    others = ['app.webmanifest', 'icon-192.png', 'icon-512.png', 'licenses.txt']
    shutil.rmtree(page, ignore_errors=True)
    shutil.copytree(HERE / 'browser', page)
    for file in (*(program.with_name(part) for part in ours[:3]), ROOT / 'game/setup/scene.png', ROOT / 'game/setup/title.png', ROOT / 'web/statistics.js'):
        shutil.copy(file, page)
    (page / 'licenses.txt').write_text(licenses('web'))
    digest = hashlib.sha256(f'{name} {version}'.encode())
    for file in sorted(page.iterdir()):
        digest.update(file.read_bytes())
    build = digest.hexdigest()[:16]
    places = {'HASH': build, 'NAME': name, 'VERSION': version, 'SAVES': saves, 'HOME': HOME,
              'FILES': json.dumps(['./', *(f'{part}?{build}' for part in ours), *others])}
    for file in ('index.html', 'page.css', 'offline.js', 'app.webmanifest'):
        text = (page / file).read_text()
        (page / file).write_text(re.sub('@@([A-Z]+)@@', lambda place: places[place[1]], text))
    return page


TARGETS = {'android': android, 'handheld': handheld, 'linux': linux, 'macos': macos, 'web': web, 'web-beta': web_beta, 'windows': windows}


def version(text):
    if not re.fullmatch(r'(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)(-(beta|rc)\.[1-9]\d*)?', text):
        raise argparse.ArgumentTypeError('expected three numbers, such as 3.0.0, and 3.0.0-beta.1 or 3.0.0-rc.1 for a pre-release')
    return text


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('target', choices=TARGETS)
    parser.add_argument('--trial', action='store_true', help='for a device of your own, beside the game that is installed there')
    parser.add_argument('--version', type=version, help='0.0.0 if it is not given, 0.1.0 for a trial')
    parser.add_argument('--program', type=Path, help='take this program instead of building one')
    args = parser.parse_args()
    out = DIST / 'trial' if args.trial else DIST
    TARGETS[args.target](args.version or ('0.1.0' if args.trial else '0.0.0'), args.program, out, args.trial)
    if args.trial:
        shutil.copy(HERE / 'trial.md', out / 'README.md')


if __name__ == '__main__':
    main()
