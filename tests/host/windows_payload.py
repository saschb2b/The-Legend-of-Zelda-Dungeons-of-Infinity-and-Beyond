"""Compare the release installer and portable ZIP without starting either program."""
import hashlib
from pathlib import Path
import subprocess
import sys
import zipfile

BASE = 'Dungeons-of-Infinity-and-Beyond-Windows'
GAME = 'Dungeons of Infinity and Beyond.exe'
SDK = 'EOSSDK-Win64-Shipping.dll'
PLUGIN = '$PLUGINSDIR/System.dll'
UNINSTALL = 'Uninstall.exe'
FILES = {GAME, 'LICENSE.txt', SDK, 'licenses/EULA.txt', 'licenses/EOS/ThirdPartySoftwareNotice.txt'}


def check(directory, scratch):
    setup = directory / (BASE + '-Setup.exe')
    listing = subprocess.check_output(['7z', 'l', '-tnsis', '-sccUTF-8', '-slt', '-ba', '--', setup], encoding='utf-8-sig')
    names = [line[7:].replace('\\', '/') for line in listing.splitlines() if line.startswith('Path = ')]
    # Windows 7-Zip also exposes the NSIS uninstaller. Some Linux builds omit it.
    extras = {PLUGIN, UNINSTALL} if sys.platform == 'win32' or UNINSTALL in names else {PLUGIN}
    if sorted(names) != sorted(FILES | extras):
        raise ValueError(f'Unexpected or missing installer files. Found {names!r}')
    with zipfile.ZipFile(directory / (BASE + '.zip')) as archive:
        if sorted(archive.namelist()) != sorted(FILES | {'recomplauncher.json'}):
            raise ValueError('Unexpected or missing portable files')
        for name in names:
            data = subprocess.check_output(['7z', 'x', '-tnsis', '-so', '-bsp0', setup, '--', str(Path(name))])
            if not data or (name not in extras and data != archive.read(name)):
                raise ValueError(f'Empty or different file in installer: {name}')
            if name in (GAME, SDK) or name in extras:
                # Write only the known base names, never a path chosen by an archive.
                with (scratch / Path(name).name).open('xb') as out:
                    out.write(data)
            print(name, hashlib.sha256(data).hexdigest())
    print('All five installed files matched the portable package.')


if __name__ == '__main__':
    check(Path(sys.argv[1]), Path(sys.argv[2]))
