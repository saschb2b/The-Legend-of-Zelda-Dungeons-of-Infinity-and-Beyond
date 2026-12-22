"""Build the Android game activity's SDL2 and gmRunner libraries from pinned source."""
import os
import shutil
import subprocess
import tempfile
from pathlib import Path
from zipfile import ZipFile

import portable
from platforms.android import controls
from platforms.build_runner import BUILD, edit, unpack

SDL = 'SDL2-2.32.10'
SDL_URL = f'https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/{SDL}.zip'
SDL_SHA = '12b2dc2eb8f2836100a7916b5d394a0c82f1f7e32693f95f98305403af242f08'
NDK = '28.2.13676358'
ABIS = ('arm64-v8a', 'x86_64')


def prepare(work):
    source = unpack(work)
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
    edit(sdl / 'android-project/app/src/main/java/org/libsdl/app/SDLControllerManager.java',
         '((sources & InputDevice.SOURCE_DPAD) == InputDevice.SOURCE_DPAD) ||',
         '((sources & InputDevice.SOURCE_DPAD) == InputDevice.SOURCE_DPAD && '
         'device.getKeyboardType() != InputDevice.KEYBOARD_TYPE_ALPHABETIC) ||')
    host = source / 'src/platform/sdl'
    # A confirms from the right and B backs out from below, as the prompts show.
    # SDL goes by the letters instead, which reverses both on Nintendo-style pads.
    edit(host / 'Main.cpp', 'SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");',
         'SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");\n'
         '    SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "0");')
    # Neither SDL nor Android lists the 8BitDo Pro 2 (D-input), which sends the
    # key codes of its letters. Android corrects the SN30 Pro in the same way.
    mapping = sdl / 'src/joystick/SDL_gamecontroller.c'
    masks = 'axis_mask = SDL_SwapLE16(*(Uint16 *)(&guid.data[sizeof(guid.data) - 2]));'
    edit(mapping, masks, masks + '''
    Uint16 vendor, product;
    SDL_GetJoystickGUIDInfo(guid, &vendor, &product, NULL, NULL);
    const SDL_bool letters = vendor == 0x2dc8 && (product == 0x6003 || product == 0x6006);''')
    for button, code, letter in [('a', 0, 1), ('b', 1, 0), ('x', 2, 3), ('y', 3, 2)]:
        edit(mapping, f'SDL_strlcat(mapping_string, "{button}:b{code},"',
             f'SDL_strlcat(mapping_string, letters ? "{button}:b{letter}," : "{button}:b{code},"')
    # Keep saves and logs in the app's files directory. No shared storage permission.
    edit(host / 'TargetMobile.cpp', '''    makeDirs(kSharedRoot);
    if (access(kSharedRoot, R_OK | W_OK) == 0) return kSharedRoot;
    const char* own = SDL_AndroidGetExternalStoragePath();''',
         '    const char* own = SDL_AndroidGetInternalStoragePath();')
    controls.apply(source)
    # A virtual pad has no SDL motor. Vibrate the phone only in that case.
    platform = host / 'SdlPlatform.cpp'
    edit(platform, '#include <algorithm>', '#include <algorithm>\n#include <SDL_system.h>\n#include <jni.h>')
    edit(platform, 'void SdlPlatform::padRumble(int pad, double left, double right) {', '''
void SdlPlatform::padRumble(int pad, double left, double right) {
    if (pad == 0 && (!pads || !(*pads)[0])) {
        auto* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
        auto activity = static_cast<jobject>(SDL_AndroidGetActivity());
        auto cls = env->GetObjectClass(activity);
        auto pulse = env->GetMethodID(cls, "pulse", "(D)V");
        env->CallVoidMethod(activity, pulse, std::max(left, right));
        env->DeleteLocalRef(cls);
        env->DeleteLocalRef(activity);
        return;
    }''')
    edit(platform, 'motor(right), 0xFFFF);', 'motor(right), 150);')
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
