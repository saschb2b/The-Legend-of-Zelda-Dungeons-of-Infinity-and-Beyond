"""Cross-build the game with the pinned SDK and assemble a deterministic VPK."""
import hashlib
import json
import os
import shutil
import subprocess
from pathlib import Path

from . import release

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
IMAGE = (HERE / 'image.txt').read_text().strip()


def build(work, version, program):
    jobs = str(max(1, int(os.environ.get('JOBS', '1'))))
    if program:
        shutil.copyfile(program, work / 'input.elf')
    mounts = [part for name in ('engine', 'game', 'platforms/vita') for part in ('-v', f'{ROOT / name}:/source/{name}:ro')]
    subprocess.run(['docker', 'run', '--rm', '--pull=never', '--network=none', '--read-only', f'--cpus={jobs}',
                    '--user', f'{os.getuid()}:{os.getgid()}', '-e', 'TMPDIR=/out', '-e', 'PYTHONDONTWRITEBYTECODE=1',
                    '-e', 'SOURCE_DATE_EPOCH=1767225600', *mounts, '-v', f'{work.resolve()}:/out', '-w', '/out',
                    '--entrypoint', 'sh', IMAGE, '/source/platforms/vita/build.sh', 'given' if program else 'build',
                    version, jobs, release.TITLE_ID, release.CONTENT_ID, release.app_version(version), release.TITLE], check=True)


def package(work, version, program, licenses, write_zip, out):
    build(work, version, program)
    files = {'eboot.bin': work / 'eboot.bin', 'sce_sys/param.sfo': work / 'param.sfo', 'LICENSE.txt': licenses}
    for path in (*release.PICTURES, release.AREA + 'template.xml'):
        files[path] = HERE / Path(path).name
    sums = {name: hashlib.sha256(file.read_bytes() if isinstance(file, Path) else file.encode()).hexdigest() for name, file in files.items()}
    files['beyond.json'] = json.dumps({'version': version, 'sha256': sums}, sort_keys=True) + '\n'
    path = write_zip(out / release.ASSET, files)
    release.check(path, version)
    return path
