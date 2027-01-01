#!/usr/bin/env python3
"""Builds the package of a platform around the program in engine/ into dist/. engine/docs/PLATFORMS.md describes the packages.

  python3 platforms/build.py 3ds|android|handheld|ios|linux|macos|switch|vita|web|wiiu|windows [--version X.Y.Z[-beta.N|-rc.N]] [--program FILE] [--eos FOLDER]

The compilers are Docker images, made from platforms/docker. JOBS=3 leaves them three processors and 4 GB of memory. Only the apps for
macOS and iOS are made by the Mac on which this runs, the latter with Xcode. Nobody has signed the app for Android yet, see
platforms/apk/sign.sh, and that for iOS is signed by whoever installs it.

Linux, macOS and Windows get online play (engine/docs/ONLINE.md) if FOLDER has Epic's SDK, with Include, Bin and ThirdPartyNotices, and the environment the
five EOS_… values of VALUES. BEYOND_EOS=FOLDER does the same. Without one of them the package is the same but for that.
"""
import argparse
import datetime
import hashlib
import html
import json
import os
import plistlib
import re
import runpy
import shutil
import stat
import struct
import subprocess
import sys
import time
import xml.etree.ElementTree as ET
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'engine/tools'))
import po  # noqa: E402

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


def in_container(target, out, *command, options=()):
    """Runs a command in the image of this target. It reads this checkout as /source and can only write to `out`, as /out. Where a
    tool writes a date, it is always the same one."""
    jobs = os.environ.get('JOBS')
    limits = ('--cpus', jobs, '--memory', '4g') if jobs else ()
    run('docker', 'run', '--rm', '--network', 'none', *limits, '--user', f'{os.getuid()}:{os.getgid()}', '-e', 'SOURCE_DATE_EPOCH=1767225600',
        '-v', f'{ROOT}:/source:ro', '-v', f'{out}:/out', *options, image(target), 'nice', *command)


# Playing together over the internet

VALUES = ('EOS_PRODUCT_ID', 'EOS_SANDBOX_ID', 'EOS_DEPLOYMENT_ID', 'EOS_CLIENT_ID', 'EOS_CLIENT_SECRET')
LIBRARIES = {'linux': 'libEOSSDK-Linux-Shipping.so', 'macos': 'libEOSSDK-Mac-Shipping.dylib', 'windows': 'EOSSDK-Win64-Shipping.dll'}


def epic(target):
    """The folder of Epic's SDK if this package gets online play."""
    folder = os.environ.get('BEYOND_EOS')
    if target in LIBRARIES and folder and all(map(os.environ.get, VALUES)):
        return Path(folder).resolve()


def terms(target):
    """What a player agrees to with Epic's library in a package, and whose work is in it."""
    sdk = epic(target)
    return {'licenses/EULA.txt': HERE / 'licenses/online/EULA.txt',
            'licenses/EOS/ThirdPartySoftwareNotice.txt': sdk / 'ThirdPartyNotices/ThirdPartySoftwareNotice.txt'} if sdk else {}


def library(target, folder=''):
    sdk = epic(target)
    return {folder + LIBRARIES[target]: sdk / 'Bin' / LIBRARIES[target]} if sdk else {}


