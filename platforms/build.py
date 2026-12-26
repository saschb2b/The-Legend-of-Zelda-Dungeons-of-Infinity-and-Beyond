#!/usr/bin/env python3
"""Builds the package of a platform around the program in engine/ into dist/. engine/docs/PLATFORMS.md describes the packages.

  python3 platforms/build.py android|handheld|ios|linux|macos|switch|web|windows [--version X.Y.Z[-beta.N|-rc.N]] [--program FILE]

The compilers are Docker images, made from platforms/docker. JOBS=3 leaves them three processors and 4 GB of memory. Only the apps for
macOS and iOS are made by the Mac on which this runs, the latter with Xcode. Nobody has signed the app for Android yet, see
platforms/apk/sign.sh, and that for iOS is signed by whoever installs it.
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
import time
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

ROOT = Path(__file__).resolve().parents[1]
HERE = ROOT / 'platforms'
WORK = ROOT / '.build/packages'
DIST = ROOT / 'dist'
NAME = 'Dungeons-of-Infinity-and-Beyond'
TITLE = 'Dungeons of Infinity and Beyond'
PACKAGE = 'io.github.saschb2b.beyond'
PACK_INSIDE = '-DBEYOND_PACK=/out/beyond.pack'


def run(*command):
    subprocess.run([str(part) for part in command], check=True)


def image(target):
    """Not its name but its ID, because another checkout on this computer may give the name to its own one."""
    command = 'docker', 'build', '--quiet', '-t', f'doi-beyond-{target}', '-f', HERE / f'docker/{target}.Dockerfile', HERE / 'docker'
    return subprocess.run(command, check=True, stdout=subprocess.PIPE, text=True).stdout.strip()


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


def licenses(system):
    """Ours, and those of what the program contains, as one text for the player. Some systems have more inside than others."""
    here = HERE / 'licenses'
    about = here / 'dungeonsofinfinity.txt'
    texts = [ROOT / 'LICENSE', about, *(file for file in sorted(here.glob('*.txt')) if file != about), *sorted((here / system).glob('*.txt'))]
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
    """The same as one number with two digits for each of them."""
    major, minor, patch, last = numbers(version)
    return ((major * 100 + minor) * 100 + patch) * 100 + last


def write_zip(target, files):
    """`files` has a path or a text for each name. Programs of Linux and macOS and shell scripts can be started. The same files always give
    the same package."""
    target.parent.mkdir(parents=True, exist_ok=True)
    with ZipFile(target, 'w') as package:
        for name, content in files.items():
            data = content.read_bytes() if isinstance(content, Path) else content.encode()
            entry = ZipInfo(name, (2026, 1, 1, 0, 0, 0))
            entry.create_system = 3
            entry.compress_type = ZIP_DEFLATED
            starts = data.startswith((b'\x7fELF', b'\xca\xfe\xba\xbe', b'\xcf\xfa\xed\xfe', b'#!'))
            entry.external_attr = (stat.S_IFREG | (0o755 if starts else 0o644)) << 16
            package.writestr(entry, data, compresslevel=9)
    return finished(target)


def result_of(work, target):
    """What a command in a container has left in this folder."""
    target.parent.mkdir(parents=True, exist_ok=True)
    return finished((work / 'result').replace(target))


def finished(target):
    size = sum(file.stat().st_size for file in (target, *target.rglob('*')) if file.is_file())
    print(f'{target.relative_to(ROOT) if target.is_relative_to(ROOT) else target}: {size / 1e6:.1f} MB')
    return target


# Handhelds with PortMaster

PORT = 'dungeonsofinfinityandbeyond'


def handheld(version, program=None, out=DIST):
    """A port as PortMaster installs it, https://portmaster.games/contribute/porting/packaging/: a start script and a folder."""
    here = HERE / 'handheld'
    if not program:
        program = compile('handheld', version, PACK_INSIDE, '-DCMAKE_TOOLCHAIN_FILE=/opt/toolchain.cmake',
                          '-DBEYOND_SCRIPT_OPTIONS=-Os',  # half as large and as fast
                          "-DCMAKE_EXE_LINKER_FLAGS='-static-libstdc++ -static-libgcc -no-pie'",
                          after='aarch64-linux-gnu-strip -g /out/beyond', touch=False)
        oldest = json.loads((here / 'port.json').read_text())['attr']['min_glibc']
        check_needs(program, {'libc.so.6', 'libm.so.6', 'libdl.so.2', 'libpthread.so.0', 'librt.so.1', 'libSDL2-2.0.so.0',
                              'ld-linux-aarch64.so.1'}, int(oldest.removeprefix('2.')))
    files = {'beyond.aarch64': program, f'{PORT}.md': here / 'README.md'}
    files.update({name: here / name for name in ('port.json', 'gameinfo.xml', 'cover.jpg', 'screenshot.jpg')})
    files[f'licenses/LICENSE.{PORT}.txt'] = ROOT / 'LICENSE'
    for file in sorted((HERE / 'licenses').glob('*.txt')):
        if file.stem != 'sdl2':  # every system brings its own
            files[f'licenses/LICENSE.{file.name}'] = file
    return write_zip(out / f'{NAME}-PortMaster.zip', {
        f'{TITLE}.sh': here / f'{TITLE}.sh', **{f'{PORT}/{name}': content for name, content in files.items()}})


