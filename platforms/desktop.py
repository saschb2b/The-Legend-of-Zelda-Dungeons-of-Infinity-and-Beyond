"""Write a patch-only desktop launcher archive for RecompLauncher or manual use."""
import argparse
import stat
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

ROOT = Path(__file__).resolve().parents[1]
FILES = (
    'portable.py', 'platforms/__init__.py', 'platforms/gmrunner.py', 'platforms/build_runner.py', 'platforms/boot.gml',
    'installer/__init__.py', 'installer/install.py', 'installer/manifest.json', 'installer/patches/game.droid.bsdiff',
    'recomplauncher.json', 'docs/PLATFORMS.md', 'Beyond.command',
)


def write_archive(output):
    output.parent.mkdir(parents=True, exist_ok=True)
    with ZipFile(output, 'x') as archive:
        engine = sorted(path.relative_to(ROOT).as_posix() for path in (ROOT / 'engine').rglob('*') if path.is_file())
        for name in (*FILES, 'Beyond.sh', 'Beyond.cmd', *engine):
            source = ROOT / name
            info = ZipInfo(name)
            info.create_system = 3
            info.external_attr = (stat.S_IFREG | (0o755 if name.endswith(('.sh', '.command')) else 0o644)) << 16
            archive.writestr(info, source.read_bytes(), compress_type=ZIP_DEFLATED)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    write_archive(parser.parse_args().output)