def lay(files, folder):
    for name, file in files.items():
        (folder / name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(file, folder / name)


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


def words(group):
    """What a player reads outside of the game: the texts whose keys begin with `group`, for every language that has some. All of them in English."""
    found = {'en': {entry.key: entry.source for entry in po.read(ROOT / f'game/text/en/{group}.po').entries}}
    for language in translations():
        found[language.path.stem] = {entry.key: entry.texts[0] for entry in language.entries if entry.key in found['en'] and any(entry.texts)}
    return {language: texts for language, texts in found.items() if texts}


def translations():
    """The files of the languages that are in the game, without English."""
    return [language for language in map(po.read, sorted((ROOT / 'game/text').glob('*.po'))) if language.in_the_game]


def languages():
    """Their names, for a system that asks an app for its languages. It then lets the player choose one of them for this app, and Apple's systems show their
    own dialogs in it, which would be English otherwise."""
    return ['en', *(language.path.stem for language in translations())]


def number_anew(out):
    """The compiler remembers the numbers that names and texts got in earlier builds. With them the same source would not give the same
    program as in an empty folder."""
    for name in ('numbers.json', 'made.txt', 'texts.json', 'words.txt', 'rules.txt'):
        (out / 'scripts' / name).unlink(missing_ok=True)


def compile(target, version, *options, folder='', result='beyond', before='', after='', touch=True):
    """The program from engine/ and game/ alone, and beside it beyond.pack with our additions."""
    out = WORK / target / folder
    out.mkdir(parents=True, exist_ok=True)
    number_anew(out)
    additions(out, touch)
    jobs = os.environ.get('JOBS') or len(os.sched_getaffinity(0))
    sdk = epic(target)
    values = [part for name in VALUES for part in ('-e', name)]  # Docker takes them from the environment, so no command shows them
    in_container(target, out, 'sh', '-ec', '\n'.join((
        before, f'cmake -S /source/engine -B /out -DCMAKE_BUILD_TYPE=Release -DBEYOND_VERSION={version} -DBEYOND_EOS={"/eos" if sdk else ""} {" ".join(options)}',
        f'cmake --build /out --target beyond -- -j{jobs}', after)), options=('-v', f'{sdk}:/eos:ro', *values) if sdk else ())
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
    """Ours, and those of what the program contains, as one text for the player. Some systems have more inside than others. A package with Epic's library
    comes under terms of its own, because that may not lie together with a program under the GPL."""
    here = HERE / 'licenses'
    about = here / 'dungeonsofinfinity.txt'
    texts = [here / 'online/EULA.txt' if epic(system) else ROOT / 'LICENSE', about, *(file for file in sorted(here.glob('*.txt')) if file != about), *sorted((here / system).glob('*.txt'))]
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


def write_zip(target, files, *, keep_links=False):
    """`files` has a path or a text for each name. Programs of Linux and macOS and shell scripts can be started. The same files always give
    the same package."""
    target.parent.mkdir(parents=True, exist_ok=True)
    with ZipFile(target, 'w') as package:
        for name, content in files.items():
            entry = ZipInfo(name, (2026, 1, 1, 0, 0, 0))
            entry.create_system = 3
            if keep_links and isinstance(content, Path) and content.is_symlink():
                # Store the target verbatim, including links to directories inside a Mac framework.
                entry.external_attr = (stat.S_IFLNK | 0o777) << 16
                package.writestr(entry, os.fsencode(os.readlink(content)))
                continue
            data = content.read_bytes() if isinstance(content, Path) else content.encode()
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
    return app_image(version, program, out)


# The page serves these whole frames at permanent addresses, independently of its films.
LINUX_SHOTS = ('lanterns', 'temple', 'battle', 'arcade')


def locale_of(code):
    """AppStream and desktop entries use locale names, including the two Chinese translations."""
    return {'en': '', 'zh-Hans': 'zh_CN', 'zh-Hant': 'zh_TW'}.get(code, code.replace('-', '_'))


def linux_words():
    """Only the sentences that the website and the game do not have."""
    return json.loads((HERE / 'linux/catalogue.json').read_text(encoding='utf-8'))


def entry_of_apps():
    """The desktop and the catalogue share a summary. Prefer the game's translation when it has one."""
    comments = {code: texts['setup.about'] for code, texts in words('setup').items() if 'setup.about' in texts}
    for code, extra in linux_words().items():
        if 'summary' in extra and (ROOT / f'game/text/site.{code}.json').exists():
            comments.setdefault(code, extra['summary'])
    entry = (HERE / 'linux/beyond.desktop').read_text(encoding='utf-8')
    lines = [f'Comment={comments.pop("en")}']
    lines.extend(f'Comment[{locale_of(code)}]={text}' for code, text in comments.items())
    return entry.replace('Comment=\n', '\n'.join(lines) + '\n')


def catalogue_pages(online):
    """Keep the original English paragraph first, followed by its translations."""
    extra = linux_words()
    folder = ROOT / 'game/text'
    languages = {file.stem.split('.')[1] for file in folder.glob('site.*.json')}
    # A translation can reach the game before the website. In that case the catalogue supplies its own paragraphs.
    pages = {}
    local = {code for code, entry in extra.items() if 'intro' in entry}
    for code in ['en', *sorted((languages | local) - {'en'})]:
        page = json.loads((folder / f'site.{code}.json').read_text(encoding='utf-8')) if code in languages else extra[code]
        join = '' if code in ('ja', 'zh-Hans', 'zh-Hant') else ' '
        pages[locale_of(code)] = {
            'game': page['intro'] + join + page['runs.rules'],
            'start': page['first'] + join + extra[code]['terms' if online else 'gpl'],
            'lanterns': page['world.night'], **extra[code]}
    return pages


def metainfo(version, entry, online):
    """The AppStream page that Linux catalogues read without starting the game."""
    def translated(parent, tag, language, text):
        ET.SubElement(parent, tag, {'xml:lang': language} if language else {}).text = text

    desktop = dict(line.split('=', 1) for line in entry.splitlines() if '=' in line)
    source = 'https://github.com/' + json.loads((HERE / 'recomplauncher.json').read_text())['repo']
    component = ET.Element('component', type='desktop-application')
    ET.SubElement(component, 'id').text = PACKAGE
    ET.SubElement(component, 'metadata_license').text = 'CC0-1.0'
    ET.SubElement(component, 'project_license').text = 'LicenseRef-proprietary=' + HOME + 'terms.txt' if online else 'GPL-3.0-only'
    ET.SubElement(component, 'name').text = desktop['Name']
    for key, text in desktop.items():
        if key.startswith('Comment'):
            translated(component, 'summary', key.removeprefix('Comment').strip('[]'), text)
    pages = catalogue_pages(online)
    description = ET.SubElement(component, 'description')
    for paragraph in ('game', 'start'):
        for language, texts in pages.items():
            translated(description, 'p', language, texts[paragraph])
    ET.SubElement(component, 'launchable', type='desktop-id').text = PACKAGE + '.desktop'
    for kind, address in (('homepage', HOME), ('bugtracker', source + '/issues'), ('vcs-browser', source)):
        ET.SubElement(component, 'url', type=kind).text = address
    ET.SubElement(ET.SubElement(component, 'developer', id='io.github.saschb2b'), 'name').text = 'Saschb2b'
    categories = ET.SubElement(component, 'categories')
    for category in desktop['Categories'].rstrip(';').split(';'):
        ET.SubElement(categories, 'category').text = category
    pictures = ET.SubElement(component, 'screenshots')
    for i, name in enumerate(LINUX_SHOTS):
        shot = ET.SubElement(pictures, 'screenshot', {'type': 'default'} if i == 0 else {})
        for language, texts in pages.items():
            translated(shot, 'caption', language, texts[name])
        ET.SubElement(shot, 'image', type='source', width='1280', height='720').text = HOME + f'media/linux/{name}.png'
    # Pixel battles and bones, beer in the pub, and bets with rupees. Online play uses a device ID and has no chat.
    rating = ET.SubElement(component, 'content_rating', type='oars-1.1')
    answers = {'violence-cartoon': 'moderate', 'violence-fantasy': 'moderate', 'violence-bloodshed': 'mild', 'violence-desecration': 'mild',
               'drugs-alcohol': 'moderate', 'language-profanity': 'mild', 'language-humor': 'mild', 'money-gambling': 'moderate',
               'social-info': 'moderate'}  # optional anonymous statistics
    if online:
        answers.update({'social-chat': 'mild', 'social-info': 'intense'})
    for key, value in answers.items():
        ET.SubElement(rating, 'content_attribute', id=key).text = value
    day = datetime.datetime.now(datetime.timezone.utc).date().isoformat()
    ET.SubElement(ET.SubElement(component, 'releases'), 'release', version=version, date=day, type='development' if '-' in version else 'stable')
    ET.indent(component)
    return ET.tostring(component, encoding='utf-8', xml_declaration=True) + b'\n'


def app_image(version, program, out):
    """A single file that starts like a program. In it is a folder with this one, and beside it what file managers and launchers read."""
    work = WORK / 'linux/image'
    shutil.rmtree(work, ignore_errors=True)
    folder = work / 'folder'
    folder.mkdir(parents=True)
    shutil.copy(program, folder / TITLE)
    (folder / 'AppRun').symlink_to(TITLE)
    shutil.copy(HERE / 'linux/beyond.png', folder / f'{PACKAGE}.png')
    entry = entry_of_apps()
    (folder / f'{PACKAGE}.desktop').write_text(entry, encoding='utf-8')
    (folder / '.DirIcon').symlink_to(f'{PACKAGE}.png')
    (folder / 'LICENSE.txt').write_text(licenses('linux'))
    lay(library('linux', 'lib/') | terms('linux'), folder)
    info = folder / 'usr/share/metainfo'
    info.mkdir(parents=True)
    (info / f'{PACKAGE}.metainfo.xml').write_bytes(metainfo(version, entry, (folder / 'licenses/EULA.txt').is_file()))
    shutil.copy(HERE / 'recomplauncher.json', folder)
    in_container('linux', work, 'sh', '-ec', """
        chmod -R u=rwX,go=rX /out/folder
        mksquashfs /out/folder /out/files -all-root -comp zstd -Xcompression-level 22 -quiet -no-progress
        cat /opt/runtime /out/files > /out/result
        chmod 755 /out/result""")
    return result_of(work, out / f'{NAME}-Linux.AppImage')


AT_THE_BEGINNING = 'advapi32|gdi32|imm32|kernel32|msvcrt|ole32|oleaut32|setupapi|shell32|user32|ws2_32'  # Windows always takes them from its own folder. Everything else is loaded late


def windows(version, program=None, out=DIST):
    if not program:
        program = compile('windows', version, PACK_INSIDE, '-DCMAKE_TOOLCHAIN_FILE=/opt/toolchain.cmake', '-DCMAKE_PREFIX_PATH=/opt/sdl2',
                          "-DCMAKE_EXE_LINKER_FLAGS='-static -mwindows /out/resources.o /out/late.o /out/beside.o -L/opt/late'", result='beyond.exe',
                          # CMake does not know that the program needs the resources, so it always has to be linked anew
                          before='rm -f /out/beyond.exe\nx86_64-w64-mingw32-windres --include-dir /source/platforms '
                                 f'-DNUMBERS={",".join(map(str, numbers(version)))} -DVERSION={version} {"-DEPIC" if epic("windows") else ""} '
                                 '/source/platforms/windows/beyond.rc /out/resources.o\n'
                                 'for part in late beside; do '
                                 'x86_64-w64-mingw32-gcc -O2 -Wall -Wextra -c /source/platforms/windows/$part.c -o /out/$part.o; done',
                          after='x86_64-w64-mingw32-strip /out/beyond.exe\n'
                                f'if x86_64-w64-mingw32-objdump -p /out/beyond.exe | grep "DLL Name" | grep -viE " ({AT_THE_BEGINNING})\\.dll"; '
                                'then echo "The program needs these before it begins. Add them to /opt/late."; exit 1; fi')
    write_zip(out / f'{NAME}-Windows.zip', {
        f'{TITLE}.exe': program, **library('windows'), 'LICENSE.txt': licenses('windows'), **terms('windows'), 'recomplauncher.json': HERE / 'recomplauncher.json'})
    return setup(version, program, out)


# The languages that NSIS has its own words for, as it calls them. In others the installer speaks English.
OF_INSTALLER = {'en': 'English', 'ca': 'Catalan', 'cs': 'Czech', 'cy': 'Welsh', 'da': 'Danish', 'de': 'German', 'es': 'Spanish', 'et': 'Estonian', 'eu': 'Basque',
                'fi': 'Finnish', 'fr': 'French', 'gl': 'Galician', 'he': 'Hebrew', 'hr': 'Croatian', 'hu': 'Hungarian', 'is': 'Icelandic', 'it': 'Italian', 'ja': 'Japanese', 'lt': 'Lithuanian',
                'lv': 'Latvian', 'nb': 'Norwegian', 'nl': 'Dutch', 'pl': 'Polish', 'pt': 'Portuguese', 'pt-BR': 'PortugueseBR', 'ro': 'Romanian', 'sk': 'Slovak',
                'sl': 'Slovenian', 'sv': 'Swedish', 'tr': 'Turkish', 'ru': 'Russian', 'ko': 'Korean', 'zh-Hans': 'SimpChinese', 'zh-Hant': 'TradChinese'}


def words_of_installer():
    """For setup.nsi: its languages and its sentences in each. Windows chooses one of them, the first if none fits."""
    there, lines = words('setup'), []
    asked = re.findall(r'\$\((\w+)\)', (HERE / 'windows/setup.nsi').read_text(encoding='utf-8'))
    for language, texts in there.items():
        if language not in OF_INSTALLER:
            continue
        name = OF_INSTALLER[language]
        lines.append(f'!insertmacro MUI_LANGUAGE {name}')
        for name_of_text in dict.fromkeys(asked):
            key = f'setup.{name_of_text}'
            text = texts.get(key, there['en'][key]).replace('$', '$$').replace('"', '$\\"').replace('\n', '$\\r$\\n').replace('{folder}', '$INSTDIR')
            lines.append(f'LangString {name_of_text} ${{LANG_{name.upper()}}} "{text}"')
    return '\n'.join(lines) + '\n'


def setup(version, program, out):
    work = WORK / 'windows/setup'
    work.mkdir(parents=True, exist_ok=True)
    (work / 'words.nsh').write_text(words_of_installer(), encoding='utf-8')
    shutil.copy(program, work / f'{TITLE}.exe')
    (work / 'LICENSE.txt').write_text(licenses('windows'))
    asks = []
    if epic('windows'):
        lay(library('windows') | terms('windows'), work)
        agreement = re.sub(r'(?<=\S)\n(?=\S)', ' ', (work / 'licenses/EULA.txt').read_text())  # the window breaks the lines itself
        (work / 'terms.txt').write_text(agreement, encoding='utf-8-sig', newline='\r\n')
        asks = [f'-DTERMS={hashlib.sha256(agreement.encode()).hexdigest()[:16]}']
    in_container('windows', work, 'makensis', '-V2', '-WX', '-DFILES=/out', f'-DVERSION={version}', f'-DNUMBERS={".".join(map(str, numbers(version)))}',
                 *asks, '/source/platforms/windows/setup.nsi')
    return result_of(work, out / f'{NAME}-Windows-Setup.exe')


OLDEST_MACOS = '10.15'


def macos(version, program=None, out=DIST):
    """One signed app, in a ZIP for launchers and on a disk with the Applications shortcut for the player."""
    disk = WORK / 'macos/disk'
    shutil.rmtree(disk, ignore_errors=True)
    app = disk / f'{TITLE}.app'
    for folder in ('MacOS', 'Resources'):
        (app / 'Contents' / folder).mkdir(parents=True)
    lay(library('macos', 'Frameworks/') | {f'Resources/{name}': file for name, file in terms('macos').items()}, app / 'Contents')
    shutil.copy(program or compile_on_mac(version), app / 'Contents/MacOS' / TITLE)
    shutil.copy(HERE / 'macos/beyond.icns', app / 'Contents/Resources')
    (app / 'Contents/Info.plist').write_bytes(plistlib.dumps({
        'CFBundleName': TITLE, 'CFBundleExecutable': TITLE, 'CFBundleIdentifier': PACKAGE, 'CFBundleIconFile': 'beyond', 'CFBundlePackageType': 'APPL',
        'CFBundleDevelopmentRegion': 'en', 'CFBundleLocalizations': languages(),
        'CFBundleShortVersionString': version, 'CFBundleVersion': str(one_number(version)), 'LSMinimumSystemVersion': OLDEST_MACOS,
        'LSApplicationCategoryType': 'public.app-category.games', 'LSSupportsGameMode': True, 'NSHighResolutionCapable': True}))
    # No Mac with Apple's processor starts a program without a signature. This one names nobody. Epic's own one is no longer right in a copy
    for signed in (*(app / 'Contents' / name for name in library('macos', 'Frameworks/')), app):
        run('codesign', '--force', '--sign', '-', signed)
    (disk / 'Applications').symlink_to('/Applications')
    (disk / 'LICENSE.txt').write_text(licenses('macos'))
    for file, name in {'How to open it.txt': 'How to open it.txt', 'window': '.DS_Store'}.items():
        shutil.copy(HERE / 'macos' / file, disk / name)
    out.mkdir(parents=True, exist_ok=True)
    image = out / f'{NAME}-macOS.dmg'
    files = {path.relative_to(disk).as_posix(): path for path in sorted(app.rglob('*')) if path.is_symlink() or path.is_file()}
    files.update({'recomplauncher.json': HERE / 'recomplauncher.json', 'LICENSE.txt': disk / 'LICENSE.txt'})
    write_zip(image.with_suffix('.zip'), files, keep_links=True)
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
        f'-DBEYOND_EOS={epic("macos") or ""}', f'-DCMAKE_PREFIX_PATH={out}/sdl2', *both)
    run('cmake', '--build', out, '--target', 'beyond', '-j', os.cpu_count())
    run('strip', '-S', out / 'beyond')  # keeps the names of the functions, too
    return out / 'beyond'