# PCs

def linux(version, program=None, out=DIST):
    if not program:
        program = compile('linux', version, PACK_INSIDE, '-DCMAKE_PREFIX_PATH=/opt/sdl2',
                          "-DCMAKE_EXE_LINKER_FLAGS='-static-libstdc++ -static-libgcc -no-pie'",  # file managers do not start a PIE
                          after='strip -g /out/beyond')  # keeps the names of the functions, which say where it hangs or crashes
        check_needs(program, {'libc.so.6', 'libm.so.6', 'libdl.so.2', 'libpthread.so.0', 'librt.so.1', 'ld-linux-x86-64.so.2'}, 31)
    return app_image(program, out)


def app_image(program, out):
    """A single file that starts like a program. In it is a folder with this one, and beside it what file managers and launchers read."""
    work = WORK / 'linux/image'
    shutil.rmtree(work, ignore_errors=True)
    folder = work / 'folder'
    folder.mkdir(parents=True)
    shutil.copy(program, folder / TITLE)
    (folder / 'AppRun').symlink_to(TITLE)
    for file in ('beyond.desktop', 'beyond.png'):
        shutil.copy(HERE / 'linux' / file, folder / file.replace('beyond', PACKAGE))
    (folder / '.DirIcon').symlink_to(f'{PACKAGE}.png')
    (folder / 'LICENSE.txt').write_text(licenses('linux'))
    shutil.copy(HERE / 'recomplauncher.json', folder)
    in_container('linux', work, 'sh', '-ec', """
        chmod -R u=rwX,go=rX /out/folder
        mksquashfs /out/folder /out/files -all-root -comp zstd -Xcompression-level 22 -quiet -no-progress
        cat /opt/runtime /out/files > /out/result
        chmod 755 /out/result""")
    return result_of(work, out / f'{NAME}-Linux.AppImage')


def windows(version, program=None, out=DIST):
    if not program:
        program = compile('windows', version, PACK_INSIDE, '-DCMAKE_TOOLCHAIN_FILE=/opt/toolchain.cmake', '-DCMAKE_PREFIX_PATH=/opt/sdl2',
                          "-DCMAKE_EXE_LINKER_FLAGS='-static -mwindows /out/resources.o'", result='beyond.exe',
                          # CMake does not know that the program needs the resources, so it always has to be linked anew
                          before='rm -f /out/beyond.exe\nx86_64-w64-mingw32-windres --include-dir /source/platforms/windows '
                                 f'-DNUMBERS={",".join(map(str, numbers(version)))} -DVERSION={version} '
                                 '/source/platforms/windows/beyond.rc /out/resources.o',
                          after='x86_64-w64-mingw32-strip /out/beyond.exe')
    write_zip(out / f'{NAME}-Windows.zip', {
        f'{TITLE}.exe': program, 'LICENSE.txt': licenses('windows'), 'recomplauncher.json': HERE / 'recomplauncher.json'})
    return setup(version, program, out)


