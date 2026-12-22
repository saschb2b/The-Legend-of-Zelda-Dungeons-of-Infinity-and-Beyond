"""Build the Android game activity's SDL2 and engine libraries."""
import os
import shutil
import subprocess
import tempfile
from pathlib import Path
from zipfile import ZipFile

import portable
from platforms.android import controls
from platforms.build_runner import BUILD, stage

SDL = 'SDL2-2.32.10'
SDL_URL = f'https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/{SDL}.zip'
SDL_SHA = '12b2dc2eb8f2836100a7916b5d394a0c82f1f7e32693f95f98305403af242f08'
NDK = '28.2.13676358'
ABIS = ('arm64-v8a', 'x86_64')


def prepare(work):
    source = stage(work)
    archive = BUILD / (SDL + '.zip')
    if not archive.exists():
        with tempfile.TemporaryDirectory(dir=BUILD) as tmp:
            new = Path(tmp) / archive.name
            portable.download(SDL_URL, new, SDL_SHA)
            new.replace(archive)
    portable.verify_file(archive, SDL_SHA)
    sdl = source / 'third_party/SDL2'
    with ZipFile(archive) as files:
        files.extractall(source / 'third_party')
    (source / 'third_party' / SDL).rename(sdl)
    # SDL also treats ordinary keyboards with arrow keys as controllers. On
    # Android this hides touch forever and sends phone pulses to a phantom pad.
    manager = sdl / 'android-project/app/src/main/java/org/libsdl/app/SDLControllerManager.java'
    text = manager.read_text()
    dpad = '((sources & InputDevice.SOURCE_DPAD) == InputDevice.SOURCE_DPAD'
    if text.count(dpad + ') ||') != 1:
        raise ValueError('Unexpected SDLControllerManager.java')
    manager.write_text(text.replace(dpad + ') ||', dpad + ' && '
                                    'device.getKeyboardType() != InputDevice.KEYBOARD_TYPE_ALPHABETIC) ||'))
    controls.write(source, work)
    return source


def compile_player(work, assets):
    source = prepare(work)
    licenses = assets / 'licenses'
    licenses.mkdir()
    for name in ('GPL-3.0', 'SDL2', 'liberation-fonts', 'stb', 'gamemaker-html5', 'bzip2'):
        shutil.copyfile(source / 'licenses' / (name + '.txt'), licenses / (name + '.txt'))
    shutil.copyfile(work / 'buttons/LICENSE.txt', licenses / 'controls.txt')
    ndk = Path(os.environ.get('ANDROID_NDK_HOME') or Path(os.environ['ANDROID_HOME']) / 'ndk' / NDK)
    tools = ndk / 'toolchains/llvm/prebuilt/linux-x86_64/bin'
    for abi in ABIS:
        build = work / abi
        subprocess.run(['cmake', '-S', source, '-B', build, '-G', 'Ninja',
                        f'-DCMAKE_TOOLCHAIN_FILE={ndk}/build/cmake/android.toolchain.cmake',
                        f'-DANDROID_ABI={abi}', '-DANDROID_PLATFORM=android-24', '-DANDROID_STL=c++_static',
                        '-DCMAKE_BUILD_TYPE=Release', '-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON'], check=True)
        subprocess.run(['cmake', '--build', build, '--target', 'main', '-j4'], check=True)
        target = work / 'lib' / abi
        target.mkdir(parents=True)
        for lib in ('libmain.so', 'SDL2/libSDL2.so'):
            subprocess.run([tools / 'llvm-strip', '-o', target / Path(lib).name, build / lib], check=True)
    return list((source / 'third_party/SDL2/android-project/app/src/main/java').rglob('*.java'))