# iPhone and iPad

OLDEST_IOS = '14.0'


def ios_privacy(language='en'):
    """The stores check this against the app before installing it."""
    local = {
        'en': 'Find friends on your home network to play together.',
        'de': 'Finde Freunde in deinem Heimnetz, um zusammen zu spielen.',
        'es': 'Busca amigos en tu red local para jugar juntos.',
        'fr': 'Retrouve tes amis sur ton réseau local pour jouer ensemble.',
        'he': 'חיפוש חברים ברשת הביתית כדי לשחק יחד.',
        'pt-BR': 'Encontre amigos na sua rede local para jogar juntos.',
        'it': 'Trova gli amici sulla tua rete locale per giocare insieme.',
        'ja': '同じネットワークにいる友だちを見つけて、一緒に遊びます。',
        'ko': '같은 로컬 네트워크에 있는 친구를 찾아 함께 플레이합니다.',
        'nl': 'Vind vrienden op je thuisnetwerk om samen te spelen.',
        'pl': 'Znajdź znajomych w sieci domowej, aby zagrać razem.',
        'ru': 'Найдите друзей в домашней сети, чтобы сыграть вместе.',
        'tr': 'Birlikte oynamak için ev ağındaki arkadaşlarını bul.',
        'zh-Hans': '查找同一局域网内的好友，一起玩游戏。',
        'zh-Hant': '尋找同一個區域網路上的朋友，一起玩遊戲。',
    }
    return {'NSLocalNetworkUsageDescription': local[language]}