def setup(version, program, out):
    work = WORK / 'windows/setup'
    work.mkdir(parents=True, exist_ok=True)
    shutil.copy(program, work / f'{TITLE}.exe')
    (work / 'LICENSE.txt').write_text(licenses('windows'))
    in_container('windows', work, 'makensis', '-V2', '-WX', '-DFILES=/out', f'-DVERSION={version}', f'-DNUMBERS={".".join(map(str, numbers(version)))}',
                 '/source/platforms/windows/setup.nsi')
    return result_of(work, out / f'{NAME}-Windows-Setup.exe')


OLDEST_MACOS = '10.15'


def macos(version, program=None, out=DIST):
    """The picture of a disk. Its window shows the app and beside it the folder for apps, onto which the player drags it."""
    disk = WORK / 'macos/disk'
    shutil.rmtree(disk, ignore_errors=True)
    app = disk / f'{TITLE}.app'
    for folder in ('MacOS', 'Resources'):
        (app / 'Contents' / folder).mkdir(parents=True)
    shutil.copy(program or compile_on_mac(version), app / 'Contents/MacOS' / TITLE)
    shutil.copy(HERE / 'macos/beyond.icns', app / 'Contents/Resources')
    (app / 'Contents/Info.plist').write_bytes(plistlib.dumps({
        'CFBundleName': TITLE, 'CFBundleExecutable': TITLE, 'CFBundleIdentifier': PACKAGE, 'CFBundleIconFile': 'beyond', 'CFBundlePackageType': 'APPL',
        'CFBundleShortVersionString': version, 'CFBundleVersion': str(one_number(version)), 'LSMinimumSystemVersion': OLDEST_MACOS,
        'LSApplicationCategoryType': 'public.app-category.games', 'LSSupportsGameMode': True, 'NSHighResolutionCapable': True}))
    run('codesign', '--force', '--sign', '-', app)  # no Mac with Apple's processor starts a program without a signature. This one names nobody
    (disk / 'Applications').symlink_to('/Applications')
    (disk / 'LICENSE.txt').write_text(licenses('macos'))
    for file, name in {'How to open it.txt': 'How to open it.txt', 'window': '.DS_Store'}.items():
        shutil.copy(HERE / 'macos' / file, disk / name)
    out.mkdir(parents=True, exist_ok=True)
    image = out / f'{NAME}-macOS.dmg'
    for again in (4, 3, 2, 1, 0):
        try:
            run('hdiutil', 'create', '-volname', TITLE, '-srcfolder', disk, '-fs', 'HFS+', '-format', 'UDZO', '-ov', image)
            break
        except subprocess.CalledProcessError:  # "Resource busy": another program of the Mac looks into the new disk
            if not again:
                raise
            time.sleep(5)
    return finished(image)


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


# iPhone and iPad

OLDEST_IOS = '14.0'


