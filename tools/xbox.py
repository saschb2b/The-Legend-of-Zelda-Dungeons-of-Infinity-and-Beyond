"""Build the current checkout for Xbox Developer Mode, using the console adapter by Recompilaciones.

Only the Windows runner needs the compiler. Release trials on other machines can check the same download.
"""
import hashlib
import io
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path
from xml.etree import ElementTree
from zipfile import BadZipFile, ZipFile

ROOT = Path(__file__).resolve().parents[1]
ASSET = 'Dungeons-of-Infinity-and-Beyond-Xbox-UWP.zip'
APP = 'Beyond.msix'
RUNTIME = 'Microsoft.VCLibs.x64.14.00.appx'
PUBLISHER = 'CN=Dungeons of Infinity and Beyond'
LIBRARIES = ('SDL2.dll', 'opengl32.dll', 'libgallium_wgl.dll', 'z-1.dll', 'dxil.dll')
PORT = '65c6ac2cc409e2a4f6166b6f4315756003faa596'
SDL = '0ec87d2406b47743772e2787654275a6f6c0e284'
MESA = 'b794346c0ec3df6e6c785f9915cbc308bf1129a9'
LLVM = 'llvm-mingw-20260616-ucrt-x86_64'
LLVM_SHA256 = 'b9b68a4d276e16fa25802aaba458e4638f64b3884c290aaccdc2d87083b6ca35'


def package_version(version):
    """Sideloaded packages must increase even from beta to rc to final within one patch."""
    if version == '0.0.0':  # disposable CI build, below any supported release
        return '1.0.0.0'
    match = re.fullmatch(r'([1-9]\d*)\.(\d+)\.(\d+)(?:-(beta|rc)\.([1-9]\d*))?', version)
    if not match or max(map(int, match.groups()[:3])) > 65535 or int(match[5] or 0) > 32767:
        raise ValueError(f'Cannot represent {version} as an Xbox package version')
    revision = 65535 if not match[4] else int(match[5]) + (32767 if match[4] == 'rc' else 0)
    return '.'.join((*match.groups()[:3], str(revision)))


def source(folder, repository, commit):
    """Never use a moving branch or switch to untested DLLs on a download failure."""
    subprocess.run(['git', 'init', '-q', folder], check=True)
    subprocess.run(['git', 'fetch', '-q', '--no-tags', '--depth=1', f'https://github.com/{repository}.git', commit], cwd=folder, check=True)
    subprocess.run(['git', '-c', 'core.autocrlf=false', 'checkout', '-q', '--detach', commit], cwd=folder, check=True)


def prepare(work):
    port = work / 'port'
    source(port, 'jajdp/zelda-dungeons-of-infinity-xbox', PORT)
    source(work / 'sdl', 'worleydl/uwp-dep', SDL)
    source(work / 'mesa', 'XboxEmulationHub/uwp-dep', MESA)
    archive = work / 'clang.zip'
    subprocess.run(['curl.exe', '--fail', '--location', '--retry', '3', '--output', archive,
                    f'https://github.com/mstorsjo/llvm-mingw/releases/download/20260616/{LLVM}.zip'], check=True)
    with archive.open('rb') as file:
        if hashlib.file_digest(file, 'sha256').hexdigest() != LLVM_SHA256:
            raise ValueError('Unexpected LLVM archive')
    subprocess.run(['tar.exe', '-xf', archive, '-C', work], check=True)
    adapt(port)


def adapt(port):
    """Use the adapter's compiler and WinRT entry point, without its pinned game, patch or offline stub."""
    def edit(file, before, after):
        path = port / file
        source = path.read_text(encoding='utf-8')
        if source.count(before) != 1:
            raise ValueError(f'Unexpected Xbox adapter in {file}')
        path.write_text(source.replace(before, after), encoding='utf-8')

    edit('tools/construir.py', 'DEL_JUEGO = [TARGET,', 'DEL_JUEGO = [TARGET, "-DBEYOND_XBOX=1",')
    # Only the download transport needs C++/WinRT and exceptions. Keep the rest on the engine's C++17 flags.
    compile_engine = 'pon([*lenguaje, *DEL_JUEGO, *extra, *INCLUYE], f, suyo.replace("/", "_"))'
    edit('tools/construir.py', compile_engine, '''if suyo == "system/download_xbox.cpp":
            pon([CLANGXX, *NUESTRO, "-DNOMINMAX", "-DBEYOND_XBOX=1", *INCLUYE], f, "uwp_download.cpp")
        else:
            ''' + compile_engine)
    edit('src/sistema.cpp', 'Download::Problem load(Download::Connection::System &) { return Download::Problem::kNoWay; }', '')