def ios(version, program=None, out=DIST, sdk='iphoneos'):
    """The app for SideStore and AltStore, a ZIP with the folder Payload. They sign it in the name of their player. With the SDK
    `iphonesimulator` it runs in the Simulator of this Mac."""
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
    for language in languages():
        directory = app / f'{language}.lproj'
        directory.mkdir(exist_ok=True)
        (directory / 'InfoPlist.strings').write_bytes(plistlib.dumps(ios_privacy(language)))
    every_way = [f'UIInterfaceOrientation{way}' for way in ('Portrait', 'PortraitUpsideDown', 'LandscapeLeft', 'LandscapeRight')]
    (app / 'Info.plist').write_bytes(plistlib.dumps({
        'CFBundleName': TITLE, 'CFBundleDisplayName': 'Dungeons', 'CFBundleExecutable': TITLE, 'CFBundleIdentifier': PACKAGE, 'CFBundlePackageType': 'APPL',
        'CFBundleInfoDictionaryVersion': '6.0', 'CFBundleShortVersionString': version, 'CFBundleVersion': str(one_number(version)),
        'CFBundleDevelopmentRegion': 'en', 'CFBundleLocalizations': languages(),
        'CFBundleSupportedPlatforms': ['iPhoneOS' if sdk == 'iphoneos' else 'iPhoneSimulator'], 'MinimumOSVersion': OLDEST_IOS, 'LSRequiresIPhoneOS': True,
        'UIDeviceFamily': [1, 2], 'UIRequiredDeviceCapabilities': ['arm64', 'opengles-2'], 'LSApplicationCategoryType': 'public.app-category.games',
        'UILaunchScreen': {'UIColorName': 'Background'}, 'UIStatusBarHidden': True, 'UIRequiresFullScreen': True,
        'UISupportedInterfaceOrientations': [way for way in every_way if not way.endswith('Down')], 'UISupportedInterfaceOrientations~ipad': every_way,
        'UIFileSharingEnabled': True, 'LSSupportsOpeningDocumentsInPlace': True,  # the player finds the saves in the app Files
        'UIApplicationSupportsIndirectInputEvents': True, 'GCSupportsControllerUserInteraction': True,
        'LSSupportsGameMode': True, 'GCSupportsGameMode': True,  # controllers answer faster then. The second one is for the first versions of iOS 18
        'CADisableMinimumFrameDurationOnPhone': True,  # without it an iPhone whose display has 120 Hz shows 60 pictures
        **ios_privacy(), 'NSBonjourServices': ['_beyond._udp'],
        'NSAppTransportSecurity': {'NSAllowsLocalNetworking': True}, 'ITSAppUsesNonExemptEncryption': False, **plistlib.loads(more.read_bytes())}))
    run('codesign', '--force', '--sign', '-', app)
    if sdk != 'iphoneos':
        return app
    write_zip(out / f'{NAME}-iOS.ipa', {file.relative_to(payload.parent).as_posix(): file for file in sorted(app.rglob('*')) if file.is_file()})
    return finished(out / f'{NAME}-iOS.ipa')