def ios(version, program=None, out=DIST, sdk='iphoneos'):
    """The app for SideStore and AltStore, a ZIP with the folder Payload. They sign it in the name of their player. With the SDK
    `iphonesimulator` it runs in the Simulator of a Mac with Apple's processor."""
    program = program or compile_for_ios(version, sdk)
    payload = WORK / sdk / 'Payload'
    app = payload / f'{TITLE}.app'
    shutil.rmtree(payload, ignore_errors=True)
    app.mkdir(parents=True)
    shutil.copy(program, app / TITLE)
    (app / 'licenses.txt').write_text(licenses('ios'))
    more = WORK / sdk / 'icon.plist'  # what the icons, which are in several sizes now, are called in the Info.plist
    run('xcrun', 'actool', HERE / 'ios/Assets.xcassets', '--compile', app, '--platform', sdk, '--minimum-deployment-target', OLDEST_IOS,
        '--target-device', 'iphone', '--target-device', 'ipad', '--app-icon', 'AppIcon', '--output-partial-info-plist', more, '--errors', '--warnings')
    every_way = [f'UIInterfaceOrientation{way}' for way in ('Portrait', 'PortraitUpsideDown', 'LandscapeLeft', 'LandscapeRight')]
    (app / 'Info.plist').write_bytes(plistlib.dumps({
        'CFBundleName': TITLE, 'CFBundleDisplayName': TITLE, 'CFBundleExecutable': TITLE, 'CFBundleIdentifier': PACKAGE, 'CFBundlePackageType': 'APPL',
        'CFBundleInfoDictionaryVersion': '6.0', 'CFBundleShortVersionString': version, 'CFBundleVersion': str(one_number(version)),
        'CFBundleSupportedPlatforms': ['iPhoneOS' if sdk == 'iphoneos' else 'iPhoneSimulator'], 'MinimumOSVersion': OLDEST_IOS, 'LSRequiresIPhoneOS': True,
        'UIDeviceFamily': [1, 2], 'UIRequiredDeviceCapabilities': ['arm64', 'opengles-2'], 'LSApplicationCategoryType': 'public.app-category.games',
        'UILaunchScreen': {'UIColorName': 'Background'}, 'UIStatusBarHidden': True, 'UIRequiresFullScreen': True,
        'UISupportedInterfaceOrientations': [way for way in every_way if not way.endswith('Down')], 'UISupportedInterfaceOrientations~ipad': every_way,
        'UIFileSharingEnabled': True, 'LSSupportsOpeningDocumentsInPlace': True,  # the player finds the saves in the app Files
        'UIApplicationSupportsIndirectInputEvents': True, 'GCSupportsControllerUserInteraction': True,
        'LSSupportsGameMode': True, 'GCSupportsGameMode': True,  # controllers answer faster then. The second one is for the first versions of iOS 18
        'CADisableMinimumFrameDurationOnPhone': True,  # without it an iPhone whose display has 120 Hz shows 60 pictures
        'NSAppTransportSecurity': {'NSAllowsLocalNetworking': True}, 'ITSAppUsesNonExemptEncryption': False, **plistlib.loads(more.read_bytes())}))
    run('codesign', '--force', '--sign', '-', app)
    if sdk != 'iphoneos':
        return app
    write_zip(out / f'{NAME}-iOS.ipa', {file.relative_to(payload.parent).as_posix(): file for file in sorted(app.rglob('*')) if file.is_file()})
    return finished(out / f'{NAME}-iOS.ipa')


def compile_for_ios(version, sdk):
    out = WORK / sdk
    phone = ('-DCMAKE_SYSTEM_NAME=iOS', f'-DCMAKE_OSX_SYSROOT={sdk}', '-DCMAKE_OSX_ARCHITECTURES=arm64', f'-DCMAKE_OSX_DEPLOYMENT_TARGET={OLDEST_IOS}',
             '-DCMAKE_MACOSX_BUNDLE=OFF')
    if not (out / 'sdl2/lib/libSDL2.a').exists():
        # HIDAPI would ask the player for Bluetooth. Controllers come by Apple's own library
        run('env', f'PREFIX={out}/sdl2', 'sh', HERE / 'docker/sdl2.sh', *phone, '-DSDL_HIDAPI=OFF')
    number_anew(out)
    additions(out)
    run('cmake', '-S', ROOT / 'engine', '-B', out, '-DCMAKE_BUILD_TYPE=Release', f'-DBEYOND_VERSION={version}', f'-DBEYOND_PACK={out}/beyond.pack',
        f'-DSDL2_DIR={out}/sdl2/lib/cmake/SDL2', *phone)
    run('cmake', '--build', out, '--target', 'beyond', '-j', os.cpu_count())
    run('strip', '-S', out / 'beyond')
    return out / 'beyond'


# Nintendo's Switch