def check(package, version):
    """Inspect both packages without installing anything, including the x64 AppContainer flag on the program."""
    try:
        with ZipFile(package) as download:
            if sorted(download.namelist()) != sorted((APP, RUNTIME, 'README.txt')) or not download.read('README.txt'):
                raise ValueError('Unexpected files in the Xbox ZIP')
            with ZipFile(io.BytesIO(download.read(RUNTIME))) as runtime:
                library = ElementTree.fromstring(runtime.read('AppxManifest.xml')).find('{*}Identity')
                if library.get('Name') != 'Microsoft.VCLibs.140.00' or library.get('ProcessorArchitecture') != 'x64' or not runtime.read('AppxSignature.p7x'):
                    raise ValueError('Expected the signed x64 UWP runtime')
            with ZipFile(io.BytesIO(download.read(APP))) as app:
                manifest = ElementTree.fromstring(app.read('AppxManifest.xml'))
                identity = manifest.find('{*}Identity')
                expected = ('DungeonsOfInfinityAndBeyond', PUBLISHER, package_version(version), 'x64')
                if tuple(identity.get(k) for k in ('Name', 'Publisher', 'Version', 'ProcessorArchitecture')) != expected:
                    raise ValueError('Wrong Xbox app identity or version')
                if manifest.find('.//{*}Application').get('Executable') != 'beyond.exe':
                    raise ValueError('Unexpected Xbox executable')
                network = {c.get('Name') for c in manifest.findall('.//{*}Capability')} & {'internetClient', 'internetClientServer', 'privateNetworkClientServer'}
                if network != {'internetClient'}:
                    raise ValueError('Expected outbound internet access only for the Xbox download')
                if not any(d.get('Name') == library.get('Name') and d.get('Publisher') == library.get('Publisher')
                           for d in manifest.findall('.//{*}PackageDependency')):
                    raise ValueError('Xbox runtime does not match the manifest')
                if any(name.lower().endswith(('.port', '.pfx', '.p12', '.key')) for name in app.namelist()):
                    raise ValueError('Private file in the Xbox package')
                for name in (*LIBRARIES, 'AppxSignature.p7x', 'AppxBlockMap.xml', 'LICENSE.txt'):
                    if not app.getinfo(name).file_size:
                        raise ValueError(f'Empty Xbox file: {name}')
                program = app.read('beyond.exe')
                pe = struct.unpack_from('<I', program, 0x3c)[0]
                if (program[:2] != b'MZ' or program[pe:pe+6] != b'PE\0\0\x64\x86'
                        or not struct.unpack_from('<H', program, pe + 24 + 70)[0] & 0x1000):
                    raise ValueError('Expected an x64 AppContainer program')
    except (AttributeError, BadZipFile, KeyError, ElementTree.ParseError, struct.error) as error:
        raise ValueError(f'Invalid Xbox package: {error}') from error


def build(version):
    number = package_version(version)
    dist = ROOT / 'dist'
    dist.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=os.environ.get('RUNNER_TEMP')) as tmp:
        work = Path(tmp)
        prepare(work)
        subprocess.run(['pwsh', '-NoProfile', '-File', Path(__file__).with_suffix('.ps1'), work, version, number, PUBLISHER, LLVM, sys.executable],
                       cwd=ROOT, check=True)
        rules = (work / 'built/guiones/rules.txt').read_text(encoding='ascii').strip()
        if not re.fullmatch('[a-f0-9]{8}', rules):
            raise ValueError('Missing game rules in Xbox build')
        (dist / 'rules.txt').write_bytes((rules + '\n').encode('ascii'))
        with ZipFile(work / ASSET, 'w') as archive:
            for name in (APP, RUNTIME):
                archive.write(work / name, name)
            archive.write(ROOT / 'docs/XBOX.txt', 'README.txt')
        check(work / ASSET, version)
        shutil.copyfile(work / ASSET, dist / ASSET)
        print(f'{ASSET} for {version} ({number}), rules {rules}')


if __name__ == '__main__':
    build(sys.argv[1])