def compile_for_ios(version, sdk):
    out = WORK / sdk
    processor = 'arm64' if sdk == 'iphoneos' else os.uname().machine  # the Simulator has that of its Mac
    phone = ('-DCMAKE_SYSTEM_NAME=iOS', f'-DCMAKE_OSX_SYSROOT={sdk}', f'-DCMAKE_OSX_ARCHITECTURES={processor}', f'-DCMAKE_OSX_DEPLOYMENT_TARGET={OLDEST_IOS}',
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


# Wii U with Aroma

def wiiu(version, program=None, out=DIST):
    if __package__:
        from .wiiu import release
    else:
        from wiiu import release
    program = program or compile('wiiu', version, PACK_INSIDE, '-DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/WiiU.cmake',
                                 '-DBEYOND_OFFLINE=ON', '-DBEYOND_SDL_FLAT=ON', '-DBEYOND_SCRIPT_OPTIONS=-Os',
                                 '-DCMAKE_CXX_FLAGS_RELEASE="-O2 -DNDEBUG"', result='beyond.wuhb',
                                 after='cmake --build /out --target beyond_wuhb')
    newlib = (HERE / 'licenses/switch/newlib.txt').read_text().replace('for the Switch', 'for the Wii U')
    files = {'beyond.wuhb': program, 'README.txt': HERE / 'wiiu/README.txt', 'LICENSE.txt': licenses('wiiu') + '\n\n' + newlib}
    archive = write_zip(out / release.ASSET, {release.FOLDER + name: content for name, content in files.items()})
    release.check(archive, version)
    return archive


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


def vita(version, program=None, out=DIST):
    """The game in a VPK. An optional prebuilt input is the linked ELF before VitaSDK removes the symbols."""
    sys.path.insert(0, str(ROOT))
    from platforms.vita.package import package

    work = WORK / 'vita'
    work.mkdir(parents=True, exist_ok=True)
    if not program:
        number_anew(work)
        additions(work)
    return package(work, version, program, licenses('vita'), write_zip, out)


# Android

ABIS = ('arm64-v8a', 'x86_64')


def android(version, program=None, out=DIST):
    """`program` is a folder with lib/ABI/libmain.so, lib/ABI/libSDL2.so and assets/beyond.pack."""
    app = program or compile_app(version)
    (app / 'assets/licenses.txt').write_text(licenses('android'))
    (app / 'res/xml').mkdir(parents=True, exist_ok=True)
    (app / 'res/xml/languages.xml').write_text('<locale-config xmlns:android="http://schemas.android.com/apk/res/android">\n' + ''.join(
        f'    <locale android:name="{language}" />\n' for language in languages()) + '</locale-config>\n')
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
    with beyond.wasm, speaker.wasm and beyond.pack beside it."""
    program = program or compile('web', version, '-DCMAKE_TOOLCHAIN_FILE=/emsdk/upstream/emscripten/cmake/Modules/Platform/Emscripten.cmake',
                                 "-DCMAKE_EXE_LINKER_FLAGS='-sEXPORTED_RUNTIME_METHODS=FS,callMain'",
                                 '-DBEYOND_SOUND_PROBE=' + ('ON' if os.environ.get('BEYOND_SOUND_PROBE') == '1' else 'OFF'), result='beyond.js')
    # The page asks for these ones with the hash of everything behind their name (offline.js). The names of the others stay as they are.
    ours = ['beyond.js', 'beyond.wasm', 'beyond.pack', 'speaker.wasm', 'speaker.js', 'sound.js', 'page.js', 'original.js', 'words.js', 'statistics.js', 'page.css', 'scene.png', 'title.png']
    others = ['app.webmanifest', 'icon-192.png', 'icon-512.png', 'licenses.txt']
    page = out / 'web'
    shutil.rmtree(page, ignore_errors=True)
    shutil.copytree(HERE / 'browser', page)
    for file in (*(program.with_name(part) for part in ours[:4]), ROOT / 'game/setup/scene.png', ROOT / 'game/setup/title.png', ROOT / 'web/statistics.js'):
        shutil.copy(file, page)
    (page / 'licenses.txt').write_text(licenses('web'))
    said = words('browser')
    (page / 'words.js').write_text(f'const WORDS = {json.dumps(said, ensure_ascii=False)};\n', encoding='utf-8')
    digest = hashlib.sha256(version.encode())
    for file in sorted(page.iterdir()):
        digest.update(file.read_bytes())
    build = digest.hexdigest()[:16]
    places = {'HASH': build, 'NAME': TITLE, 'VERSION': version, 'HOME': HOME,
              'FILES': json.dumps(['./', *(f'{part}?{build}' for part in ours), *others]),
              'NOSCRIPT': '<br>'.join(f'<span lang="{language}">{html.escape(texts["browser.no_script"], quote=False)}</span>'
                                      for language, texts in said.items() if 'browser.no_script' in texts)}
    for file in ('index.html', 'page.css', 'offline.js', 'app.webmanifest'):
        text = (page / file).read_text(encoding='utf-8')
        text = re.sub('@@([A-Z]+)@@', lambda place: places[place[1]], text)
        # The English words stand in the page itself. Its script puts others there, and the browser has something to show before that.
        text = re.sub(r'(<\w+ [^<>]*data-say="([^"]+)"[^<>]*>)', lambda place: place[1] + html.escape(said['en'][place[2]], quote=False), text)
        (page / file).write_text(text, encoding='utf-8')
    return finished(page)


def nintendo_3ds(version, program=None, out=DIST):
    port = runpy.run_path(str(HERE / '3ds/package.py'))
    return port['package'](sys.modules[__name__], version, program, out)


TARGETS = {'3ds': nintendo_3ds, 'android': android, 'handheld': handheld, 'ios': ios, 'linux': linux, 'macos': macos, 'switch': switch, 'vita': vita, 'web': web, 'wiiu': wiiu, 'windows': windows}


def version(text):
    if not re.fullmatch(r'(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)(-(beta|rc)\.[1-9]\d*)?', text):
        raise argparse.ArgumentTypeError('expected three numbers, such as 3.0.0, and 3.0.0-beta.1 or 3.0.0-rc.1 for a pre-release')
    return text


def game_rules(target):
    """Both programs in the Android app must agree too."""
    folder = WORK / ('iphoneos' if target == 'ios' else target)
    builds = [folder / abi for abi in ABIS] if target == 'android' else [folder]
    sums = {(out / 'scripts/rules.txt').read_text().strip() for out in builds}
    if len(sums) != 1 or not re.fullmatch('[0-9a-f]{8}', next(iter(sums))):
        sys.exit(f'{target} has different or missing game rules: {sorted(sums)}')
    return sums.pop()


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('target', choices=TARGETS)
    parser.add_argument('--version', type=version, default='0.0.0', help='0.0.0 if it is not given')
    parser.add_argument('--program', type=Path, help='take this program instead of building one')
    parser.add_argument('--simulator', action='store_true', help='with ios: the app for the Simulator of this Mac, in .build/packages/iphonesimulator')
    parser.add_argument('--eos', type=Path, metavar='FOLDER', help="Epic's SDK, for online play on Linux, macOS and Windows")
    args = parser.parse_args()
    if args.eos:
        os.environ['BEYOND_EOS'] = str(args.eos)
    if args.target in LIBRARIES:
        lacks = [name for name in ('BEYOND_EOS', *VALUES) if not os.environ.get(name)]
        print(f'Without online play: {", ".join(lacks)} is not there.' if lacks else 'With online play.')
    TARGETS[args.target](args.version, args.program, **({'sdk': 'iphonesimulator'} if args.simulator else {}))
    if not args.program and not args.simulator and args.target != 'web':
        rules = game_rules(args.target)
        print(f'Game rules: {args.target} {rules}')
        if os.environ.get('GITHUB_REF_TYPE') == 'tag':
            (DIST / 'rules.txt').write_text(rules + '\n')


if __name__ == '__main__':
    main()
