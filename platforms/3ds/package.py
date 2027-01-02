"""Build the New 3DS program and the SD card layout from this checkout."""

import hashlib
import json
import os
import re
import runpy
import shlex
import shutil
import subprocess
import wave
from pathlib import Path

HERE = Path(__file__).resolve().parent
PORT = runpy.run_path(str(HERE / 'release.py'))


def pack(game, work):
    """Use the ordinary packer. Keep the forest used behind the title. The top LCD has no touch controls."""
    import additions
    import letter_pages

    checker = additions.Checker(game, None)
    checker.check()
    checker.languages = additions.languages(game)
    checker.languages.update(letter_pages.pages(game))
    for group in (checker.languages, checker.files):
        for name in list(group):
            if name.startswith('touch/') or name == 'setup/title.png':
                del group[name]
    listing = re.sub(r'(?m)^file (?:setup/title\.png|touch/.*)\n', '', checker.path.read_text(encoding='utf-8'))
    checker.path = work / 'additions.txt'
    checker.path.write_text(listing, encoding='utf-8')
    path = work / 'beyond.pack'
    additions.pack(checker, path)
    return path


def compile_game(build, work, version):
    image = os.environ.get('BEYOND_3DS_IMAGE') or build.image('3ds')
    jobs = int(os.environ.get('JOBS', '1'))
    if jobs <= 0:
        raise ValueError('JOBS must be positive')
    number = PORT['title_version'](version)
    with wave.open(str(work / 'silence.wav'), 'wb') as sound:
        sound.setparams((1, 2, 32728, 0, 'NONE', ''))
        sound.writeframes(bytes(32728))
    sources = [arg for folder in ('engine', 'game', 'platforms') for arg in ('-v', f'{build.ROOT / folder}:/source/{folder}:ro')]
    options = [
        '-DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/3DS.cmake', '-DSDL2_DIR=/opt/sdl2/lib/cmake/SDL2', '-DCMAKE_BUILD_TYPE=Release',
        '-DCMAKE_CXX_FLAGS_RELEASE=-Os -DNDEBUG -fdata-sections -mno-unaligned-access -fstack-usage',
        '-DCMAKE_C_FLAGS_RELEASE=-O2 -DNDEBUG -fdata-sections -mno-unaligned-access', f'-DBEYOND_VERSION={version}', '-DBEYOND_OFFLINE=ON',
        '-DBEYOND_SDL_FLAT=ON', '-DBEYOND_SDL_SURFACE=ON', '-DBEYOND_SDL_PAGES_MB=12', '-DBEYOND_PACK:FILEPATH=',
    ]
    command = '\n'.join((
        'export PATH=$DEVKITARM/bin:$PATH',
        'cd /out',
        'cmake -S /source/engine -B /out -G Ninja ' + shlex.join(options),
        f'cmake --build /out --target beyond_3dsx --parallel {jobs}',
        'arm-none-eabi-size beyond.elf',
        'arm-none-eabi-nm -C beyond.elf > symbols.txt',
        # Leave the 3DSX and its separate pack intact. Only relink the HOME Menu program with our additions inside.
        'cmake -S /source/engine -B /out ' + build.PACK_INSIDE,
        f'cmake --build /out --target beyond --parallel {jobs}',
        'arm-none-eabi-size beyond.elf',
        'bannertool makebanner -i /source/platforms/3ds/banner.png -a silence.wav -o beyond.bnr',
        f'makerom -f cia -rsf /source/platforms/3ds/cia.rsf -DVERSION={number} -ver {number} -target t -exefslogo '
        f'-elf beyond.elf -icon beyond.smdh -banner beyond.bnr -o {PORT["CIA"]}',
    ))
    build.run('docker', 'run', '--pull=never', '--rm', '--network=none', '--read-only', f'--cpus={jobs}', '--user', f'{os.getuid()}:{os.getgid()}',
              '-e', 'TMPDIR=/out', '-e', 'HOME=/out', '-e', 'PYTHONDONTWRITEBYTECODE=1', '-e', 'SOURCE_DATE_EPOCH=1767225600',
              *sources, '-v', f'{work}:/out', '--entrypoint=/bin/bash', image, '-ec', command)
    symbols = (work / 'symbols.txt').read_text()
    for symbol in ('beyond::game_scripts', 'beyond::World::step(', 'beyond::ctr::update_panel(', 'SDL_CreateSoftwareRenderer',
                   '__wrap_SDL_SYS_CreateThread', '__wrap_threadCreate'):
        if symbol not in symbols:
            raise ValueError(f'New 3DS program lacks {symbol}')
    return work / 'beyond.3dsx'


def package(build, version, program, out):
    if program:
        raise ValueError('The New 3DS package builds the game and its launcher metadata together')
    work = Path(os.environ.get('BEYOND_3DS_BUILD') or build.WORK / '3ds').resolve()
    work.mkdir(parents=True, exist_ok=True)
    commit = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=build.ROOT, text=True).strip()
    if os.environ.get('GITHUB_SHA', commit) != commit:
        raise ValueError('The checkout changed since the New 3DS job began')
    # A previous build in the same folder can give new script names different numbers from a clean release build.
    build.number_anew(work)
    additions_file = pack(build.ROOT / 'game', work)
    binary = compile_game(build, work, version)
    rules = work / 'scripts/rules.txt'
    expected = build.WORK / '3ds/scripts/rules.txt'
    if rules != expected:
        expected.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(rules, expected)
    files = {PORT['PROGRAM']: binary, PORT['PACK']: additions_file, 'README.txt': HERE / 'README.txt'}
    notices = [build.licenses('3ds')]
    for name in ('newlib', 'curl', 'mbed-tls', 'zlib'):
        notice = (build.HERE / f'licenses/switch/{name}.txt').read_text(encoding='utf-8')
        notices.append(notice.replace('the Switch', 'the New Nintendo 3DS'))
    files['LICENSE.txt'] = '\n\n'.join(notices)
    sums = {name: hashlib.sha256(file.read_bytes() if isinstance(file, Path) else file.encode()).hexdigest() for name, file in files.items()}
    manifest = {'target': '3ds', 'version': version, 'commit': commit, 'rules': build.game_rules('3ds'), 'sha256': sums}
    files[PORT['MANIFEST']] = json.dumps(manifest, indent=2, sort_keys=True) + '\n'
    path = build.write_zip(out / PORT['ASSET'], files)
    (out / 'rules.txt').write_text(manifest['rules'] + '\n')
    if PORT['check'](path, version) != manifest:
        raise ValueError('Unexpected manifest after packaging')
    cia = work / PORT['CIA']
    PORT['check_cia'](cia, path, version)
    shutil.copyfile(cia, out / cia.name)
    print(f'New 3DS {commit}: {hashlib.sha256(cia.read_bytes()).hexdigest()}  {cia.name}')
    print(f'New 3DS {commit}: {hashlib.sha256(path.read_bytes()).hexdigest()}  {path.name}')
    return path