def switch(version, program=None, out=DIST):
    """`program` is beyond.elf. Beside it beyond.nacp has the name and the version for the menu. The player gets a single file, so the
    licences are in it."""
    program = program or compile('switch', version, PACK_INSIDE, '-DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake', result='beyond.elf',
                                 after='cmake --build /out --target beyond_nro', touch=False)
    work = WORK / 'switch/file'
    (work / 'inside').mkdir(parents=True, exist_ok=True)
    (work / 'inside/LICENSE.txt').write_text(licenses('switch'))
    shutil.copy(program, work / 'beyond.elf')
    shutil.copy(program.with_name('beyond.nacp'), work)
    in_container('switch', work, '/opt/devkitpro/tools/bin/elf2nro', '/out/beyond.elf', '/out/result', '--nacp=/out/beyond.nacp',
                 '--icon=/source/platforms/switch/icon.jpg', '--romfsdir=/out/inside')
    return result_of(work, out / f'{NAME}-Switch.nro')


# Android

ABIS = ('arm64-v8a', 'x86_64')


def android(version, program=None, out=DIST):
    """`program` is a folder with lib/ABI/libmain.so, lib/ABI/libSDL2.so and assets/beyond.pack."""
    app = program or compile_app(version)
    (app / 'assets/licenses.txt').write_text(licenses('android'))
    in_container('android', app, 'sh', '/source/platforms/apk/make.sh', version, one_number(version))
    out.mkdir(parents=True, exist_ok=True)
    return finished((app / 'app.apk').replace(out / f'{NAME}-Android-unsigned.apk'))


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


def web(version, program=None, out=DIST):
    """The page with the game (platforms/browser). It needs nothing from outside its folder but the original game. `program` is beyond.js,
    with beyond.wasm and beyond.pack beside it."""
    program = program or compile('web', version, '-DCMAKE_TOOLCHAIN_FILE=/emsdk/upstream/emscripten/cmake/Modules/Platform/Emscripten.cmake',
                                 "-DCMAKE_EXE_LINKER_FLAGS='-sEXPORTED_RUNTIME_METHODS=FS,callMain'", result='beyond.js')
    # The page asks for these ones with the hash of everything behind their name (offline.js). The names of the others stay as they are.
    ours = ['beyond.js', 'beyond.wasm', 'beyond.pack', 'page.js', 'original.js', 'statistics.js', 'page.css', 'scene.png', 'title.png']
    others = ['app.webmanifest', 'icon-192.png', 'icon-512.png', 'licenses.txt']
    page = out / 'web'
    shutil.rmtree(page, ignore_errors=True)
    shutil.copytree(HERE / 'browser', page)
    for file in (*(program.with_name(part) for part in ours[:3]), ROOT / 'game/setup/scene.png', ROOT / 'game/setup/title.png', ROOT / 'web/statistics.js'):
        shutil.copy(file, page)
    (page / 'licenses.txt').write_text(licenses('web'))
    digest = hashlib.sha256(version.encode())
    for file in sorted(page.iterdir()):
        digest.update(file.read_bytes())
    build = digest.hexdigest()[:16]
    places = {'HASH': build, 'NAME': TITLE, 'VERSION': version, 'HOME': HOME,
              'FILES': json.dumps(['./', *(f'{part}?{build}' for part in ours), *others])}
    for file in ('index.html', 'page.css', 'offline.js', 'app.webmanifest'):
        text = (page / file).read_text()
        (page / file).write_text(re.sub('@@([A-Z]+)@@', lambda place: places[place[1]], text))
    return finished(page)


TARGETS = {'android': android, 'handheld': handheld, 'ios': ios, 'linux': linux, 'macos': macos, 'switch': switch, 'web': web, 'windows': windows}


def version(text):
    if not re.fullmatch(r'(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)(-(beta|rc)\.[1-9]\d*)?', text):
        raise argparse.ArgumentTypeError('expected three numbers, such as 3.0.0, and 3.0.0-beta.1 or 3.0.0-rc.1 for a pre-release')
    return text


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('target', choices=TARGETS)
    parser.add_argument('--version', type=version, default='0.0.0', help='0.0.0 if it is not given')
    parser.add_argument('--program', type=Path, help='take this program instead of building one')
    parser.add_argument('--simulator', action='store_true', help='with ios: the app for the Simulator of this Mac, in .build/packages/iphonesimulator')
    args = parser.parse_args()
    TARGETS[args.target](args.version, args.program, **({'sdk': 'iphonesimulator'} if args.simulator else {}))


if __name__ == '__main__':
    main()
